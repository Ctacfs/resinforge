#include "mesh_generators.hpp"
#include "test_env.hpp"
#include "resintinker/core/bvh.hpp"
#include "resintinker/core/islands.hpp"
#include "resintinker/core/scene.hpp"
#include "resintinker/core/support.hpp"

#include <chrono>
#include <cstdio>
#include <gtest/gtest.h>
#include <map>
#include <numbers>
#include <numeric>
#include <random>
#include <set>
#include <tuple>

using namespace resintinker;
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

// ---- Tree supports (openspec add-tree-supports) ----

namespace {
// A column under the sphere bottom plus helpers for tree tests.
struct Tree
{
    Fixture f;
    core::ObjectId id = 0;
    core::SupportId sid = 0;
    // A high lift gives the trunk room for branches (the default 5 mm leaves ~2 mm of trunk on this sphere).
    explicit Tree(double lift = 15.0)
    {
        core::SupportPlate plate;
        plate.lift = lift;
        f.scene.setSupportPlate(plate);
        id = f.scene.add(f.sphere, "s", core::ModelUnit::Millimeter, 5);
        sid = *f.scene.addSupport(id, f.supportAt({0.3, 0.2, -50}, {0, 0, 1}));
    }
    const core::Support& support() { return f.scene.objects()[0].supports->supports[0]; }
    core::SupportTip tipAt(double x, double y)
    {
        const auto hit = core::castRay(f.placed(), {x, y, -50}, {0, 0, 1});
        EXPECT_TRUE(hit.has_value());
        return hit ? hit->local : core::SupportTip{};
    }
    core::BranchPlan plan(double x, double y)
    {
        const auto objects = f.placed();
        return core::planBranch(support(), tipAt(x, y), objects[0], objects, f.scene.plate());
    }
    void set(const core::Support& s) { f.scene.setSupports({{id, s}}); }
    core::SupportGeometry geometry(std::vector<core::SupportId> sel = {}, core::SupportId active = 0)
    {
        const auto objects = f.placed();
        return core::buildSupportGeometry(objects[0], objects, f.scene.plate(), sel, active);
    }
};
double angleFromVertical(Vec3d lower, Vec3d upper)
{
    const Vec3d v = upper - lower;
    return std::acos(v.z / core::length(v)) * 180.0 / core::kPiD;
}
} // namespace

TEST(TreeSupport, ProfileFields)
{
    EXPECT_DOUBLE_EQ(core::lightSupports().params.branchDiameter, 0.6);
    EXPECT_DOUBLE_EQ(core::mediumSupports().params.branchDiameter, 0.7);
    EXPECT_DOUBLE_EQ(core::heavySupports().params.branchDiameter, 1.0);
    EXPECT_DOUBLE_EQ(core::mediumSupports().params.maxBranchAngle, 45.0);
    core::SupportParams p;
    p.maxBranchAngle = 5;
    EXPECT_FALSE(p.validate().empty());
    core::SupportProfile prof = core::mediumSupports();
    prof.params.branchDiameter = 0.01;
    EXPECT_FALSE(prof.validate().empty());
}

TEST(TreeSupport, TrunkTopIsTheConeEnd)
{
    Tree t;
    const auto plain = t.geometry().built[0];
    EXPECT_FALSE(plain.tipSteep);
    EXPECT_NEAR(core::length(plain.trunkTop - plain.tipA), 0, 1e-9);
    // Trunk top 0.5 mm sideways and 1.5 mm down from the tip end (mesh coordinates = world here, no
    // rotation): the cone runs from the contact straight to it.
    core::Support s = t.support();
    const auto w = core::solvePlacement(t.f.scene.objects()[0].placement, t.f.sphere->positions());
    const Vec3d endMesh = w.linear.inverse() * (plain.tipA - w.translation);
    s.trunkTop = endMesh + Vec3d{0.5, 0, -1.5};
    t.set(s);
    auto g = t.geometry();
    auto b = g.built[0];
    EXPECT_EQ(b.problem, core::SupportProblem::None);
    EXPECT_NEAR(core::length(b.tipA - b.trunkTop), 0, 1e-9);
    EXPECT_FALSE(b.tipSteep);
    EXPECT_NEAR(b.foot.x, plain.tipA.x + 0.5, 1e-6);
    EXPECT_NEAR(b.contactA.x, plain.contactA.x, 1e-9); // the contact point did not move
    EXPECT_TRUE(closedAndOriented(g.validMesh()));
    // Far sideways: steep, drawn in the steep mesh, still sliced.
    s.trunkTop = endMesh + Vec3d{5, 0, -0.5};
    t.set(s);
    g = t.geometry();
    EXPECT_TRUE(g.built[0].tipSteep && g.built[0].steep());
    EXPECT_EQ(g.invalidCount, 0u);
    EXPECT_GT(g.steep.triangleCount(), 0u);
    EXPECT_EQ(g.validMesh().triangleCount(), g.tips.triangleCount() + g.stems.triangleCount() +
                                                 g.raft.triangleCount() + g.steep.triangleCount());
    // Above the contact: invalid.
    const Vec3d contactMesh = w.linear.inverse() * (plain.contactA - w.translation);
    s.trunkTop = contactMesh + Vec3d{0, 0, 0.2};
    t.set(s);
    EXPECT_EQ(t.geometry().built[0].problem, core::SupportProblem::TrunkAboveTip);
}

