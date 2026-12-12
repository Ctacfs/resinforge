#include "mesh_generators.hpp"

#include "resintinker/core/layout.hpp"
#include "resintinker/core/scene.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdio>

using namespace resintinker::core;

namespace {

const BuildVolume kPlate{134.4, 84.0, 165.0};

std::shared_ptr<const Mesh> box(float sx, float sy, float sz)
{
    std::vector<float> p;
    auto v = [&](int i) {
        p.push_back((i & 1) ? sx : 0.0f);
        p.push_back((i & 2) ? sy : 0.0f);
        p.push_back((i & 4) ? sz : 0.0f);
    };
    const int faces[12][3] = {{0, 1, 3}, {0, 3, 2}, {4, 6, 7}, {4, 7, 5}, {0, 4, 5}, {0, 5, 1},
                              {2, 3, 7}, {2, 7, 6}, {0, 2, 6}, {0, 6, 4}, {1, 5, 7}, {1, 7, 3}};
    for (const auto& f : faces) {
        for (int i : f) {
            v(i);
        }
    }
    return std::make_shared<const Mesh>(std::move(p));
}

Rect footprint(Scene& s, ObjectId id)
{
    const Boundsd b = s.worldBounds(id);
    return {{b.min.x, b.min.y}, {b.max.x, b.max.y}};
}

void expectNoOverlap(Scene& s, double spacing)
{
    const auto& objs = s.objects();
    for (std::size_t i = 0; i < objs.size(); ++i) {
        for (std::size_t j = i + 1; j < objs.size(); ++j) {
            EXPECT_FALSE(footprint(s, objs[i].id).overlaps(footprint(s, objs[j].id), spacing - 1e-6))
                << objs[i].name << " overlaps " << objs[j].name;
        }
    }
}

} // namespace

TEST(Layout, FreeSpotPrefersCenter)
{
    const auto c = findFreeSpot({10, 10}, {}, kPlate, 5);
    ASSERT_TRUE(c);
    EXPECT_EQ(c->x, 0);
    EXPECT_EQ(c->y, 0);
}

TEST(Layout, FreeSpotAvoidsOccupiedWithSpacing)
{
    const std::vector<Rect> occupied{Rect::centered({0, 0}, {20, 20})};
    const auto c = findFreeSpot({10, 10}, occupied, kPlate, 5);
    ASSERT_TRUE(c);
    EXPECT_FALSE(Rect::centered(*c, {10, 10}).overlaps(occupied[0], 5 - 1e-9));
    EXPECT_LE(std::hypot(c->x, c->y), 20.0 + 1e-9); // right next to it: 10 + 5 + 5
}

TEST(Layout, FreeSpotNoneWhenFullOrTooLarge)
{
    EXPECT_FALSE(findFreeSpot({200, 10}, {}, kPlate, 0));
    const std::vector<Rect> full{Rect::centered({0, 0}, {134.4, 84})};
    EXPECT_FALSE(findFreeSpot({10, 10}, full, kPlate, 1));
}

TEST(Layout, ArrangeRowsNoOverlapCenteredAndOnPlate)
{
    const std::vector<Vec2d> sizes{{30, 20}, {25, 25}, {40, 10}, {20, 30}, {15, 15}};
    const double spacing = 5;
    const auto centers = arrangeRows(sizes, kPlate, spacing);
    ASSERT_EQ(centers.size(), sizes.size());
    Rect all{{1e9, 1e9}, {-1e9, -1e9}};
    for (std::size_t i = 0; i < sizes.size(); ++i) {
        const Rect r = Rect::centered(centers[i], sizes[i]);
        EXPECT_GE(r.min.x, -kPlate.width / 2 + spacing - 1e-9);
        EXPECT_LE(r.max.x, kPlate.width / 2 - spacing + 1e-9);
        EXPECT_GE(r.min.y, -kPlate.depth / 2 + spacing - 1e-9);
        EXPECT_LE(r.max.y, kPlate.depth / 2 - spacing + 1e-9);
        for (std::size_t j = i + 1; j < sizes.size(); ++j) {
            EXPECT_FALSE(r.overlaps(Rect::centered(centers[j], sizes[j]), spacing - 1e-9)) << i << " vs " << j;
        }
        all.min = {std::min(all.min.x, r.min.x), std::min(all.min.y, r.min.y)};
        all.max = {std::max(all.max.x, r.max.x), std::max(all.max.y, r.max.y)};
    }
    EXPECT_NEAR(all.min.y + all.max.y, 0.0, 1e-9); // block centered in Y
}

TEST(Layout, ArrangeOverflowGoesBeyondFarEdge)
{
    const std::vector<Vec2d> sizes(12, Vec2d{40, 40});
    const auto centers = arrangeRows(sizes, kPlate, 5);
    int beyond = 0;
    for (const auto& c : centers) {
        if (c.y + 20 > kPlate.depth / 2) {
            ++beyond;
            EXPECT_GT(c.y, 0);
        }
        EXPECT_GE(c.y - 20, -kPlate.depth / 2); // nothing falls off the near edge
    }
    EXPECT_GT(beyond, 0);
}

