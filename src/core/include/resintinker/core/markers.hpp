#pragma once

// Result markers (islands, closed cavities) anchored to the model they belong to, so markers of a result that
// is being recomputed can stay on screen and follow the model when it moves.

#include "resintinker/core/mathd.hpp"
#include "resintinker/core/placement.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace resintinker::core {

struct AnchorFrame
{
    std::uint64_t object = 0; // scene object id
    WorldTransform transform; // at the time the result was computed (bounds included)
};

struct AnchoredMarker
{
    std::uint64_t object = 0; // 0: not anchored (no models)
    Vec3d local;              // model coordinates
};

// Anchors a world point to `preferred` if it is among the frames, otherwise to the model whose world bounds
// are nearest (an island on a support or the raft goes to the model above it).
AnchoredMarker anchorMarker(Vec3d world, const std::vector<AnchorFrame>& frames, std::uint64_t preferred = 0);

// World position of an anchored marker with the model's current transform.
Vec3d markerWorld(const AnchoredMarker& marker, const WorldTransform& current);

} // namespace resintinker::core
