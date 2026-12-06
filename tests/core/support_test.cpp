#include "mesh_generators.hpp"
#include "resinforge/core/bvh.hpp"
#include "resinforge/core/islands.hpp"
#include "resinforge/core/scene.hpp"
#include "resinforge/core/support.hpp"

#include <chrono>
#include <cstdio>
#include <gtest/gtest.h>
#include <map>
#include <random>
#include <tuple>

using namespace resinforge;
using core::Vec3d;

namespace {

core::BuildVolume volume()
{
    return {200, 120, 200};
}

struct Fixture
{
    core::Scene scene{volume()};
    core::BvhCache bvhs;
    std::shared_ptr<const core::Mesh> sphere = std::make_shared<const core::Mesh>([] {
        core::Mesh m = test::makeSphere(4000, 10.0f);
        m.placeOnPlate();
        return m;
    }());

    std::vector<core::PlacedObject> placed()
    {
        std::vector<core::PlacedObject> out;
        for (const auto& o : scene.objects()) {
            const auto w = core::solvePlacement(o.placement, o.mesh->positions());
            out.push_back({&o, bvhs.get(o.mesh), w.linear, w.translation});
        }
        return out;
    }
    // Tip at the surface point hit by a ray (world), in mesh coordinates.
    core::Support supportAt(Vec3d origin, Vec3d dir, core::SupportParams params = {})
    {
        const auto hit = core::castRay(placed(), origin, dir);
        EXPECT_TRUE(hit.has_value());
        core::Support s;
        if (hit) {
            s.a = hit->local;
        }
        s.params = params;
        return s;
    }
};

// Every directed edge must have its reverse: closed, consistently oriented surfaces.
bool closedAndOriented(const core::Mesh& mesh)
{
    using Key = std::tuple<float, float, float>;
    std::map<std::pair<Key, Key>, int> edges;
    const auto& p = mesh.positions();
    for (std::size_t t = 0; t < mesh.triangleCount(); ++t) {
        Key v[3];
        for (int i = 0; i < 3; ++i) {
            v[i] = {p[t * 9 + i * 3], p[t * 9 + i * 3 + 1], p[t * 9 + i * 3 + 2]};
        }
        if (v[0] == v[1] || v[1] == v[2] || v[0] == v[2]) {
            continue;
        }
        for (int i = 0; i < 3; ++i) {
            ++edges[{v[i], v[(i + 1) % 3]}];
        }
    }
    for (const auto& [e, n] : edges) {
        auto it = edges.find({e.second, e.first});
        if (it == edges.end() || it->second != n) {
            return false;
        }
    }
    return true;
}

double signedVolume(const core::Mesh& mesh)
{
    double v = 0;
    const auto& p = mesh.positions();
    for (std::size_t t = 0; t < mesh.triangleCount(); ++t) {
        const float* q = p.data() + t * 9;
        const Vec3d a{q[0], q[1], q[2]}, b{q[3], q[4], q[5]}, c{q[6], q[7], q[8]};
        v += core::dot(a, core::cross(b, c)) / 6.0;
    }
    return v;
}

} // namespace

TEST(Support, ZRotationDetection)
{
    const core::Mat3d id;
    EXPECT_TRUE(core::isZRotationOrIdentity(id, id));
    EXPECT_TRUE(core::isZRotationOrIdentity(id, core::rotationFromEuler({0, 0, 37})));
    EXPECT_TRUE(core::isZRotationOrIdentity(core::rotationFromEuler({20, 0, 0}),
                                            core::rotationFromEuler({0, 0, 90}) *
                                                core::rotationFromEuler({20, 0, 0})));
    EXPECT_FALSE(core::isZRotationOrIdentity(id, core::rotationFromEuler({20, 0, 0})));
    EXPECT_FALSE(core::isZRotationOrIdentity(id, core::Mat3d::uniform(1.5)));
    EXPECT_FALSE(core::isZRotationOrIdentity(id, core::Mat3d::scale({-1, 1, 1}))); // mirror
}

