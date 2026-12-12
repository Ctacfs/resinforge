#include "mesh_generators.hpp"

#include "resintinker/core/mesh.hpp"

#include <gtest/gtest.h>

using namespace resintinker::core;

TEST(Mesh, EmptyHasInvalidBounds)
{
    const Mesh m;
    EXPECT_TRUE(m.empty());
    EXPECT_EQ(m.triangleCount(), 0u);
    EXPECT_FALSE(m.bounds().valid);
}

TEST(Mesh, BoundsOfSingleTriangle)
{
    const Mesh m({1, 2, 3, -4, 5, 6, 7, -8, 9});
    ASSERT_EQ(m.triangleCount(), 1u);
    ASSERT_TRUE(m.bounds().valid);
    EXPECT_EQ(m.bounds().min, (Vec3{-4, -8, 3}));
    EXPECT_EQ(m.bounds().max, (Vec3{7, 5, 9}));
}

TEST(Mesh, IncompleteTrailingTriangleIsDropped)
{
    const Mesh m({0, 0, 0, 1, 0, 0, 0, 1, 0, 5, 5});
    EXPECT_EQ(m.triangleCount(), 1u);
    EXPECT_EQ(m.bounds().max, (Vec3{1, 1, 0}));
}

TEST(Mesh, PlaceOnPlateCentersXYAndDropsToZeroZ)
{
    Mesh m = resintinker::test::makeTetrahedron();
    m.translate({100, -50, 20});
    m.placeOnPlate();
    const Aabb& b = m.bounds();
    EXPECT_FLOAT_EQ(b.min.z, 0.0f);
    EXPECT_FLOAT_EQ(b.center().x, 0.0f);
    EXPECT_FLOAT_EQ(b.center().y, 0.0f);
    EXPECT_FLOAT_EQ(b.max.z, 10.0f);
}

TEST(Aabb, MergeAndRadius)
{
    Aabb a;
    a.extend({0, 0, 0});
    Aabb b;
    b.extend({2, 2, 1});
    a.merge(b);
    EXPECT_EQ(a.size(), (Vec3{2, 2, 1}));
    EXPECT_FLOAT_EQ(a.radius(), 1.5f);
}
