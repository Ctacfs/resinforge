#pragma once

// Hollowing: per-model settings and drain holes (stored on scene objects in model coordinates), hole and
// channel cylinders in world space, and the layer-stack pass used by the slicer: 3D cavity on a coarse grid,
// hole cutting and closed-cavity ("trapped resin") detection. Qt-free. See openspec change "add-hollowing".

#include "resintinker/core/layerimage.hpp"
#include "resintinker/core/mathd.hpp"
#include "resintinker/core/support.hpp" // SupportTip

#include <cstdint>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

namespace resintinker::core {

class Bvh;

using HoleId = std::uint32_t;

struct DrainHole
{
    HoleId id = 0;
    SupportTip at;                    // surface point and outward normal, mesh coordinates
    std::optional<Vec3d> axis;        // outward hole direction (mesh coordinates); null: along the normal
    double diameter = 3.0;            // mm
    double depth = 3.0;               // mm into the model from the surface (Manual; kept while Through)
    bool through = false;             // Through: depth found up to the next inner surface, plus offset
    double offset = 0.0;              // mm added to the found depth (Through)
    std::vector<SupportTip> channels; // channel ends on the surface (mesh coordinates)
    bool operator==(const DrainHole&) const = default;
};

// Lattice inside the cavity: vertical pillars on a square grid plus 45° cross braces (see add-infill).
struct InfillSettings
{
    bool enabled = false;
    double cellMm = 8.0;  // pillar spacing and brace node spacing
    double strutMm = 1.2; // pillar and brace diameter
    bool braces = true;

    static constexpr double kMinCell = 3.0, kMaxCell = 30.0;
    static constexpr double kMinStrut = 0.5, kMaxStrut = 5.0;

    [[nodiscard]] std::string validate() const; // empty when valid
    bool operator==(const InfillSettings&) const = default;
};

// Approximate share (0..1) of the cavity volume the lattice fills (overlaps at nodes ignored).
double infillFillShare(const InfillSettings& infill);

struct HollowState
{
    bool enabled = false;
    double wall = 2.0; // mm
    std::vector<DrainHole> holes;
    InfillSettings infill;
    HoleId nextId = 1;

    static constexpr double kMinWall = 0.5, kMaxWall = 10.0;
    static constexpr double kMinDiameter = 1.0, kMaxDiameter = 10.0;
    static constexpr double kMinDepth = 0.5, kMaxDepth = 30.0;
    static constexpr double kMaxOffset = 10.0; // Through offset: -kMaxOffset..kMaxOffset
    static constexpr double kOutside = 0.5;     // mm a hole or channel starts outside the surface
    static constexpr double kMaxTiltDeg = 80.0; // largest angle between a hole's axis and the surface normal

