#include "mesh_generators.hpp"
#include "resintinker/core/bvh.hpp"

#include <chrono>
#include <cstdio>
#include <gtest/gtest.h>
#include <random>

using namespace resintinker;
using core::Vec3;

namespace {

std::optional<core::RayHit> bruteForce(const core::Mesh& mesh, Vec3 o, Vec3 d)
{
    std::optional<core::RayHit> best;
    const auto& p = mesh.positions();
    for (std::size_t i = 0; i < mesh.triangleCount(); ++i) {
        const float* t = p.data() + i * 9;
        const Vec3 a{t[0], t[1], t[2]};
        const Vec3 e1 = Vec3{t[3], t[4], t[5]} - a;
        const Vec3 e2 = Vec3{t[6], t[7], t[8]} - a;
        const Vec3 pv = core::cross(d, e2);
        const float det = core::dot(e1, pv);
        if (std::abs(det) < 1e-12f) {
            continue;
        }
        const Vec3 tv = o - a;
        const float u = core::dot(tv, pv) / det;
        const Vec3 qv = core::cross(tv, e1);
        const float v = core::dot(d, qv) / det;
        const float tt = core::dot(e2, qv) / det;
        const Vec3 n = core::cross(e1, e2);
        if (core::dot(n, n) <= 1e-10f * core::dot(e1, e1) * core::dot(e2, e2)) {
            continue; // slivers are skipped (see Bvh::intersect)
        }
        if (u >= 0 && v >= 0 && u + v <= 1 && tt > 0 && (!best || tt < best->t)) {
            best = core::RayHit{tt, static_cast<std::uint32_t>(i), {}};
        }
    }
    return best;
}

} // namespace

TEST(Bvh, MatchesBruteForceOnRandomRays)
{
    auto mesh = std::make_shared<const core::Mesh>(test::makeSphere(5000, 20.0f));
    core::Bvh bvh(mesh);
    std::mt19937 rng(7);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    int hits = 0;
    for (int i = 0; i < 2000; ++i) {
        const Vec3 o{u(rng) * 40, u(rng) * 40, u(rng) * 40};
        const Vec3 d = core::normalize(Vec3{u(rng), u(rng), u(rng)});
        const auto a = bvh.intersect(o, d);
        const auto b = bruteForce(*mesh, o, d);
        ASSERT_EQ(a.has_value(), b.has_value()) << "ray " << i;
        if (a) {
            ++hits;
            EXPECT_NEAR(a->t, b->t, 1e-3f) << "ray " << i;
        }
    }
    EXPECT_GT(hits, 200);
}

TEST(Bvh, NormalPointsOutwardOnASphere)
{
    auto mesh = std::make_shared<const core::Mesh>(test::makeSphere(5000, 20.0f));
    core::Bvh bvh(mesh);
    const Vec3 center = mesh->bounds().center() + Vec3{0.3f, 0.2f, 0}; // off the pole vertex
    const auto hit = bvh.intersect(center + Vec3{0, 0, -100}, {0, 0, 1});
    ASSERT_TRUE(hit);
    EXPECT_NEAR(hit->t, 80.0f, 0.2f);
    EXPECT_LT(hit->normal.z, -0.95f); // bottom of the sphere faces down
    const auto inside = bvh.intersect(center, {0, 0, -1});
    ASSERT_TRUE(inside); // from inside: hits the bottom
    EXPECT_NEAR(inside->t, 20.0f, 0.2f);
    EXPECT_FALSE(bvh.intersect(center + Vec3{0, 0, -100}, {0, 0, 1}, 0.0f, 50.0f)); // tMax
}

TEST(Bvh, RayThroughThePoleHitsTheSurface)
{
    // The pole of a UV sphere is a fan of slivers: a ray exactly through it must still hit the bottom, facing
    // down.
    auto mesh = std::make_shared<const core::Mesh>(test::makeSphere(50000, 30.0f));
    core::Bvh bvh(mesh);
    for (const float x : {0.0f, 0.01f, 0.3f}) {
        const auto hit = bvh.intersect({x, 0, -100}, {0, 0, 1});
        ASSERT_TRUE(hit);
        EXPECT_NEAR(hit->t, 70.0f, 0.05f) << x;
        EXPECT_LT(hit->normal.z, -0.95f) << x;
    }
}

TEST(Bvh, EmptyMesh)
{
    core::Bvh bvh(std::make_shared<const core::Mesh>());
    EXPECT_FALSE(bvh.intersect({0, 0, 0}, {0, 0, 1}));
}

TEST(Bvh, CacheSharesPerMesh)
{
    core::BvhCache cache;
    auto mesh = std::make_shared<const core::Mesh>(test::makeSphere(500));
    EXPECT_FALSE(cache.ready(mesh.get()));
    auto a = cache.get(mesh);
    EXPECT_TRUE(cache.ready(mesh.get()));
    EXPECT_EQ(a, cache.get(mesh));
}

TEST(Bvh, PerfTwoMillionTriangles)
{
    auto mesh = std::make_shared<const core::Mesh>(test::makeSphere(2'000'000, 25.0f));
    const auto t0 = std::chrono::steady_clock::now();
    core::Bvh bvh(mesh);
    const auto t1 = std::chrono::steady_clock::now();
    std::mt19937 rng(3);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    int hits = 0;
    const Vec3 c = mesh->bounds().center();
    for (int i = 0; i < 10000; ++i) {
        const Vec3 o = c + Vec3{u(rng) * 20, u(rng) * 20, -60};
        hits += bvh.intersect(o, {0, 0, 1}).has_value() ? 1 : 0;
    }
    const auto t2 = std::chrono::steady_clock::now();
    const double buildMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
    const double rayUs = std::chrono::duration<double, std::micro>(t2 - t1).count() / 10000.0;
    std::printf("[ perf ] BVH: %zu triangles built in %.0f ms (%zu nodes), %.2f us per ray\n",
                mesh->triangleCount(), buildMs, bvh.nodeCount(), rayUs);
    EXPECT_GT(hits, 5000);
}

TEST(Bvh, ClosestPointWithinABound)
{
    const core::Bvh bvh(std::make_shared<const core::Mesh>(test::makeBox({-10, -10, 0}, {10, 10, 20})));
    // 2 mm inside the +X face, far from the others.
    const auto p = bvh.closestPoint({8, 0, 10}, 3.0f);
    ASSERT_TRUE(p);
    EXPECT_NEAR(p->x, 10.0f, 1e-4f);
    EXPECT_NEAR(p->y, 0.0f, 1e-4f);
    EXPECT_NEAR(p->z, 10.0f, 1e-4f);
    EXPECT_FALSE(bvh.closestPoint({8, 0, 10}, 1.5f)); // nothing within 1.5 mm
    // Outside, nearest to an edge.
    const auto e = bvh.closestPoint({12, 12, 10}, 5.0f);
    ASSERT_TRUE(e);
    EXPECT_NEAR(e->x, 10.0f, 1e-4f);
    EXPECT_NEAR(e->y, 10.0f, 1e-4f);
}
