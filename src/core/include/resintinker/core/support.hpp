#pragma once

// Supports: data stored with scene objects (tips in mesh coordinates, so supports follow the model), the
// plate-wide raft/lift settings, geometry generation (closed triangle meshes, sliced together with the
// models) and picking. Qt-free. See openspec change "add-supports".

#include "resintinker/core/math.hpp"
#include "resintinker/core/mathd.hpp"
#include "resintinker/core/mesh.hpp"
#include "resintinker/core/printer.hpp" // FieldError

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

namespace resintinker::core {

class Bvh;
struct SceneObject;

struct SupportParams
{
    double contactDiameter = 0.35; // mm, contact disc on the model
    double penetration = 0.2;      // mm, how deep the contact sinks into the model
    double tipLength = 2.0;        // mm, cone from the contact to the stem
    double stemDiameter = 1.0;     // mm
    double baseDiameter = 3.0;     // mm, widened foot on the raft
    double baseHeight = 0.8;       // mm
    double branchDiameter = 0.7;   // mm, branches of tree supports
    double maxBranchAngle =
        45.0; // degrees from vertical; steeper tips (moved trunk tops) and branches are flagged
    // Cross bracing between long trunks (see buildBraces).
    double braceDiameter = 0.6;     // mm
    double braceMaxDistance = 10.0; // mm between trunk axes
    double braceMaxUnbraced = 10.0; // mm of trunk without a brace
    double braceMaxLinks = 2.0;     // braced neighbours per trunk (whole number; 0: no bracing)
    double braceMaxAngle = 45.0;    // degrees from vertical; flatter diagonals get taller bays

    // Field limits (validation of profiles and imported values).
    static constexpr double kMinDiameter = 0.05;
    static constexpr double kMaxDiameter = 20.0;
    static constexpr double kMaxLength = 50.0;
    [[nodiscard]] std::string validate() const; // empty when valid
    bool operator==(const SupportParams&) const = default;
};

// Support profile (user-visible preset). Built-ins tuned for miniatures.
struct SupportProfile
{
    std::string name;
    SupportParams params;
    std::map<std::string, std::string> extra; // unknown JSON keys, kept on save

    [[nodiscard]] std::vector<FieldError> validate() const;
};
SupportProfile lightSupports();
SupportProfile mediumSupports();
SupportProfile heavySupports();

// Numeric fields of SupportParams (JSON keys, UI and validation).
struct SupportField
{
    const char* key;
    const char* label;
    double min, max, step;
    double SupportParams::* member;
    const char* group; // panel section: "tip", "stem", "base", "bracing"
};
const std::vector<SupportField>& supportFields();

struct SupportTip
{
    Vec3d point;  // mesh coordinates
    Vec3d normal; // mesh coordinates (outward surface normal; any length)
    bool operator==(const SupportTip&) const = default;
};

enum class SupportKind : std::uint8_t {
    Column, // tip on the model, stem down to the raft (or to the model below when blocked)
    Bridge, // two tips on the model joined by a stem
};

using SupportId = std::uint32_t;

// Minimum height of a moved trunk top below its contact point (mm).
inline constexpr double kMinTipDrop = 0.5;

// An extra tip of a tree support, joined by a straight branch to a node on the trunk.
struct SupportBranch
{
    SupportTip tip;
    double nodeDepth = 0; // mm below the trunk top along the world vertical (>= 0)
    bool operator==(const SupportBranch&) const = default;
};

struct Support
{
    SupportId id = 0;
    SupportKind kind = SupportKind::Column;
    SupportTip a;
    SupportTip b; // Bridge only
    SupportParams params;
    // Top of the vertical trunk in mesh coordinates; nullopt: at the end of tip a's cone along the normal.
    // When set, tip a's cone runs from the contact straight to the trunk top (the cone end and the trunk top
    // are one point).
    std::optional<Vec3d> trunkTop;
    std::vector<SupportBranch> branches; // columns only
    bool operator==(const Support&) const = default;
};

struct SupportSet
{
    std::vector<Support> supports;
    bool changedAfterSupports = false; // tilted/scaled after the supports were placed
    SupportId nextId = 1;
    [[nodiscard]] const Support* find(SupportId id) const;
    bool operator==(const SupportSet&) const = default;
};

struct SupportPlate
{
    bool raft = true;
    bool raftMerged = true;     // one raft around all bases of a model; false: a separate pad under each base
    double raftThickness = 1.0; // mm
    double raftMargin = 2.0;    // mm beyond the support bases (each base when the raft is not merged)
    // mm the raft bottom extends beyond its top (sloped edge for a scraper); negative: the bottom is narrower (an
    // undercut), limited so it still extends kMinRaftFoot beyond the support bases.
    double raftChamfer = 1.0;
    static constexpr double kMinRaftFoot = 0.5;
    double lift = 5.0;          // mm between the raft top and the lowest point of a supported model

