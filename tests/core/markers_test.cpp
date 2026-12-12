#include "resintinker/core/markers.hpp"

#include <gtest/gtest.h>

using namespace resintinker::core;

namespace {

AnchorFrame frame(std::uint64_t id, Vec3d translation, Vec3d half)
{
    AnchorFrame f;
    f.object = id;
    f.transform.linear = Mat3d::identity();
    f.transform.translation = translation;
    f.transform.bounds = {translation - half, translation + half, true};
    return f;
}

} // namespace

TEST(Markers, AnchorsToNearestModelAndFollowsIt)
{
    const std::vector<AnchorFrame> frames{frame(1, {-30, 0, 10}, {5, 5, 10}),
                                          frame(2, {30, 0, 10}, {5, 5, 10})};
    // Below model 2 (a support island): anchored to it.
    const AnchoredMarker m = anchorMarker({31, 1, 0.5}, frames);
    EXPECT_EQ(m.object, 2u);
    // Model 2 moved by +10 in Y and turned 90° about Z: the marker moves with it.
    WorldTransform now = frames[1].transform;
    now.linear = rotationFromEuler({0, 0, 90});
    now.translation = {30, 10, 10};
    const Vec3d w = markerWorld(m, now);
    EXPECT_NEAR(w.x, 30 - 1, 1e-9);
    EXPECT_NEAR(w.y, 10 + 1, 1e-9);
    EXPECT_NEAR(w.z, 0.5, 1e-9);
}

TEST(Markers, PreferredObjectWins)
{
    const std::vector<AnchorFrame> frames{frame(1, {-30, 0, 10}, {5, 5, 10}),
                                          frame(2, {30, 0, 10}, {5, 5, 10})};
    EXPECT_EQ(anchorMarker({30, 0, 10}, frames, 1).object, 1u);
    EXPECT_EQ(anchorMarker({30, 0, 10}, {}, 1).object, 0u);
}