TEST(Support, FirstSupportLiftsAndUndoRemoves)
{
    Fixture f;
    const auto id = f.scene.add(f.sphere, "s", core::ModelUnit::Millimeter, 5);
    const auto s = f.supportAt({0.3, 0.2, -50}, {0, 0, 1});
    const auto sid = f.scene.addSupport(id, s);
    ASSERT_TRUE(sid);
    const auto& o = f.scene.objects()[0];
    EXPECT_FALSE(o.placement.keepOnPlate);
    EXPECT_DOUBLE_EQ(o.placement.elevation, f.scene.plate().modelElevation());
    EXPECT_EQ(o.supports->supports.size(), 1u);
    EXPECT_TRUE(f.scene.undo());
    EXPECT_TRUE(f.scene.objects()[0].placement.keepOnPlate);
    EXPECT_FALSE(f.scene.objects()[0].supports && !f.scene.objects()[0].supports->supports.empty());
    EXPECT_TRUE(f.scene.redo());
    EXPECT_EQ(f.scene.removeSupports({{id, *sid}}), 1u);
    EXPECT_TRUE(f.scene.objects()[0].supports->supports.empty());
    EXPECT_FALSE(f.scene.objects()[0].placement.keepOnPlate); // stays where it is
}

TEST(Support, SetSupportsStepAndGesture)
{
    Fixture f;
    const auto id = f.scene.add(f.sphere, "s", core::ModelUnit::Millimeter, 5);
    const auto a = *f.scene.addSupport(id, f.supportAt({0.3, 0.2, -50}, {0, 0, 1}));
    const auto b = *f.scene.addSupport(id, f.supportAt({5.0, 0.2, -50}, {0, 0, 1}));
    const auto original = *f.scene.objects()[0].supports;
    // Single step: change both, one undo restores both.
    core::Support sa = *original.find(a), sb = *original.find(b);
    sa.params.stemDiameter = 1.4;
    sb.params.stemDiameter = 1.4;
    EXPECT_TRUE(f.scene.setSupports({{id, sa}, {id, sb}}));
    EXPECT_DOUBLE_EQ(f.scene.objects()[0].supports->find(b)->params.stemDiameter, 1.4);
    EXPECT_FALSE(f.scene.setSupports({{id, sa}})); // no change
    EXPECT_FALSE(f.scene.setSupports({{id + 99, sa}}));
    f.scene.undo();
    EXPECT_EQ(*f.scene.objects()[0].supports, original);
    // Gesture: many updates, one undo step; cancel restores without a step.
    for (int i = 1; i <= 5; ++i) {
        core::Support moved = *original.find(a);
        moved.a.point.x += 0.1 * i;
        f.scene.setSupports({{id, moved}}, "drag", true);
    }
    f.scene.endGesture(0, "drag");
    EXPECT_NEAR(f.scene.objects()[0].supports->find(a)->a.point.x, original.find(a)->a.point.x + 0.5, 1e-9);
    f.scene.undo();
    EXPECT_EQ(*f.scene.objects()[0].supports, original);
    core::Support moved = *original.find(a);
    moved.a.point.x += 1.0;
    f.scene.setSupports({{id, moved}}, "drag", true);
    EXPECT_TRUE(f.scene.cancelGesture(0, "drag"));
    EXPECT_EQ(*f.scene.objects()[0].supports, original);
    f.scene.undo(); // the undo before the gesture: removes the second support
    EXPECT_EQ(f.scene.objects()[0].supports->supports.size(), 1u);
}

TEST(Support, TiltMarksZRotationDoesNot)
{
    Fixture f;
    const auto id = f.scene.add(f.sphere, "s", core::ModelUnit::Millimeter, 5);
    f.scene.addSupport(id, f.supportAt({0.3, 0.2, -50}, {0, 0, 1}));
    core::Placement p = f.scene.objects()[0].placement;
    p.rotationDeg = {0, 0, 90};
    f.scene.setPlacement(id, p);
    EXPECT_FALSE(f.scene.objects()[0].supports->changedAfterSupports);
    p.position = {10, 5};
    f.scene.setPlacement(id, p);
    EXPECT_FALSE(f.scene.objects()[0].supports->changedAfterSupports);
    p.rotationDeg = {20, 0, 90};
    f.scene.setPlacement(id, p);
    EXPECT_TRUE(f.scene.objects()[0].supports->changedAfterSupports);
    f.scene.undo();
    EXPECT_FALSE(f.scene.objects()[0].supports->changedAfterSupports);
    p.scale = {1.2, 1.2, 1.2};
    p.rotationDeg = {0, 0, 90};
    f.scene.setPlacement(id, p);
    EXPECT_TRUE(f.scene.objects()[0].supports->changedAfterSupports);
}

TEST(Support, PlateSettingsReLift)
{
    Fixture f;
    const auto id = f.scene.add(f.sphere, "s", core::ModelUnit::Millimeter, 5);
    f.scene.addSupport(id, f.supportAt({0.3, 0.2, -50}, {0, 0, 1}));
    core::SupportPlate plate = f.scene.plate();
    plate.lift = 8;
    plate.raftThickness = 1.5;
    f.scene.setSupportPlate(plate);
    EXPECT_DOUBLE_EQ(f.scene.objects()[0].placement.elevation, 9.5);
    f.scene.clear();
    EXPECT_DOUBLE_EQ(f.scene.plate().lift, 8); // plate settings survive clearing the models
}