TEST(TreeSupport, PlanBranchAtMaxAngle)
{
    Tree t;
    const auto p = t.plan(5.0, 0.2);
    ASSERT_TRUE(p.branch) << p.reason;
    const auto trunk = t.geometry().built[0].trunkTop;
    EXPECT_NEAR(p.node.x, trunk.x, 1e-9);
    EXPECT_LE(p.node.z, trunk.z + 1e-9);
    EXPECT_NEAR(angleFromVertical(p.node, p.end), 45.0, 0.01);
    core::Support s = t.support();
    s.branches.push_back(*p.branch);
    t.set(s);
    const auto g = t.geometry();
    ASSERT_EQ(g.built[0].branches.size(), 1u);
    const auto& br = g.built[0].branches[0];
    EXPECT_FALSE(br.steep);
    EXPECT_NEAR(br.node.z, p.node.z, 1e-9);
    EXPECT_EQ(g.invalidCount, 0u);
    EXPECT_TRUE(closedAndOriented(g.validMesh()));
    // One base: the raft has a single footprint (same as without the branch).
    Tree plain;
    EXPECT_EQ(g.raft.triangleCount(), plain.geometry().raft.triangleCount());

    // Right above the trunk: node at the tip end (or the trunk top).
    const auto above = t.plan(0.6, 0.2);
    ASSERT_TRUE(above.branch) << above.reason;
    EXPECT_NEAR(above.node.z, std::min(above.end.z, trunk.z), 0.3);
}

TEST(TreeSupport, PlanBranchRejections)
{
    Tree t(5.0);
    const auto far = t.plan(5.0, 0.2);
    EXPECT_FALSE(far.branch);
    EXPECT_NE(far.reason.find("too far"), std::string::npos) << far.reason;

    // Bridges cannot grow branches.
    core::Support bridge = t.support();
    bridge.kind = core::SupportKind::Bridge;
    bridge.b = t.tipAt(-5, 0.2);
    const auto objects = t.f.placed();
    const auto pb = core::planBranch(bridge, t.tipAt(5, 0.2), objects[0], objects, t.f.scene.plate());
    EXPECT_FALSE(pb.branch);
    EXPECT_NE(pb.reason.find("column"), std::string::npos);
}

TEST(TreeSupport, InvalidNodesAndSteepBranch)
{
    Tree t;
    const auto p = t.plan(5.0, 0.2);
    ASSERT_TRUE(p.branch);
    core::Support s = t.support();
    core::SupportBranch b = *p.branch;
    b.nodeDepth = 0; // at the trunk top: flatter than 45° → steep, still valid
    s.branches = {b};
    t.set(s);
    auto g = t.geometry();
    EXPECT_EQ(g.invalidCount, 0u);
    EXPECT_TRUE(g.built[0].branches[0].steep);
    EXPECT_GT(g.steep.triangleCount(), 0u);
    b.nodeDepth = 500; // below the base
    s.branches = {b};
    t.set(s);
    g = t.geometry();
    EXPECT_EQ(g.invalidCount, 1u);
    EXPECT_EQ(g.built[0].problem, core::SupportProblem::NodeBelowFoot);
}