TEST(Layout, TimingFiftyModels)
{
    std::vector<Rect> occupied;
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 50; ++i) {
        if (const auto c = findFreeSpot({8, 6}, occupied, kPlate, 2)) {
            occupied.push_back(Rect::centered(*c, {8, 6}));
        }
    }
    const auto sizes = std::vector<Vec2d>(50, Vec2d{8, 6});
    (void)arrangeRows(sizes, kPlate, 2);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("[ perf ] 50 free-spot searches + arrange: %.2f ms\n", ms);
    EXPECT_EQ(occupied.size(), 50u);
}

TEST(Scene, AddPlacesModelsWithoutOverlap)
{
    Scene s(kPlate);
    const ObjectId a = s.add(box(30, 20, 10), "a", ModelUnit::Millimeter, 5);
    EXPECT_EQ(s.worldBounds(a).center().x, 0);
    const ObjectId b = s.add(box(10, 10, 10), "b", ModelUnit::Millimeter, 5);
    EXPECT_EQ(s.selection(), std::vector<ObjectId>{b});
    expectNoOverlap(s, 5);
    EXPECT_EQ(s.worldBounds(b).min.z, 0);
}

TEST(Scene, UndoRedoRestoresStructureAndPlacement)
{
    Scene s(kPlate);
    const ObjectId a = s.add(box(10, 10, 10), "a", ModelUnit::Millimeter, 5);
    Placement p = s.find(a)->placement;
    p.rotationDeg = {90, 0, 0};
    s.setPlacement(a, p);
    const ObjectId b = s.add(box(10, 10, 10), "b", ModelUnit::Millimeter, 5);
    s.select(b);
    ASSERT_TRUE(s.undo()); // removes b
    EXPECT_EQ(s.objects().size(), 1u);
    EXPECT_TRUE(s.selection().empty()) << "deleted object pruned from the selection";
    ASSERT_TRUE(s.undo()); // a's rotation
    EXPECT_EQ(s.find(a)->placement.rotationDeg, (Vec3d{0, 0, 0}));
    ASSERT_TRUE(s.redo());
    EXPECT_EQ(s.find(a)->placement.rotationDeg, (Vec3d{90, 0, 0}));
}

TEST(Scene, MergeKeysArePerObject)
{
    Scene s(kPlate);
    const ObjectId a = s.add(box(10, 10, 10), "a", ModelUnit::Millimeter, 5);
    const ObjectId b = s.add(box(10, 10, 10), "b", ModelUnit::Millimeter, 5);
    Placement pa = s.find(a)->placement;
    Placement pb = s.find(b)->placement;
    pa.position.x += 1;
    s.setPlacement(a, pa, "pos0");
    pb.position.x += 1;
    s.setPlacement(b, pb, "pos0"); // same field, other object: separate step
    s.undo();
    EXPECT_EQ(s.find(a)->placement.position.x, pa.position.x);
    EXPECT_NE(s.find(b)->placement.position.x, pb.position.x);
}

TEST(Scene, DuplicateSharesMeshAndKeepsOrientation)
{
    Scene s(kPlate);
    const ObjectId a = s.add(box(20, 10, 5), "a", ModelUnit::Inch, 5);
    Placement p = s.find(a)->placement;
    p.unit = ModelUnit::Millimeter;
    p.rotationDeg = {0, 0, 90};
    p.scale = {1.5, 1.5, 1.5};
    s.setPlacement(a, p);
    (void)s.worldBounds(a);
    const std::size_t before = s.boundsCache().computations();
    const auto copies = s.duplicate({a}, 5);
    ASSERT_EQ(copies.size(), 1u);
    const SceneObject* c = s.find(copies[0]);
    EXPECT_EQ(c->mesh, s.find(a)->mesh);
    EXPECT_EQ(c->placement.rotationDeg, p.rotationDeg);
    EXPECT_EQ(c->placement.scale, p.scale);
    EXPECT_EQ(c->placement.unit, p.unit);
    EXPECT_EQ(s.boundsCache().computations(), before) << "duplicate reuses cached bounds";
    EXPECT_EQ(s.selection(), copies);
    expectNoOverlap(s, 5);
}

TEST(Scene, DeleteAndClearAreUndoable)
{
    Scene s(kPlate);
    const ObjectId a = s.add(box(10, 10, 10), "a", ModelUnit::Millimeter, 5);
    const ObjectId b = s.add(box(10, 10, 10), "b", ModelUnit::Millimeter, 5);
    s.remove({a});
    EXPECT_EQ(s.objects().size(), 1u);
    s.clear();
    EXPECT_TRUE(s.empty());
    s.undo();
    ASSERT_EQ(s.objects().size(), 1u);
    EXPECT_EQ(s.objects()[0].id, b);
    s.undo();
    EXPECT_EQ(s.objects().size(), 2u);
    EXPECT_NE(s.find(a), nullptr);
}