    [[nodiscard]] const DrainHole* find(HoleId id) const;
    [[nodiscard]] std::string validate() const; // empty when valid
    bool operator==(const HollowState&) const = default;
};

// A straight cylinder with flat ends, world coordinates (mm).
struct HoleCylinder
{
    Vec3d a, b; // a: outer end (outside the surface), b: inner end
    double radius = 0;
};

// The hole's cylinder followed by one cylinder per channel. A channel runs from just outside its end point to
// the hole's mouth (its contact point on the surface).
std::vector<HoleCylinder> holeCylinders(const DrainHole& hole, const Mat3d& linear, const Vec3d& translation);
// Depth of a Through hole (mm): where any point of its bottom disc first touches the next surface inside the
// model (the inner wall of a cavity in the mesh, or with `wall` set the cavity made by Hollow), plus the offset,
// clamped to the depth range. `bvh` is the model's mesh; `linear` its world linear part. found = false: nothing
// within kMaxDepth (depth = kMaxDepth).
struct HoleDepth
{
    double depth = 0;
    bool found = true;
};
HoleDepth resolveHoleDepth(const DrainHole& hole, const Bvh& bvh, const Mat3d& linear,
                           std::optional<double> wall);
// Copy of the state with every Through hole's depth resolved (Manual holes unchanged); `notFound` (optional)
// gets the ids of Through holes with no surface found.
HollowState resolveHoles(const HollowState& state, const Bvh& bvh, const Mat3d& linear,
                         std::vector<HoleId>* notFound = nullptr);
// All cylinders of a state's holes.
std::vector<HoleCylinder> holeCylinders(const HollowState& state, const Mat3d& linear,
                                        const Vec3d& translation);
// World contact point and unit outward axis of a hole (the axis follows the model's rotation; null axis: the
// surface normal).
void holeFrame(const DrainHole& hole, const Mat3d& linear, const Vec3d& translation, Vec3d& contact,
               Vec3d& axis);
// Rotation handle of a hole (world): on the axis, a tail's length beyond the outer end.
double holeTailLength(const DrainHole& hole);
Vec3d holeHandle(const DrainHole& hole, const Mat3d& linear, const Vec3d& translation);
// `dir` limited to at most `maxDeg` from `normal` (returns a unit vector).
Vec3d clampTilt(Vec3d dir, Vec3d normal, double maxDeg);
// True when a support contact patch (disc of `radius` around `point`, facing `normal`, world) lies entirely
// inside the drain holes of the object: there is no model under it.
bool patchInsideHoles(const std::vector<HoleCylinder>& holes, Vec3d point, Vec3d normal, double radius);
// True when the world point is inside the cylinder.
bool insideCylinder(const HoleCylinder& c, Vec3d p);

// A closed cavity: empty space inside a hollowed model without a path to the outside.
// World-space lattice: grid lines through `anchor` (X, Y) and nodes every cell from anchor.z.
struct InfillLattice
{
    Vec3d anchor;
    double cellMm = 8.0;
    double radiusMm = 0.6;
    bool braces = true;
};

// True when p is within the strut radius + extra of a pillar or (with braces) a brace.
bool insideLattice(const InfillLattice& lattice, Vec3d p, double extra = 0.0);

// Sets out[i] = 1 where insideLattice(lattice, {x0 + (i + 0.5)·dx, y, z}, extra) holds, for i in [0, n)
// (other entries are left untouched). The lattice along a row is a union of periodic intervals, so this is
// O(n / cell).
void latticeRow(const InfillLattice& lattice, double y, double z, double x0, double dx, int n,
                std::uint8_t* out, double extra = 0.0);

struct TrappedCavity
{
    std::uint64_t object = 0; // tag of the slice object
    double volumeMm3 = 0;
    Vec3d center; // world
};

struct HollowLayerParams
{
    // Image geometry: pixel (0, 0) is at world (-originX, -originY); see slicer.hpp.
    int width = 0, height = 0;
    double pixelWidthMm = 0, pixelDepthMm = 0, layerHeightMm = 0;
    double originX = 0, originY = 0;
    double wallMm = 2.0;
    std::vector<HoleCylinder> holes;
    std::optional<InfillLattice> lattice;  // kept inside the cavity where supported from below
    double cavityCellMm = 0.1;             // target cavity grid cell (rounded to whole pixels / layers)
    double minTrappedMm3 = 1.0;            // smaller closed cavities are ignored
    std::size_t memoryBudget = 100u << 20; // bytes for the distance buffers
    std::uint64_t tag = 0;                 // copied into TrappedCavity::object
    int threads = 0;                       // 0: hardware concurrency
};

struct HollowLayerResult
{
    std::vector<TrappedCavity> trapped;
    std::size_t peakBufferBytes = 0; // distance + mask buffers (benchmarks)
};

// Hollows one model's own layers in place (cavity cells and hole/channel pixels cleared) and finds closed
// cavities. Below the first layer the plate is closed when the model's first lit layer is layer 0, open
// otherwise. Returns nullopt when stopped.
// Clears the hole and channel pixels in a model's own layers (models with holes but without Hollow).
// Returns false when stopped.
bool cutHoles(std::vector<LayerImage>& layers, const HollowLayerParams& params, std::stop_token stop = {});

std::optional<HollowLayerResult> hollowLayers(std::vector<LayerImage>& layers,
                                              const HollowLayerParams& params, std::stop_token stop = {});

} // namespace resintinker::core