TEST(Support, ColumnGeometryIsClosedAndStandsOnTheRaft)
{
    Fixture f;
    const auto id = f.scene.add(f.sphere, "s", core::ModelUnit::Millimeter, 5);
    f.scene.addSupport(id, f.supportAt({0.3, 0.2, -50}, {0, 0, 1}));
    const auto objects = f.placed();
    const auto g = core::buildSupportGeometry(objects[0], objects, f.scene.plate());
    ASSERT_EQ(g.built.size(), 1u);
    EXPECT_EQ(g.invalidCount, 0u);
    const auto& b = g.built[0];
    EXPECT_FALSE(b.onModel);
    EXPECT_NEAR(b.contactA.z, f.scene.plate().modelElevation(), 0.05);
    EXPECT_NEAR(b.foot.z, f.scene.plate().raftTop(), 1e-9);
    EXPECT_TRUE(closedAndOriented(g.validMesh()));
    EXPECT_GT(signedVolume(g.validMesh()), 0);
    // Raft: footprint ± (base radius + margin + chamfer) at the bottom.
    const auto bb = g.validMesh().bounds();
    const double r = 1.5 + 2.0 + 1.0;
    EXPECT_NEAR(bb.min.x, b.foot.x - r, 0.05);
    EXPECT_NEAR(bb.max.y, b.foot.y + r, 0.05);
    EXPECT_NEAR(bb.min.z, 0.0, 1e-6);

    core::SupportPlate noRaft = f.scene.plate();
    noRaft.raft = false;
    const auto g2 = core::buildSupportGeometry(objects[0], objects, noRaft);
    EXPECT_NEAR(g2.validMesh().bounds().min.z, 0.0, 1e-6);
    EXPECT_LT(g2.validMesh().bounds().max.x - g2.validMesh().bounds().min.x, 3.1); // no raft: just the base
}

TEST(Support, GeometryParts)
{
    Fixture f;
    const auto id = f.scene.add(f.sphere, "s", core::ModelUnit::Millimeter, 5);
    f.scene.addSupport(id, f.supportAt({-6.0, 0.2, -50}, {0, 0, 1}));
    f.scene.addSupport(id, f.supportAt({6.0, 0.2, -50}, {0, 0, 1}));
    const auto objects = f.placed();
    const auto g = core::buildSupportGeometry(objects[0], objects, f.scene.plate());
    // Each part is closed on its own (shown/hidden separately) and they add up to the sliced mesh.
    for (const core::Mesh* m : {&g.tips, &g.stems, &g.raft}) {
        ASSERT_GT(m->triangleCount(), 0u);
        EXPECT_TRUE(closedAndOriented(*m));
    }
    EXPECT_EQ(g.validMesh().triangleCount(),
              g.tips.triangleCount() + g.stems.triangleCount() + g.raft.triangleCount());
    EXPECT_NEAR(g.raft.bounds().max.z, f.scene.plate().raftTop(), 1e-6); // raft part is only the raft
    EXPECT_GT(g.tips.bounds().min.z, f.scene.plate().raftTop() + 1.0);   // tips are up at the model
    // Selection moves parts to the selected meshes; the sliced total stays the same.
    const auto sel = core::buildSupportGeometry(objects[0], objects, f.scene.plate(), {g.built[0].id});
    EXPECT_GT(sel.selectedTips.triangleCount(), 0u);
    EXPECT_EQ(sel.validMesh().triangleCount(), g.validMesh().triangleCount());
}

TEST(Support, SeparateRaftPads)
{
    Fixture f;
    const auto id = f.scene.add(f.sphere, "s", core::ModelUnit::Millimeter, 5);
    f.scene.addSupport(id, f.supportAt({-6.0, 0.2, -50}, {0, 0, 1}));
    f.scene.addSupport(id, f.supportAt({6.0, 0.2, -50}, {0, 0, 1}));
    const auto objects = f.placed();
    core::SupportPlate plate = f.scene.plate();
    const auto merged = core::buildSupportGeometry(objects[0], objects, plate);
    plate.raftMerged = false;
    const auto pads = core::buildSupportGeometry(objects[0], objects, plate);
    ASSERT_EQ(pads.invalidCount, 0u);
    EXPECT_TRUE(closedAndOriented(pads.validMesh()));
    // Same outer extent, but the gap between the pads is empty: less volume than one raft around both.
    EXPECT_NEAR(pads.validMesh().bounds().min.x, merged.validMesh().bounds().min.x, 0.05);
    EXPECT_NEAR(pads.validMesh().bounds().max.x, merged.validMesh().bounds().max.x, 0.05);
    EXPECT_LT(signedVolume(pads.validMesh()), signedVolume(merged.validMesh()) - 20.0);
    // Each pad: radius base + margin at the top (1.5 + 2), + chamfer at the bottom.
    const double y = pads.built[0].foot.y;
    EXPECT_NEAR(pads.validMesh().bounds().max.y, y + 1.5 + 2.0 + 1.0, 0.05);
}