TEST(TreeSupport, ActiveMeshAndPickingParts)
{
    Tree t;
    const auto p = t.plan(5.0, 0.2);
    ASSERT_TRUE(p.branch);
    core::Support s = t.support();
    s.branches.push_back(*p.branch);
    t.set(s);
    const auto g = t.geometry({t.sid}, t.sid);
    EXPECT_GT(g.activeTips.triangleCount(), 0u);
    EXPECT_GT(g.activeStems.triangleCount(), 0u);
    EXPECT_EQ(g.selectedTips.triangleCount(), 0u); // the active one is not in the selected meshes
    const auto& b = g.built[0];
    // Trunk from the side, low.
    auto pick = core::pickSupport(g.built, {b.foot.x - 50, b.foot.y, 3.0}, {1, 0, 0});
    ASSERT_TRUE(pick);
    EXPECT_EQ(pick->part, core::SupportPick::Part::Trunk);
    // The branch at its middle, looking along -Y.
    const Vec3d mid = (b.branches[0].end + b.branches[0].node) * 0.5;
    pick = core::pickSupport(g.built, mid + Vec3d{0, 50, 0}, {0, -1, 0});
    ASSERT_TRUE(pick);
    EXPECT_EQ(pick->part, core::SupportPick::Part::Branch);
    EXPECT_EQ(pick->branch, 0);
    // The branch tip near its contact.
    const Vec3d tipMid = (b.branches[0].contact + b.branches[0].end) * 0.5;
    pick = core::pickSupport(g.built, tipMid + Vec3d{0, 50, 0}, {0, -1, 0});
    ASSERT_TRUE(pick);
    EXPECT_EQ(pick->part, core::SupportPick::Part::Tip);
    EXPECT_EQ(pick->branch, 0);
}

TEST(TreeSupport, TiltKeepsNodesOnTheTrunk)
{
    Tree t;
    const auto p = t.plan(5.0, 0.2);
    ASSERT_TRUE(p.branch);
    core::Support s = t.support();
    s.branches.push_back(*p.branch);
    t.set(s);
    auto placement = t.f.scene.objects()[0].placement;
    placement.rotationDeg.x = 15;
    t.f.scene.setPlacement(t.id, placement);
    const auto g = t.geometry();
    const auto& b = g.built[0];
    ASSERT_EQ(b.branches.size(), 1u);
    EXPECT_NEAR(b.branches[0].node.x, b.trunkTop.x, 1e-9); // nodes stay on the vertical trunk
    EXPECT_NEAR(b.branches[0].node.y, b.trunkTop.y, 1e-9);
    EXPECT_NEAR(b.trunkTop.z - b.branches[0].node.z, p.branch->nodeDepth, 1e-9);
}

TEST(TreeSupport, PerfThousandTrees)
{
    Fixture f;
    f.sphere = std::make_shared<const core::Mesh>([] {
        core::Mesh m = test::makeSphere(2'000'000, 25.0f);
        m.placeOnPlate();
        return m;
    }());
    f.scene.add(f.sphere, "s", core::ModelUnit::Millimeter, 5);
    core::SceneObject o = f.scene.objects()[0];
    o.placement.keepOnPlate = false;
    o.placement.elevation = 6;
    f.scene.replaceAll({o});
    auto objects = f.placed();
    auto set = std::make_shared<core::SupportSet>();
    std::mt19937 rng(7);
    std::uniform_real_distribution<double> u(-17, 17), off(-2.5, 2.5);
    while (set->supports.size() < 1000) {
        const double x = u(rng), y = u(rng);
        const auto hit = core::castRay(objects, {x, y, -50}, {0, 0, 1});
        if (!hit) {
            continue;
        }
        core::Support s;
        s.id = set->nextId++;
        s.a = hit->local;
        for (int k = 0; k < 3 && s.branches.size() < 3; ++k) {
            const auto h = core::castRay(objects, {x + off(rng), y + off(rng), -50}, {0, 0, 1});
            if (h) {
                if (auto p = core::planBranch(s, h->local, objects[0], objects, f.scene.plate()); p.branch) {
                    s.branches.push_back(*p.branch);
                }
            }
        }
        set->supports.push_back(s);
    }
    o = f.scene.objects()[0];
    o.supports = set;
    f.scene.replaceAll({o});
    objects = f.placed();
    std::size_t branches = 0;
    for (const auto& s : set->supports) {
        branches += s.branches.size();
    }
    const auto t0 = std::chrono::steady_clock::now();
    const auto g = core::buildSupportGeometry(objects[0], objects, f.scene.plate());
    const double buildMs =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    // One edit = planning a branch + resolving the changed support (the controller rebuilds per support).
    const auto t1 = std::chrono::steady_clock::now();
    const auto hit = core::castRay(objects, {1, 1, -50}, {0, 0, 1});
    ASSERT_TRUE(hit);
    const auto plan = core::planBranch(set->supports[0], hit->local, objects[0], objects, f.scene.plate());
    const auto resolved = core::resolveSupport(set->supports[0], objects[0], objects, f.scene.plate());
    const double editMs =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count();
    // The app rebuilds one 64-support chunk and the raft per edit (openspec add-tree-supports, D2).
    const auto t2 = std::chrono::steady_clock::now();
    const auto chunk = core::buildSupportChunk(objects[0], objects, f.scene.plate(), 512, 64);
    const auto raft = core::buildRaft(set->supports, g.built, f.scene.plate());
    const double chunkMs =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t2).count();
    std::printf("[ perf ] trees: 1000 supports, %zu branches built in %.1f ms (%zu triangles); "
                "plan + resolve one %.3f ms; one 64-support chunk + raft %.2f ms\n",
                branches, buildMs, g.validMesh().triangleCount(), editMs, chunkMs);
    EXPECT_EQ(chunk.built.size(), 64u);
    EXPECT_GT(raft.triangleCount(), 0u);
    EXPECT_GT(branches, 1500u);
    (void)plan;
    (void)resolved;
}

