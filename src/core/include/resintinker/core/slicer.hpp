#pragma once

// Slicing: all placed models -> one anti-aliased greyscale image per layer (Qt-free, multi-threaded).
// Layer i is the cross-section at (i + 0.5) * layerHeight, filled with the nonzero winding rule. Image pixel
// (0, 0) is at the minimum X / minimum Y corner of the printer's screen, which is centered on the plate.

#include "resintinker/core/bvh.hpp"
#include "resintinker/core/hollow.hpp"
#include "resintinker/core/layerimage.hpp"
#include "resintinker/core/mathd.hpp"
#include "resintinker/core/mesh.hpp"
#include "resintinker/core/printer.hpp"

#include <atomic>
#include <memory>
#include <optional>
#include <stop_token>
#include <vector>

namespace resintinker::core {

// Lowest grey value that survives in every output format (1/16 coverage, the step of 16-level formats); layers at
// the top of a print without such a pixel are dropped.
inline constexpr std::uint8_t kMinPrintableValue = 16;

// A hollowed model or a model with drain holes: wall thickness and its holes and channels (world space).
struct SliceHollow
{
    bool cavity = true; // Hollow on; off: only the holes are cut
    double wallMm = 2.0;
    std::vector<HoleCylinder> holes;      // Manual holes (and their channels)
    std::vector<DrainHole> through;       // Through holes: depth resolved by the slicer (needs the BVH)
    Mat3d linear;                         // world transform of `through`
    Vec3d translation;
    std::optional<InfillSettings> infill; // set when the infill is on; anchored to the object's world bounds
};

// Slice description of a model's hollowing and holes (null without Hollow and without holes).
std::shared_ptr<const SliceHollow> makeSliceHollow(const HollowState* state, const Mat3d& linear,
                                                   const Vec3d& translation);

struct SliceObject
{
    SliceObject() = default;
    SliceObject(std::shared_ptr<const Mesh> m, const Mat3d& l, const Vec3d& t,
                std::shared_ptr<const SliceHollow> h = {}, std::uint64_t objectTag = 0)
        : mesh(std::move(m)), linear(l), translation(t), hollow(std::move(h)), tag(objectTag)
    {
    }

    std::shared_ptr<const Mesh> mesh;
    Mat3d linear; // world = linear * local + translation
    Vec3d translation;
    std::shared_ptr<const SliceHollow> hollow; // set: rasterized on its own, hollowed and cut, then merged
    std::uint64_t tag = 0;                     // reported in TrappedCavity::object
};

struct SliceInput
{
    std::vector<SliceObject> objects;
    int resolutionX = 0;
    int resolutionY = 0;
    double screenWidthMm = 0;
    double screenDepthMm = 0;
    double layerHeightMm = 0.05;
    int antiAliasing = 1;      // 1, 2, 4, 8: sub-rows per pixel row
    double cavityCellMm = 0.1; // cavity grid of hollowed objects
    BvhCache* bvhs = nullptr;  // BVHs for Through holes (null: built on the fly)
    // Size compensation: every layer's solid is offset by xyCompensationMm (positive grows), the first
    // `bottomLayers` additionally shrink by elephantFootMm. Both 0: layers unchanged, no extra work.
    double xyCompensationMm = 0;
    double elephantFootMm = 0;
    int bottomLayers = 0;
    [[nodiscard]] double offsetMm(int layer) const
    {
        return xyCompensationMm - (layer < bottomLayers ? elephantFootMm : 0.0);
    }

    static SliceInput forPrinter(const PrinterProfile& printer, double layerHeightMm, int antiAliasing);
};

struct SliceResult
{
    std::vector<LayerImage> layers;
    int width = 0;
    int height = 0;
    double layerHeightMm = 0;
    double pixelWidthMm = 0;
    double pixelDepthMm = 0;
    double seconds = 0;                 // wall time of the slice
    std::vector<TrappedCavity> trapped; // closed cavities of hollowed objects
    double hollowSeconds = 0; // part of `seconds` spent on hollowed objects (incl. their rasterization)
    std::size_t hollowBufferBytes = 0; // peak cavity buffers of one hollowed object

    [[nodiscard]] std::size_t memoryBytes() const;
    [[nodiscard]] double layerAreaMm2(std::size_t layer) const
    {
        return layers[layer].litPixels() * pixelWidthMm * pixelDepthMm;
    }
};

struct SliceProgress
{
    std::atomic<int> layersDone{0};
    std::atomic<int> layersTotal{0};
};

// Returns nullopt when stopped (or when the input is empty / invalid). threads = 0: hardware threads.
std::optional<SliceResult> slice(const SliceInput& input, SliceProgress* progress = nullptr,
                                 std::stop_token stop = {}, int threads = 0);

} // namespace resintinker::core
