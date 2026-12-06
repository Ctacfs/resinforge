#pragma once

// Supports: data stored with scene objects (tips in mesh coordinates, so supports follow the model), the
// plate-wide raft/lift settings, geometry generation (closed triangle meshes, sliced together with the
// models) and picking. Qt-free. See openspec change "add-supports".

#include "resinforge/core/math.hpp"
#include "resinforge/core/mathd.hpp"
#include "resinforge/core/mesh.hpp"
#include "resinforge/core/printer.hpp" // FieldError

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace resinforge::core {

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

struct Support
{
    SupportId id = 0;
    SupportKind kind = SupportKind::Column;
    SupportTip a;
    SupportTip b; // Bridge only
    SupportParams params;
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
    double raftChamfer = 1.0;   // mm the raft bottom extends beyond its top (sloped edge for a scraper)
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
    BridgeBlocked, // a bridge stem passes through a model
};
std::string supportProblemText(SupportProblem p);

// One support resolved in world space.
struct BuiltSupport
{
    SupportId id = 0;
    SupportKind kind = SupportKind::Column;
    SupportProblem problem = SupportProblem::None;
    Vec3d contactA, tipA; // contact point and tip end (stem start)
    Vec3d contactB,
        tipB;   // bridge: second end; model-to-model: the hit on the model below and the tip end above it
    Vec3d foot; // column on the raft: bottom of the stem (on the raft top)
    bool onModel = false; // column ending on a model (model-to-model)
    double stemRadius = 0, contactRadius = 0;
};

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
    Mesh selectedTips;  // valid supports listed in `selectedIds`
    Mesh selectedStems; //
    Mesh invalid;       // invalid supports (their tips; shown red, not sliced)
    std::vector<BuiltSupport> built;
    std::size_t invalidCount = 0;

    // Everything that is sliced, as one mesh (tests, tools).
    [[nodiscard]] Mesh validMesh() const;
};

// Builds the geometry of one object's supports (and its raft) in world space.
SupportGeometry buildSupportGeometry(const PlacedObject& self, const std::vector<PlacedObject>& objects,
                                     const SupportPlate& plate,
                                     const std::vector<SupportId>& selectedIds = {});

// Preview of a tip (ghost under the cursor): contact at `contact` (world), along the unit `normal`.
Mesh buildTipPreview(Vec3d contact, Vec3d normal, const SupportParams& params);

// Picking: nearest support hit by a world ray (capsules around tips and stems). Returns its id and distance.
struct SupportPick
{
    SupportId id = 0;
    double t = 0;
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
std::optional<SurfaceHit> castRay(const std::vector<PlacedObject>& objects, Vec3d origin, Vec3d dir);

} // namespace resinforge::core