namespace {
// Synthetic trunks for brace planning: columns standing on a raft top at z = 1 with their trunk tops at `top`.
struct Trunks
{
    std::vector<core::Support> supports;
    std::vector<core::BuiltSupport> built;
    void add(double x, double y, double top, core::SupportParams p = core::mediumSupports().params)
    {
        core::Support s;
        s.id = static_cast<core::SupportId>(supports.size() + 1);
        s.params = p;
        core::BuiltSupport b;
        b.id = s.id;
        b.kind = core::SupportKind::Column;
        b.foot = {x, y, 1.0};
        b.trunkTop = {x, y, top};
        supports.push_back(s);
        built.push_back(b);
    }
};
// Base height 0.8 above the foot, brace diameter 0.6 below the top: a top of 27.4 leaves 25 mm of span.
constexpr double kSpanTop = 1.0 + 0.8 + 0.6;

std::set<std::pair<core::SupportId, core::SupportId>> pairsOf(const std::vector<core::BracePair>& plan)
{
    std::set<std::pair<core::SupportId, core::SupportId>> out;
    for (const auto& p : plan) {
        out.insert({p.a, p.b});
    }
    return out;
}
} // namespace

TEST(Bracing, LongTrunksGetEqualBays)
{
    Trunks t;
    t.add(0, 0, kSpanTop + 25.0);
    t.add(6, 0, kSpanTop + 25.0);
    const auto plan = core::planBraces(t.supports, t.built, {});
    ASSERT_EQ(plan.size(), 1u);
    EXPECT_EQ(plan[0].bays, 3);
    ASSERT_EQ(plan[0].diagonals.size(), 6u);
    for (const auto& [p0, p1] : plan[0].diagonals) {
        EXPECT_NEAR(p1.z - p0.z, 25.0 / 3.0, 1e-9);
        EXPECT_NEAR(std::abs(p1.x - p0.x), 6.0, 1e-9); // from one trunk axis to the other
    }
    EXPECT_NEAR(plan[0].diagonals.front().first.z, 1.8, 1e-9); // above the base
    EXPECT_NEAR(plan[0].radius, 0.3, 1e-9);
    const core::Mesh mesh = core::buildBraces(t.supports, t.built, {});
    EXPECT_TRUE(closedAndOriented(mesh));
    EXPECT_LT(mesh.bounds().max.z, kSpanTop + 25.0);       // below the trunk top
    EXPECT_GT(mesh.bounds().max.z, kSpanTop + 25.0 - 0.6); // up to the last bay
}