    [[nodiscard]] double raftTop() const { return raft ? raftThickness : 0.0; }
    // Elevation of a model's lowest point for supported models.
    [[nodiscard]] double modelElevation() const { return raftTop() + lift; }
    void clamp();
    bool operator==(const SupportPlate&) const = default;
};

// True when going from `before` to `after` (linear parts of the placement) keeps the supports valid as they
// are: identical, or a rotation about the plate's Z axis.
bool isZRotationOrIdentity(const Mat3d& before, const Mat3d& after);

// World-space description of a placed object for geometry/ray casts.
struct PlacedObject
{
    const SceneObject* object = nullptr;
    std::shared_ptr<const Bvh> bvh;
    Mat3d linear;
    Vec3d translation;
};

enum class SupportProblem : std::uint8_t {
    None,
    FacesUp,   // a column tip on a surface facing up: the stem would go through the model
    BelowRaft, // the tip end is below the raft (top of the base)
    BridgeTooShort,
    BridgeBlocked,   // a bridge stem passes through a model
    BranchFacesUp,   // a branch tip on a surface facing up
    BranchBelowNode, // a branch starts below its node on the trunk
    NodeBelowFoot,   // a node is below the bottom of the trunk
    BranchBlocked,   // a branch passes through a model
    TrunkAboveTip,   // the trunk top is not below the contact point
};
std::string supportProblemText(SupportProblem p);

// One support resolved in world space.
struct BuiltSupport
{
    SupportId id = 0;
    SupportKind kind = SupportKind::Column;
    SupportProblem problem = SupportProblem::None;
    Vec3d contactA, tipA; // contact point and tip end
    Vec3d contactB,
        tipB;       // bridge: second end; model-to-model: the hit on the model below and the tip end above it
    Vec3d foot;     // column on the raft: bottom of the trunk (on the raft top)
    Vec3d trunkTop; // columns: top of the vertical trunk (== tipA: the main tip's cone ends there)
    bool tipSteep = false; // columns: the main tip (contact -> trunk top) is steeper than the maximum angle
    struct Branch
    {
        Vec3d contact, end, node; // contact on the model, end of its tip cone, node on the trunk
        bool steep = false;
    };
    std::vector<Branch> branches;
    bool onModel = false; // column ending on a model (model-to-model)
    double stemRadius = 0, contactRadius = 0, branchRadius = 0;

    [[nodiscard]] bool steep() const;
    // Lowest allowed node height on the trunk (above the base, or above the lower tip of a model-to-model
    // trunk).
    [[nodiscard]] double lowestNodeZ(const SupportParams& p, const SupportPlate& plate) const;
};

// True when the segment from `lower` to `upper` is steeper than `maxAngleDeg` from vertical (0.5° tolerance).
bool isSteep(Vec3d lower, Vec3d upper, double maxAngleDeg);

// Automatic node for a new branch of `s` with its tip at `tip` (mesh coordinates of `self`): the highest
// point of the trunk, not above the trunk top, where the branch is not steeper than the support's maximum
// angle.
struct BranchPlan
{
    std::optional<SupportBranch> branch;
    std::string reason;       // when not possible
    Vec3d contact, end, node; // world, for previews (node valid only with a branch or "too far")
};
BranchPlan planBranch(const Support& s, const SupportTip& tip, const PlacedObject& self,
                      const std::vector<PlacedObject>& objects, const SupportPlate& plate);

// Resolves one support of `self` against all objects (model-to-model detection); `self` must be in `objects`.
BuiltSupport resolveSupport(const Support& s, const PlacedObject& self,
                            const std::vector<PlacedObject>& objects, const SupportPlate& plate);

// Geometry in parts so the viewport can show, fade or hide them separately. Sliced: tips + stems + raft +
// selectedTips + selectedStems (selection only changes the color). Tips: contact cone and joint sphere at
// each end; stems: stem, base, model-to-model span and bridge span.
struct SupportGeometry
{
    Mesh tips;          // valid, not selected
    Mesh stems;         // valid, not selected
    Mesh raft;          // the model's raft (merged hull or pads)
    Mesh braces;        // cross braces between long trunks
    Mesh selectedTips;  // valid supports listed in `selectedIds`
    Mesh selectedStems; //
    Mesh activeTips;    // the active support (`activeId`)
    Mesh activeStems;   //
    Mesh steep;         // steep main tips and branches of valid supports (warning color, sliced)
    Mesh invalid;       // invalid supports (their tips; shown red, not sliced)
    std::vector<BuiltSupport> built;
    std::size_t invalidCount = 0;