TEST(Scene, MoveHitsBoundsCacheRotateRecomputes)
{
    Scene s(kPlate);
    const ObjectId a = s.add(box(10, 10, 10), "a", ModelUnit::Millimeter, 5);
    (void)s.worldBounds(a);
    const std::size_t n = s.boundsCache().computations();
    Placement p = s.find(a)->placement;
    p.position = {7, 3};
    s.setPlacement(a, p);
    (void)s.worldBounds(a);
    EXPECT_EQ(s.boundsCache().computations(), n);
    p.rotationDeg = {45, 0, 0};
    s.setPlacement(a, p);
    (void)s.worldBounds(a);
    EXPECT_EQ(s.boundsCache().computations(), n + 1);
}

TEST(Scene, ArrangeSeparatesOverlappingModels)
{
    Scene s(kPlate);
    std::vector<ObjectId> ids;
    for (int i = 0; i < 4; ++i) {
        ids.push_back(s.add(box(15, 15, 5), "m", ModelUnit::Millimeter, 5));
    }
    for (ObjectId id : ids) {
        Placement p = s.find(id)->placement;
        p.position = {};
        s.setPlacement(id, p);
    }
    s.arrange(5);
    expectNoOverlap(s, 5);
    for (ObjectId id : ids) {
        EXPECT_EQ(s.violations(id), kInsideVolume);
    }
    s.undo();
    EXPECT_EQ(s.find(ids[0])->placement.position, (Vec2d{0, 0}));
}

TEST(Scene, SelectionHelpers)
{
    Scene s(kPlate);
    const ObjectId a = s.add(box(5, 5, 5), "a", ModelUnit::Millimeter, 1);
    const ObjectId b = s.add(box(5, 5, 5), "b", ModelUnit::Millimeter, 1);
    s.select(a);
    s.toggle(b);
    EXPECT_EQ(s.selection().size(), 2u);
    s.toggle(a);
    EXPECT_EQ(s.selection(), std::vector<ObjectId>{b});
    s.selectAll();
    EXPECT_EQ(s.selection().size(), 2u);
    s.select(0);
    EXPECT_TRUE(s.selection().empty());
    s.setSelection({b, 999});
    EXPECT_EQ(s.selection(), std::vector<ObjectId>{b});
}

TEST(Scene, SourcesAreSharedAndReplacedInOneStep)
{
    Scene s(kPlate);
    auto linked = std::make_shared<const ModelSource>(ModelSource{"/a.stl", "aa", 10, "stl", nullptr});
    const ObjectId a = s.add(box(10, 10, 10), "a", ModelUnit::Millimeter, 5, linked);
    const auto copies = s.duplicate({a}, 5);
    ASSERT_EQ(copies.size(), 1u);
    EXPECT_EQ(s.find(copies[0])->source, linked);

    auto embedded = std::make_shared<const ModelSource>(
        ModelSource{"/a.stl", "aa", 10, "stl", std::make_shared<const std::vector<char>>(10, 'x')});
    EXPECT_TRUE(s.replaceSource(linked.get(), embedded));
    EXPECT_EQ(s.find(a)->source, embedded);
    EXPECT_EQ(s.find(copies[0])->source, embedded);
    EXPECT_TRUE(s.find(a)->source->embedded());
    ASSERT_TRUE(s.undo());
    EXPECT_EQ(s.find(a)->source, linked);
    EXPECT_EQ(s.find(copies[0])->source, linked);
    EXPECT_FALSE(s.replaceSource(nullptr, embedded));
}

TEST(Scene, ReplaceAllResetsHistoryAndAddPlacedKeepsPlacement)
{
    Scene s(kPlate);
    (void)s.add(box(10, 10, 10), "old", ModelUnit::Millimeter, 5);
    Placement p;
    p.position = {40, -20};
    p.rotationDeg = {0, 0, 45};
    std::vector<SceneObject> objects(2);
    objects[0].mesh = box(10, 10, 10);
    objects[0].name = "x";
    objects[0].placement = p;
    objects[1].mesh = objects[0].mesh;
    objects[1].name = "y";
    s.replaceAll(objects);
    ASSERT_EQ(s.objects().size(), 2u);
    EXPECT_NE(s.objects()[0].id, s.objects()[1].id);
    EXPECT_EQ(s.objects()[0].placement, p);
    EXPECT_FALSE(s.canUndo());
    EXPECT_TRUE(s.selection().empty());

    Placement q;
    q.position = {-50, 30};
    const ObjectId z = s.addPlaced(box(5, 5, 5), "z", q);
    EXPECT_EQ(s.find(z)->placement, q);
    EXPECT_TRUE(s.canUndo());
}