TEST(Bracing, ShortOrFarOrOffTrunksAreNotBraced)
{
    Trunks shortTrunks;
    shortTrunks.add(0, 0, kSpanTop + 8.0);
    shortTrunks.add(6, 0, kSpanTop + 8.0);
    EXPECT_TRUE(core::planBraces(shortTrunks.supports, shortTrunks.built, {}).empty());

    Trunks far;
    far.add(0, 0, kSpanTop + 25.0);
    far.add(11, 0, kSpanTop + 25.0);
    EXPECT_TRUE(core::planBraces(far.supports, far.built, {}).empty());

    Trunks off;
    core::SupportParams none = core::mediumSupports().params;
    none.braceMaxLinks = 0;
    off.add(0, 0, kSpanTop + 25.0, none);
    off.add(6, 0, kSpanTop + 25.0);
    EXPECT_TRUE(core::planBraces(off.supports, off.built, {}).empty());

    // A pair uses the smaller distance of its two supports.
    Trunks mixed;
    core::SupportParams nearOnly = core::mediumSupports().params;
    nearOnly.braceMaxDistance = 5.0;
    mixed.add(0, 0, kSpanTop + 25.0, nearOnly);
    mixed.add(6, 0, kSpanTop + 25.0);
    EXPECT_TRUE(core::planBraces(mixed.supports, mixed.built, {}).empty());
}

TEST(Bracing, AngleLimitMakesTallerBays)
{
    // 10 mm apart, 25 mm span, 10 mm maximum length: 3 bays of 8.3 mm would be 50° from vertical.
    Trunks t;
    t.add(0, 0, kSpanTop + 25.0);
    t.add(10, 0, kSpanTop + 25.0);
    auto plan = core::planBraces(t.supports, t.built, {});
    ASSERT_EQ(plan.size(), 1u);
    EXPECT_EQ(plan[0].bays, 2); // 12.5 mm bays: 38.7°
    for (const auto& [p0, p1] : plan[0].diagonals) {
        const double angle = std::atan2(std::abs(p1.x - p0.x), p1.z - p0.z) * 180.0 / std::numbers::pi;
        EXPECT_LE(angle, 45.0 + 1e-9);
    }
    // A wider angle keeps the 10 mm length.
    for (auto& s : t.supports) {
        s.params.braceMaxAngle = 60;
    }
    plan = core::planBraces(t.supports, t.built, {});
    ASSERT_EQ(plan.size(), 1u);
    EXPECT_EQ(plan[0].bays, 3);
    // Too short for one bay at the angle: not braced.
    Trunks flat;
    core::SupportParams p = core::mediumSupports().params;
    p.braceMaxUnbraced = 5;
    p.braceMaxAngle = 30; // a bay needs 17.3 mm at 10 mm apart
    flat.add(0, 0, kSpanTop + 12.0, p);
    flat.add(10, 0, kSpanTop + 12.0, p);
    EXPECT_TRUE(core::planBraces(flat.supports, flat.built, {}).empty());
}

TEST(Bracing, LinkLimitTakesTheNearest)
{
    Trunks t;
    core::SupportParams two = core::mediumSupports().params; // 2 braces per trunk
    core::SupportParams many = two;
    many.braceMaxLinks = 8;
    many.braceMaxDistance = 9.0; // the outer trunks are too far from each other (>= 9.2 mm apart)
    t.add(0, 0, kSpanTop + 25.0, two);
    // Five neighbours at 4..8 mm, spread around the centre.
    const double r[] = {4, 5, 6, 7, 8};
    for (int k = 0; k < 5; ++k) {
        const double a = k * 2.0 * std::numbers::pi / 5.0;
        t.add(r[k] * std::cos(a), r[k] * std::sin(a), kSpanTop + 25.0, many);
    }
    const auto pairs = pairsOf(core::planBraces(t.supports, t.built, {}));
    int withCentre = 0;
    for (const auto& [a, b] : pairs) {
        withCentre += a == 1 ? 1 : 0;
    }
    EXPECT_EQ(withCentre, 2);
    EXPECT_TRUE(pairs.count({1, 2}) && pairs.count({1, 3})); // the 4 mm and 5 mm neighbours
}

TEST(Bracing, DeterministicForAnyOrder)
{
    Trunks t;
    std::mt19937 rng(7);
    std::uniform_real_distribution<double> pos(0.0, 30.0), height(10.0, 40.0);
    for (int k = 0; k < 60; ++k) {
        t.add(pos(rng), pos(rng), height(rng));
    }
    const auto first = pairsOf(core::planBraces(t.supports, t.built, {}));
    EXPECT_FALSE(first.empty());
    Trunks shuffled = t;
    std::vector<std::size_t> order(t.supports.size());
    std::iota(order.begin(), order.end(), 0);
    std::shuffle(order.begin(), order.end(), rng);
    for (std::size_t k = 0; k < order.size(); ++k) {
        shuffled.supports[k] = t.supports[order[k]];
        shuffled.built[k] = t.built[order[k]];
    }
    EXPECT_EQ(pairsOf(core::planBraces(shuffled.supports, shuffled.built, {})), first);
}