TEST(Support, BlockedPathEndsOnTheModelBelow)
{
    Fixture f;
    const auto low = f.scene.add(f.sphere, "low", core::ModelUnit::Millimeter, 5);
    const auto high = f.scene.add(f.sphere, "high", core::ModelUnit::Millimeter, 5);
    core::Placement pl = f.scene.objects()[0].placement;
    f.scene.setPlacement(high, pl);                                     // same XY as the lower sphere
    f.scene.addSupport(high, f.supportAt({0.3, 0.2, 100}, {0, 0, -1})); // placeholder, replaced below
    // Lift the upper sphere above the lower one, then support its bottom.
    core::Placement up = f.scene.objects()[1].placement;
    up.keepOnPlate = false;
    up.elevation = 30;
    f.scene.setPlacement(high, up);
    f.scene.clearSupports({high});
    const auto objects0 = f.placed();
    const auto hit = core::castRay(objects0, {0.3, 0.2, 25}, {0, 0, 1});
    ASSERT_TRUE(hit);
    EXPECT_EQ(hit->objectIndex, 1u);
    core::Support s;
    s.a = hit->local;
    f.scene.addSupport(high, s);
    up.elevation = 30; // addSupport only lifts the first support of an empty set; keep 30 for this test
    f.scene.setPlacement(high, up);
    const auto objects = f.placed();
    const auto g = core::buildSupportGeometry(objects[1], objects, f.scene.plate());
    ASSERT_EQ(g.built.size(), 1u);
    EXPECT_TRUE(g.built[0].onModel);
    EXPECT_NEAR(g.built[0].contactB.z, 20.0, 0.1); // top of the lower sphere
    EXPECT_TRUE(closedAndOriented(g.validMesh()));
    (void)low;
}

TEST(Support, InvalidCases)
{
    Fixture f;
    const auto id = f.scene.add(f.sphere, "s", core::ModelUnit::Millimeter, 5);
    f.scene.addSupport(id, f.supportAt({0.3, 0.2, 100}, {0, 0, -1})); // top of the sphere: faces up
    core::Support bridge;
    bridge.kind = core::SupportKind::Bridge;
    const auto objects0 = f.placed();
    bridge.a = core::castRay(objects0, {-50, 0.2, 10.3}, {1, 0, 0})->local;
    bridge.b =
        core::castRay(objects0, {50, 0.2, 10.3}, {-1, 0, 0})->local; // opposite sides: through the model
    f.scene.addSupport(id, bridge);
    const auto objects = f.placed();
    const auto g = core::buildSupportGeometry(objects[0], objects, f.scene.plate());
    ASSERT_EQ(g.built.size(), 2u);
    EXPECT_EQ(g.built[0].problem, core::SupportProblem::FacesUp);
    EXPECT_EQ(g.built[1].problem, core::SupportProblem::BridgeBlocked);
    EXPECT_EQ(g.invalidCount, 2u);
    EXPECT_TRUE(g.validMesh().empty());
    EXPECT_FALSE(g.invalid.empty());
}

TEST(Support, BridgeBetweenTwoPoints)
{
    Fixture f;
    const auto id = f.scene.add(f.sphere, "s", core::ModelUnit::Millimeter, 5);
    const auto objects0 = f.placed();
    core::Support bridge;
    bridge.kind = core::SupportKind::Bridge;
    bridge.a = core::castRay(objects0, {-3, 0.2, -50}, {0, 0, 1})->local;
    bridge.b = core::castRay(objects0, {3, 0.2, -50}, {0, 0, 1})->local;
    f.scene.addSupport(id, bridge);
    const auto objects = f.placed();
    const auto g = core::buildSupportGeometry(objects[0], objects, f.scene.plate());
    ASSERT_EQ(g.built.size(), 1u);
    EXPECT_EQ(g.built[0].problem, core::SupportProblem::None);
    EXPECT_TRUE(closedAndOriented(g.validMesh()));
    // No raft for a model with bridges only.
    EXPECT_GT(g.validMesh().bounds().min.z, 1.0);
}