    // Everything that is sliced, as one mesh (tests, tools).
    [[nodiscard]] Mesh validMesh() const;
};

// Builds the geometry of one object's supports (and its raft) in world space.
SupportGeometry buildSupportGeometry(const PlacedObject& self, const std::vector<PlacedObject>& objects,
                                     const SupportPlate& plate,
                                     const std::vector<SupportId>& selectedIds = {}, SupportId activeId = 0);

// Geometry of supports [first, first + count) of `self` without the raft (incremental rebuilds: the app
// caches chunks and rebuilds only the chunks whose supports changed). `raft` stays empty.
SupportGeometry buildSupportChunk(const PlacedObject& self, const std::vector<PlacedObject>& objects,
                                  const SupportPlate& plate, std::size_t first, std::size_t count,
                                  const std::vector<SupportId>& selectedIds = {}, SupportId activeId = 0);
// The raft under the valid columns standing on it (from resolved supports, in the order of `supports`).
// X braces between long trunks of the valid columns standing on the raft or the plate (`supports` and `built`
// in the same order). Pairs within the smaller brace distance of the two supports, nearest first, while both
// trunks have links left; the common span (above the bases, below the lower trunk top) longer than the smaller
// maximum unbraced length is divided into equal bays with two crossing diagonals each; diagonals that would pass
// through a model of `objects` are left out. Deterministic for the same input.
struct BracePair
{
    SupportId a = 0, b = 0; // a < b
    int bays = 0;
    double radius = 0;
    std::vector<std::pair<Vec3d, Vec3d>> diagonals; // kept diagonals (world), lower end first
};
std::vector<BracePair> planBraces(const std::vector<Support>& supports, const std::vector<BuiltSupport>& built,
                                  const std::vector<PlacedObject>& objects);
Mesh buildBraces(const std::vector<Support>& supports, const std::vector<BuiltSupport>& built,
                 const std::vector<PlacedObject>& objects);

Mesh buildRaft(const std::vector<Support>& supports, const std::vector<BuiltSupport>& built,
               const SupportPlate& plate);

// Preview of a tip (ghost under the cursor): contact at `contact` (world), along the unit `normal`.
Mesh buildTipPreview(Vec3d contact, Vec3d normal, const SupportParams& params);
// Closed cylinders (a, b, radius) as one mesh (drain holes).
Mesh buildCylinders(const std::vector<std::tuple<Vec3d, Vec3d, double>>& cylinders);
// Ray distance to a capsule (segment a-b, radius r): nullopt on a miss.
std::optional<double> rayCapsule(Vec3d a, Vec3d b, double r, Vec3d origin, Vec3d dir);
// Preview of a branch: tip at `contact`/`normal` and a branch from its cone end to `node` (world).
Mesh buildBranchPreview(Vec3d contact, Vec3d normal, Vec3d node, const SupportParams& params);

// Picking: nearest support hit by a world ray (capsules around tips and stems). Returns its id and distance.
struct SupportPick
{
    enum class Part : std::uint8_t { Tip, Trunk, Branch };
    SupportId id = 0;
    double t = 0;
    Part part = Part::Tip;
    int branch = -1; // Tip/Branch: -1 tip a (bridges: -2 tip b), else the branch index
};
std::optional<SupportPick> pickSupport(const std::vector<BuiltSupport>& built, Vec3d origin, Vec3d dir);

// Nearest model surface hit by a world ray: point and outward normal in world and mesh coordinates.
struct SurfaceHit
{
    std::size_t objectIndex = 0;
    double t = 0;
    Vec3d world, worldNormal;
    SupportTip local;
};
// World Z range of the view clip (layer range slider): hits outside it are skipped.
struct ZRange
{
    double low = -1e30, high = 1e30;
    [[nodiscard]] bool contains(double z) const { return z >= low && z <= high; }
    bool operator==(const ZRange&) const = default;
};
std::optional<SurfaceHit> castRay(const std::vector<PlacedObject>& objects, Vec3d origin, Vec3d dir,
                                  std::optional<ZRange> clip = std::nullopt);

} // namespace resintinker::core