TEST(Bracing, DiagonalsThroughTheModelAreLeftOut)
{
    Fixture f;
    f.scene.add(f.sphere, "s", core::ModelUnit::Millimeter, 5); // radius 10 at the plate center, z 0..20
    const auto objects = f.placed();
    const auto c = objects[0].translation;
    Trunks t;
    core::SupportParams wide = core::mediumSupports().params;
    wide.braceMaxDistance = 30.0;
    wide.braceMaxAngle = 70.0; // 24 mm apart: 10 mm bays allowed, so the low and high bays differ
    t.add(c.x - 12, c.y, 50.0, wide);
    t.add(c.x + 12, c.y, 50.0, wide);
    const auto plan = core::planBraces(t.supports, t.built, objects);
    ASSERT_EQ(plan.size(), 1u);
    EXPECT_LT(plan[0].diagonals.size(), std::size_t(2 * plan[0].bays)); // the low ones cross the sphere
    EXPECT_GT(plan[0].diagonals.size(), 0u);                             // the high ones stay
    for (const auto& [p0, p1] : plan[0].diagonals) {
        EXPECT_GT(std::min(p0.z, p1.z), 10.0);
    }
}

TEST(Bracing, SignedRaftChamfer)
{
    Fixture f;
    const auto id = f.scene.add(f.sphere, "s", core::ModelUnit::Millimeter, 5);
    f.scene.addSupport(id, f.supportAt({0.3, 0.2, -50}, {0, 0, 1}));
    const auto objects = f.placed();
    auto bottomAndTop = [&](double chamfer) {
        core::SupportPlate plate = f.scene.plate();
        plate.raftChamfer = chamfer;
        plate.clamp();
        const auto g = core::buildSupportGeometry(objects[0], objects, plate);
        const double y = g.built[0].foot.y;
        double bottom = 0, top = 0;
        const auto& p = g.raft.positions();
        for (std::size_t i = 0; i + 2 < p.size(); i += 3) {
            const double r = std::abs(p[i + 1] - y);
            (std::abs(p[i + 2]) < 1e-6 ? bottom : top) = std::max(std::abs(p[i + 2]) < 1e-6 ? bottom : top, r);
        }
        EXPECT_TRUE(closedAndOriented(g.raft));
        return std::pair{bottom, top};
    };
    // Base radius 1.5 + margin 2 at the top.
    const auto [b1, t1] = bottomAndTop(1.0);
    EXPECT_NEAR(t1, 3.5, 0.05);
    EXPECT_NEAR(b1, 4.5, 0.05);
    const auto [b2, t2] = bottomAndTop(-0.5);
    EXPECT_NEAR(t2, 3.5, 0.05);
    EXPECT_NEAR(b2, 3.0, 0.05);
    const auto [b3, t3] = bottomAndTop(-5.0); // limited: the bottom keeps 0.5 mm beyond the base
    EXPECT_NEAR(t3, 3.5, 0.05);
    EXPECT_NEAR(b3, 2.0, 0.05);
}

TEST(Bracing, PerfTwoThousandTrunks)
{
    Fixture f;
    f.scene.add(f.sphere, "s", core::ModelUnit::Millimeter, 5);
    const auto objects = f.placed();
    Trunks t;
    for (int i = 0; i < 50; ++i) {
        for (int j = 0; j < 40; ++j) {
            t.add(-150 + 3.0 * i, -80 + 3.0 * j, 40.0); // a field next to the model
        }
    }
    (void)core::buildBraces(t.supports, t.built, objects); // warm-up
    const auto tp = std::chrono::steady_clock::now();
    const auto plan = core::planBraces(t.supports, t.built, objects);
    std::printf("brace planning: %.2f ms, %zu pairs\n",
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - tp).count(), plan.size());
    const auto t0 = std::chrono::steady_clock::now();
    const core::Mesh mesh = core::buildBraces(t.supports, t.built, objects);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("braces for 2000 trunks: %.2f ms, %zu triangles\n", ms, mesh.triangleCount());
    EXPECT_GT(mesh.triangleCount(), 0u);
#if defined(NDEBUG)
    if (!test::onCi()) {
        EXPECT_LT(ms, 25.0); // worst case: every trunk long and braced (~500k triangles)
    }
#endif
}