TEST(Support, PickingAndSelection)
{
    Fixture f;
    const auto id = f.scene.add(f.sphere, "s", core::ModelUnit::Millimeter, 5);
    const auto sid = f.scene.addSupport(id, f.supportAt({0.3, 0.2, -50}, {0, 0, 1}));
    const auto objects = f.placed();
    const auto g = core::buildSupportGeometry(objects[0], objects, f.scene.plate(), {*sid});
    EXPECT_TRUE(g.raft.triangleCount() > 0); // the raft stays with the unselected parts
    EXPECT_TRUE(g.selectedTips.triangleCount() > 0 && g.selectedStems.triangleCount() > 0);
    const auto& b = g.built[0];
    const auto pick = core::pickSupport(g.built, {b.foot.x - 50, b.foot.y, 3.0}, {1, 0, 0});
    ASSERT_TRUE(pick);
    EXPECT_EQ(pick->id, *sid);
    EXPECT_NEAR(pick->t, 50 - 0.65, 0.2);
    EXPECT_FALSE(core::pickSupport(g.built, {b.foot.x - 50, b.foot.y + 10, 3.0}, {1, 0, 0}));
}

TEST(Support, PerfThousandSupports)
{
    Fixture f;
    f.sphere = std::make_shared<const core::Mesh>([] {
        core::Mesh m = test::makeSphere(2'000'000, 25.0f);
        m.placeOnPlate();
        return m;
    }());
    const auto id = f.scene.add(f.sphere, "s", core::ModelUnit::Millimeter, 5);
    auto set = std::make_shared<core::SupportSet>();
    std::mt19937 rng(5);
    std::uniform_real_distribution<double> u(-18, 18);
    const auto objects0 = f.placed();
    while (set->supports.size() < 1000) {
        const auto hit = core::castRay(objects0, {u(rng), u(rng), -50}, {0, 0, 1});
        if (hit) {
            core::Support s;
            s.id = set->nextId++;
            s.a = hit->local;
            set->supports.push_back(s);
        }
    }
    core::SceneObject o = f.scene.objects()[0];
    o.supports = set;
    o.placement.keepOnPlate = false;
    o.placement.elevation = 6;
    f.scene.replaceAll({o});
    const auto objects = f.placed();
    const auto t0 = std::chrono::steady_clock::now();
    const auto g = core::buildSupportGeometry(objects[0], objects, f.scene.plate());
    std::printf("[ perf ] parts: tips %zu, stems %zu, raft %zu triangles\n", g.tips.triangleCount(),
                g.stems.triangleCount(), g.raft.triangleCount());
    const double ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    const auto t1 = std::chrono::steady_clock::now();
    const auto hit = core::castRay(objects, {1, 1, -50}, {0, 0, 1});
    const auto pick = core::pickSupport(g.built, {-80, 0, 3}, {1, 0, 0});
    const double pickUs =
        std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t1).count();
    std::printf(
        "[ perf ] supports: 1000 on %zu triangles built in %.1f ms (%zu triangles), ray + pick %.0f us\n",
        f.sphere->triangleCount(), ms, g.validMesh().triangleCount(), pickUs);
    EXPECT_EQ(g.invalidCount, 0u);
    EXPECT_TRUE(hit && pick);
    (void)id;

    // Island check budget (openspec support-islands): slice model + supports at 0.05 mm on the Mono 4K,
    // detect.
    core::SliceInput in = core::SliceInput::forPrinter(core::photonMono4K(), 0.05, 4);
    in.objects.push_back({f.sphere, objects[0].linear, objects[0].translation});
    in.objects.push_back({std::make_shared<const core::Mesh>(g.validMesh()), core::Mat3d::identity(), {}});
    const auto s0 = std::chrono::steady_clock::now();
    const auto sliced = core::slice(in);
    const auto s1 = std::chrono::steady_clock::now();
    ASSERT_TRUE(sliced);
    const auto islands = core::findIslands(*sliced);
    const auto s2 = std::chrono::steady_clock::now();
    const double sliceMs = std::chrono::duration<double, std::milli>(s1 - s0).count();
    const double detectMs = std::chrono::duration<double, std::milli>(s2 - s1).count();
    std::printf(
        "[ perf ] island check: %zu layers, slice %.0f ms + detection %.0f ms = %.0f ms (%zu islands)\n",
        sliced->layers.size(), sliceMs, detectMs, sliceMs + detectMs, islands.size());
}
