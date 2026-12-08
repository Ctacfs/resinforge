#include "mesh_generators.hpp"
#include "resinforge/core/bvh.hpp"
#include "resinforge/core/hollow.hpp"
#include "resinforge/core/islands.hpp"
#include "resinforge/core/printstats.hpp"
#include "resinforge/core/scene.hpp"
#include "resinforge/core/slicer.hpp"

#include <cmath>
#include <numbers>
#include <cstdio>
#include <cstdlib>
#include <gtest/gtest.h>
#include <optional>
#include <thread>

using namespace resinforge;
using core::Mat3d;
using core::SliceInput;
using core::Vec3d;

namespace {

// True on CI runners (GitHub Actions sets CI). MSVC deprecates std::getenv (C4996).
[[maybe_unused]] bool onCi()
{
#ifdef _MSC_VER
    std::size_t size = 0;
    return getenv_s(&size, nullptr, 0, "CI") == 0 && size > 0;
#else
    return std::getenv("CI") != nullptr;
#endif
}

std::shared_ptr<const core::Mesh> share(core::Mesh m)
{
    return std::make_shared<const core::Mesh>(std::move(m));
}

// 1000 × 1000 px over 100 × 100 mm (0.1 mm pixels), 0.1 mm layers: the cavity grid is one pixel × one layer.
SliceInput screen(double layer = 0.1, int aa = 1)
{
    SliceInput in;
    in.resolutionX = 1000;
    in.resolutionY = 1000;
    in.screenWidthMm = 100;
    in.screenDepthMm = 100;
    in.layerHeightMm = layer;
    in.antiAliasing = aa;
    return in;
}

core::SliceObject object(std::shared_ptr<const core::Mesh> mesh, Vec3d t, double wall,
                         std::vector<core::HoleCylinder> holes = {}, bool hollow = true,
                         std::optional<core::InfillSettings> infill = {})
{
    core::SliceObject o;
    o.mesh = std::move(mesh);
    o.translation = t;
    if (hollow) {
        auto h = std::make_shared<core::SliceHollow>();
        h->wallMm = wall;
        h->holes = std::move(holes);
        h->infill = infill;
        o.hollow = h;
    }
    o.tag = 7;
    return o;
}

double volumeMm3(const core::SliceResult& r)
{
    double v = 0;
    for (std::size_t i = 0; i < r.layers.size(); ++i) {
        v += r.layerAreaMm2(i) * r.layerHeightMm;
    }
    return v;
}

// Pixel at world (x, y) of layer at height z.
std::uint8_t pixelAt(const core::SliceResult& r, double x, double y, double z)
{
    const int layer = int(z / r.layerHeightMm);
    const int px = int((x + 50.0) / r.pixelWidthMm), py = int((y + 50.0) / r.pixelDepthMm);
    return r.layers[std::size_t(layer)].pixel(px, py);
}

} // namespace

TEST(Hollow, StateValidationAndCylinders)
{
    core::HollowState s;
    EXPECT_TRUE(s.validate().empty());
    s.wall = 0.2;
    EXPECT_FALSE(s.validate().empty());
    s.wall = 2;
    core::DrainHole h;
    h.id = 1;
    h.at = {{0, 0, 10}, {0, 0, 1}};
    h.depth = 4;
    h.channels.push_back({{5, 0, 8}, {1, 0, 0}});
    s.holes.push_back(h);
    EXPECT_TRUE(s.validate().empty());
    EXPECT_EQ(s.find(1), &s.holes[0]);
    // World: scale 2 in X, moved up 1 mm.
    const auto c = core::holeCylinders(s, Mat3d::scale({2, 1, 1}), {0, 0, 1});
    ASSERT_EQ(c.size(), 2u);
    EXPECT_NEAR(c[0].a.z, 11.5, 1e-9); // 0.5 mm outside along the normal
    EXPECT_NEAR(c[0].b.z, 7.0, 1e-9);  // 4 mm deep
    EXPECT_NEAR(c[0].radius, 1.5, 1e-9);
    // Channel end at world (10, 0, 9): from 0.5 mm outside it to the hole's mouth at (0, 0, 11).
    EXPECT_NEAR(c[1].a.x, 10.5, 1e-9);
    EXPECT_NEAR(c[1].b.x, 0.0, 1e-9);
    EXPECT_NEAR(c[1].b.z, 11.0, 1e-9);
    EXPECT_TRUE(core::insideCylinder(c[0], {0.5, 0.5, 9}));
    EXPECT_FALSE(core::insideCylinder(c[0], {0, 0, 6.5})); // below the inner end (flat end)
}

TEST(Hollow, SceneSetHollowUndoAndDuplicate)
{
    core::Scene scene(core::BuildVolume{100, 100, 100});
    const auto id = scene.add(share(test::makeSphere(2000, 10)), "s", core::ModelUnit::Millimeter, 2);
    auto st = std::make_shared<core::HollowState>();
    st->enabled = true;
    EXPECT_TRUE(scene.setHollow(id, st));
    EXPECT_TRUE(scene.find(id)->hollowed());
    EXPECT_FALSE(scene.setHollow(id, std::make_shared<core::HollowState>(*st))); // same values
    const auto copies = scene.duplicate({id}, 2);
    ASSERT_EQ(copies.size(), 1u);
    EXPECT_TRUE(scene.find(copies[0])->hollowed());
    scene.undo(); // duplicate
    scene.undo(); // hollow
    EXPECT_FALSE(scene.find(id)->hollowed());
}

TEST(Hollow, SphereShellAndClosedCavity)
{
    // Sphere r = 20 mm centered at z = 25 (lifted: the plate below is open), wall 2 mm.
    SliceInput in = screen();
    in.objects.push_back(object(share(test::makeSphere(40000, 20.0f)), {0, 0, 25}, 2.0));
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    // Middle layer: a 2 mm ring.
    EXPECT_EQ(pixelAt(*r, 0, 0, 25), 0);
    EXPECT_EQ(pixelAt(*r, 19.0, 0, 25), 255);
    EXPECT_EQ(pixelAt(*r, 17.0, 0, 25), 0);
    // Floor and ceiling: 1 mm above the bottom and 1 mm below the top the center is solid.
    EXPECT_EQ(pixelAt(*r, 0, 0, 6.0), 255);
    EXPECT_EQ(pixelAt(*r, 0, 0, 44.0), 255);
    const double shell = 4.0 / 3.0 * core::kPiD * (20.0 * 20.0 * 20.0 - 18.0 * 18.0 * 18.0);
    EXPECT_NEAR(volumeMm3(*r), shell, shell * 0.03);
    // No hole: one closed cavity of about the inner sphere.
    ASSERT_EQ(r->trapped.size(), 1u);
    const double inner = 4.0 / 3.0 * core::kPiD * 18.0 * 18.0 * 18.0;
    EXPECT_NEAR(r->trapped[0].volumeMm3, inner, inner * 0.05);
    EXPECT_EQ(r->trapped[0].object, 7u);
    EXPECT_NEAR(r->trapped[0].center.z, 25.0, 0.3);
    EXPECT_NEAR(r->trapped[0].center.x, 0.0, 0.3);
}

TEST(Hollow, HoleOpensTheCavity)
{
    SliceInput in = screen();
    // Hole on the side at (20, 0, 25) pointing inward, 3 mm wide, 4 mm deep (through the 2 mm wall).
    core::HoleCylinder hole{{20.5, 0, 25}, {16, 0, 25}, 1.5};
    in.objects.push_back(object(share(test::makeSphere(40000, 20.0f)), {0, 0, 25}, 2.0, {hole}));
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    EXPECT_EQ(pixelAt(*r, 19.0, 0, 25), 0);     // the wall is cut at the hole
    EXPECT_EQ(pixelAt(*r, 19.0, 3.0, 25), 255); // next to it the wall stays
    EXPECT_TRUE(r->trapped.empty());
}

TEST(Hollow, ThinPartStaysSolidAndSolidObjectsMerge)
{
    SliceInput in = screen();
    // 3 mm thick plate: thinner than twice the wall, nothing to hollow.
    in.objects.push_back(object(share(test::makeBox({-10, -10, 0}, {10, 10, 3})), {0, 0, 5}, 2.0));
    // A solid (not hollowed) box overlapping a hollowed sphere's cavity stays solid.
    in.objects.push_back(object(share(test::makeSphere(20000, 15.0f)), {30, 30, 30}, 2.0));
    in.objects.push_back(object(share(test::makeBox({-2, -2, -2}, {2, 2, 2})), {30, 30, 30}, 0, {}, false));
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    EXPECT_EQ(pixelAt(*r, 0, 0, 6.5), 255);
    EXPECT_EQ(pixelAt(*r, 30, 30, 30), 255);   // the solid box
    EXPECT_EQ(pixelAt(*r, 35, 30, 30), 0);     // the sphere's cavity around it
    EXPECT_EQ(pixelAt(*r, 44.0, 30, 30), 255); // the sphere's wall
}

TEST(Hollow, ModelOnThePlateNeedsAChannel)
{
    // 20 mm cube standing on the plate, wall 2 mm. A hole in the bottom face goes up into the cavity, but the
    // plate closes it; a channel from the hole axis to the side wall opens it.
    auto cube = share(test::makeBox({-10, -10, 0}, {10, 10, 20}));
    core::HollowState st;
    st.enabled = true;
    st.wall = 2;
    core::DrainHole h;
    h.at = {{0, 0, 0}, {0, 0, -1}};
    h.depth = 4;
    st.holes.push_back(h);
    auto run = [&](const core::HollowState& s) {
        SliceInput in = screen();
        in.objects.push_back(object(cube, {}, s.wall, core::holeCylinders(s, Mat3d::identity(), {})));
        return core::slice(in);
    };
    auto r = run(st);
    ASSERT_TRUE(r);
    EXPECT_EQ(pixelAt(*r, 0, 0, 0.5), 0); // the hole in the floor
    EXPECT_EQ(r->trapped.size(), 1u);
    // Channel: end on the +X wall at z = 1 mm, from the hole's mouth.
    st.holes[0].channels.push_back({{10, 0, 1}, {1, 0, 0}});
    r = run(st);
    ASSERT_TRUE(r);
    EXPECT_EQ(pixelAt(*r, 9.0, 0, 1.0), 0); // the channel through the wall
    EXPECT_TRUE(r->trapped.empty());
}

TEST(Hollow, SphereOnThePlateBottomHoleAndSideChannel)
{
    // 60 mm sphere on the plate: a bottom hole is closed by the plate, a channel to the side 3 mm up opens
    // it.
    auto sphere = share(test::makeSphere(50000, 30.0f));
    core::HollowState st;
    st.enabled = true;
    st.wall = 2;
    core::DrainHole h;
    h.at = {{0, 0, -30}, {0, 0, -1}};
    h.depth = 3;
    st.holes.push_back(h);
    const core::Vec3d t{0, 0, 30};
    auto run = [&](const core::HollowState& s) {
        SliceInput in = screen();
        in.objects.push_back(object(sphere, t, s.wall, core::holeCylinders(s, Mat3d::identity(), t)));
        return core::slice(in);
    };
    auto r = run(st);
    ASSERT_TRUE(r);
    EXPECT_EQ(r->trapped.size(), 1u);
    const double x = -std::sqrt(30.0 * 30.0 - 27.0 * 27.0);
    st.holes[0].channels.push_back({{x, 0, -27}, core::normalize(core::Vec3d{x, 0, -27})});
    r = run(st);
    ASSERT_TRUE(r);
    EXPECT_EQ(pixelAt(*r, x + 1.0, 0, 3.0), 0);
    EXPECT_EQ(pixelAt(*r, 0, 0, 1.0), 0);
    EXPECT_TRUE(r->trapped.empty());
}

TEST(Hollow, TiltedHoleAxisAndHandle)
{
    core::DrainHole h;
    h.at = {{0, 0, 0}, {0, 0, -1}};
    h.depth = 3;
    // Rotated model (90° about X): the axis turns with it.
    const Mat3d rot{{{{1, 0, 0}, {0, 0, -1}, {0, 1, 0}}}};
    h.axis = core::normalize(core::Vec3d{1, 0, -1});
    core::Vec3d c, n;
    core::holeFrame(h, rot, {5, 0, 0}, c, n);
    EXPECT_NEAR(c.x, 5, 1e-9);
    EXPECT_NEAR(n.x, std::sqrt(0.5), 1e-9);
    EXPECT_NEAR(n.y, std::sqrt(0.5), 1e-9); // (0,0,-1) -> (0,1,0) under the rotation
    const auto cyl = core::holeCylinders(h, rot, {5, 0, 0});
    EXPECT_NEAR(core::length(cyl[0].b - (c - n * 3.0)), 0, 1e-9);
    const core::Vec3d handle = core::holeHandle(h, rot, {5, 0, 0});
    EXPECT_NEAR(core::length(handle - c), 0.5 + core::holeTailLength(h), 1e-9);
    // Tilt limit.
    const core::Vec3d up{0, 0, 1};
    const core::Vec3d flat = core::clampTilt({1, 0, 0}, up, 80);
    EXPECT_NEAR(std::acos(core::dot(flat, up)) * 180 / core::kPiD, 80, 1e-6);
    EXPECT_NEAR(core::clampTilt({0.1, 0, 1}, up, 80).x, core::normalize(core::Vec3d{0.1, 0, 1}).x, 1e-12);
    core::HollowState st;
    st.holes.push_back(h);
    EXPECT_TRUE(st.validate().empty());
    st.holes[0].axis = core::Vec3d{0, 0, 1}; // into the model
    EXPECT_FALSE(st.validate().empty());
}

TEST(Hollow, HoleThroughTheTopLeavesNoEmptyLayers)
{
    // A 2 mm pin whose top 3 mm are inside a wide hole from above: the print ends where the pin does.
    auto pin = share(test::makeBox({-1, -1, 0}, {1, 1, 10}));
    core::HollowState st;
    st.enabled = true;
    st.wall = 2;
    core::DrainHole h;
    h.at = {{0, 0, 10}, {0, 0, 1}};
    h.diameter = 6;
    h.depth = 3;
    st.holes.push_back(h);
    SliceInput in = screen();
    in.objects.push_back(object(pin, {}, st.wall, core::holeCylinders(st, Mat3d::identity(), {})));
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    EXPECT_GT(r->layers.back().litPixels(), 0.0);
    EXPECT_NEAR(double(r->layers.size()) * r->layerHeightMm, 7.0, r->layerHeightMm * 1.5);
}

TEST(Hollow, SupportPatchInsideHoles)
{
    core::DrainHole h;
    h.at = {{0, 0, 0}, {0, 0, -1}};
    h.diameter = 3;
    const auto holes = core::holeCylinders(h, Mat3d::identity(), {});
    const core::Vec3d down{0, 0, -1};
    EXPECT_TRUE(core::patchInsideHoles(holes, {0, 0, 0}, down, 0.2));    // whole patch in the hole
    EXPECT_TRUE(core::patchInsideHoles(holes, {1.2, 0, 0}, down, 0.2));  // still inside (r 1.5)
    EXPECT_FALSE(core::patchInsideHoles(holes, {1.4, 0, 0}, down, 0.2)); // touches the rim: needed
    EXPECT_FALSE(core::patchInsideHoles(holes, {5, 0, 0}, down, 0.2));
    EXPECT_FALSE(core::patchInsideHoles({}, {0, 0, 0}, down, 0.2));
}

TEST(Hollow, CancelStops)
{
    SliceInput in = screen();
    in.objects.push_back(object(share(test::makeSphere(20000, 20.0f)), {0, 0, 25}, 2.0));
    std::stop_source stop;
    stop.request_stop();
    EXPECT_FALSE(core::slice(in, nullptr, stop.get_token()));
}

TEST(Infill, SettingsAndFillShare)
{
    core::InfillSettings f;
    EXPECT_FALSE(f.enabled);
    EXPECT_TRUE(f.validate().empty());
    EXPECT_NEAR(core::infillFillShare(f), 0.118, 0.003);
    f.braces = false;
    EXPECT_NEAR(core::infillFillShare(f), 0.0177, 0.001);
    f.cellMm = 2.0;
    EXPECT_FALSE(f.validate().empty());
    f.cellMm = 8.0;
    f.strutMm = 6.0;
    EXPECT_FALSE(f.validate().empty());
    f.cellMm = 4.0;
    f.strutMm = 2.0; // not thinner than half the cell
    EXPECT_FALSE(f.validate().empty());
    core::HollowState s;
    s.infill = f;
    EXPECT_FALSE(s.validate().empty());
    s.infill = {};
    EXPECT_TRUE(s.validate().empty());
}

TEST(Infill, LatticeGeometry)
{
    core::InfillLattice L{{10, 20, 5}, 8.0, 0.6, true};
    EXPECT_TRUE(core::insideLattice(L, {10, 20, 7}));      // pillar at the anchor
    EXPECT_TRUE(core::insideLattice(L, {18.5, 20, 33}));   // next pillar, inside the radius
    EXPECT_FALSE(core::insideLattice(L, {18.7, 20, 33}));  // just outside it (and off the braces)
    EXPECT_FALSE(core::insideLattice(L, {14, 24, 9}));     // middle of a cell
    EXPECT_TRUE(core::insideLattice(L, {12, 20, 7}));      // brace in the plane y = 20 (u = w = 2)
    EXPECT_TRUE(core::insideLattice(L, {10, 22, 3}));      // brace in the plane x = 10 (v = 2, w = -2)
    EXPECT_FALSE(core::insideLattice(L, {12, 20, 9}));     // u = 2, w = 4: between the braces
    EXPECT_TRUE(core::insideLattice(L, {12, 20, 9}, 1.0)); // ... unless the radius is enlarged
    L.braces = false;
    EXPECT_FALSE(core::insideLattice(L, {12, 20, 7}));
}

TEST(Infill, LatticeInACubeLayer)
{
    // Lifted 40 mm cube (z 5..45), wall 2 mm, default infill: anchor (0, 0, 5). At z = 23 (w = 18 ≡ s/4)
    // pillars and brace sections do not touch, so the lit cavity area matches the lattice area on the pixel
    // grid.
    core::InfillSettings f;
    f.enabled = true;
    SliceInput in = screen();
    in.objects.push_back(
        object(share(test::makeBox({-20, -20, 0}, {20, 20, 40})), {0, 0, 5}, 2.0, {}, true, f));
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    EXPECT_EQ(pixelAt(*r, 0, 0, 23), 255); // pillar at the anchor
    EXPECT_EQ(pixelAt(*r, 8, -8, 23), 255);
    EXPECT_EQ(pixelAt(*r, 4, 4, 23), 0); // middle of a cell
    const core::InfillLattice L{{0, 0, 5}, 8.0, 0.6, true};
    const int layer = int(23 / r->layerHeightMm);
    const double z = (layer + 0.5) * r->layerHeightMm;
    int lit = 0, expected = 0;
    for (int py = 0; py < 1000; ++py) {
        const double y = (py + 0.5) * r->pixelDepthMm - 50.0;
        for (int px = 0; px < 1000; ++px) {
            const double x = (px + 0.5) * r->pixelWidthMm - 50.0;
            if (std::abs(x) > 17.0 || std::abs(y) > 17.0) {
                continue;
            }
            lit += r->layers[std::size_t(layer)].pixel(px, py) != 0 ? 1 : 0;
            expected += core::insideLattice(L, {x, y, z}) ? 1 : 0;
        }
    }
    ASSERT_GT(expected, 1000);
    EXPECT_NEAR(double(lit), double(expected), expected * 0.03);
    // Analytic: in |x|, |y| ≤ 17 there are 25 pillar circles and, in each of the 10 brace planes, sections at
    // u ≡ ±2 (mod 8): 8 ellipses of π·r·r√2 per plane.
    const double analytic = core::kPiD * 0.36 * (25.0 + 80.0 * std::sqrt(2.0));
    EXPECT_NEAR(lit * 0.01, analytic, analytic * 0.03);
    // The lattice does not split the cavity: still one closed cavity, and the lattice adds no islands.
    EXPECT_EQ(r->trapped.size(), 1u);
    SliceInput plain = in;
    plain.objects = {object(share(test::makeBox({-20, -20, 0}, {20, 20, 40})), {0, 0, 5}, 2.0)};
    const auto rp = core::slice(plain);
    ASSERT_TRUE(rp);
    EXPECT_EQ(core::findIslands(*r).size(), core::findIslands(*rp).size());
}

TEST(Infill, NothingHangsAboveABottomHole)
{
    // Lifted sphere with a bottom hole right under the anchor pillar: the pillar above the hole is dropped,
    // no lattice island remains, and the hole keeps the cavity open.
    core::InfillSettings f;
    f.enabled = true;
    auto sphere = share(test::makeSphere(40000, 20.0f));
    const Vec3d t{0, 0, 25};
    core::HoleCylinder hole{{0, 0, 4.5}, {0, 0, 10}, 1.5}; // 5 mm wall + cavity bottom at z = 7
    SliceInput in = screen();
    in.objects.push_back(object(sphere, t, 2.0, {hole}, true, f));
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    EXPECT_TRUE(r->trapped.empty());
    EXPECT_EQ(pixelAt(*r, 0, 0, 8), 0);    // inside the hole
    EXPECT_EQ(pixelAt(*r, 0, 0, 11), 0);   // the pillar above the hole is not printed in the air
    EXPECT_EQ(pixelAt(*r, 8, 0, 20), 255); // a pillar elsewhere is
    SliceInput plain = screen();
    plain.objects.push_back(object(sphere, t, 2.0, {hole}));
    const auto rp = core::slice(plain);
    ASSERT_TRUE(rp);
    EXPECT_LE(core::findIslands(*r).size(), core::findIslands(*rp).size());
}

TEST(LayerImage, MaxOfIsTheUnion)
{
    core::LayerImage a(4, 2), b(4, 2);
    const std::uint8_t ra[] = {0, 255, 0, 0}, rb[] = {0, 100, 200, 0};
    a.appendRow(ra);
    a.appendDarkRows(1);
    b.appendDarkRows(1);
    b.appendRow(rb);
    const auto m = core::LayerImage::maxOf(a, b);
    EXPECT_EQ(m.pixel(1, 0), 255);
    EXPECT_EQ(m.pixel(1, 1), 100);
    EXPECT_EQ(m.pixel(2, 1), 200);
    EXPECT_EQ(m.pixel(0, 0), 0);
    EXPECT_NEAR(m.litPixels(), (255 + 100 + 200) / 255.0, 1e-9);
    EXPECT_EQ(m.minX(), 1);
    EXPECT_EQ(m.maxX(), 2);
    EXPECT_EQ(m.minY(), 0);
    EXPECT_EQ(m.maxY(), 1);
}

// Budget (reference machine): the 1 M triangle, 50 mm benchmark model hollowed (2 mm wall, 4 holes) slices in
// at most twice the solid time with at most 150 MB of extra buffers; the coarse check (0.1 mm) within 1.5 s.
TEST(HollowPerf, BenchmarkModel)
{
    auto mesh = share(test::makeSphere(1000000, 25.0f));
    SliceInput solid = SliceInput::forPrinter(core::photonMono4K(), 0.05, 4);
    solid.objects.push_back(object(mesh, {0, 0, 25}, 0, {}, false));
    const auto rs = core::slice(solid);
    ASSERT_TRUE(rs);
    std::vector<core::HoleCylinder> holes;
    for (int k = 0; k < 4; ++k) {
        const double a = k * core::kPiD / 2;
        const Vec3d n{std::cos(a), std::sin(a), 0};
        holes.push_back({n * 25.5 + Vec3d{0, 0, 25}, n * 21.0 + Vec3d{0, 0, 25}, 1.5});
    }
    SliceInput hollow = solid;
    hollow.objects = {object(mesh, {0, 0, 25}, 2.0, holes)};
    const auto rh = core::slice(hollow);
    ASSERT_TRUE(rh);
    EXPECT_TRUE(rh->trapped.empty());
    // Coarse check: 0.1 mm pixels and layers, no anti-aliasing.
    SliceInput coarse;
    coarse.resolutionX = int(std::lround(solid.screenWidthMm / 0.1));
    coarse.resolutionY = int(std::lround(solid.screenDepthMm / 0.1));
    coarse.screenWidthMm = solid.screenWidthMm;
    coarse.screenDepthMm = solid.screenDepthMm;
    coarse.layerHeightMm = 0.1;
    coarse.objects = {object(mesh, {0, 0, 25}, 2.0)};
    const auto rc = core::slice(coarse);
    ASSERT_TRUE(rc);
    EXPECT_EQ(rc->trapped.size(), 1u);
    std::printf(
        "[ perf ] hollow: solid %.2f s, hollowed %.2f s (hollow part %.2f s), buffers %.1f MB; coarse "
        "check %.2f s, %u threads\n",
        rs->seconds, rh->seconds, rh->hollowSeconds, double(rh->hollowBufferBytes) / 1e6, rc->seconds,
        std::thread::hardware_concurrency());
    EXPECT_LE(rh->hollowBufferBytes, std::size_t(150) << 20);

    // Default infill: at most 25 % over the hollowed slice (checked locally in release builds, not on CI).
    core::InfillSettings f;
    f.enabled = true;
    SliceInput filled = solid;
    filled.objects = {object(mesh, {0, 0, 25}, 2.0, holes, true, f)};
    const auto rf = core::slice(filled);
    ASSERT_TRUE(rf);
    EXPECT_TRUE(rf->trapped.empty());
    std::printf("[ perf ] infill: hollowed %.2f s, with infill %.2f s (+%.0f %%)\n", rh->seconds, rf->seconds,
                (rf->seconds / rh->seconds - 1.0) * 100.0);
#if defined(NDEBUG) && !defined(__SANITIZE_ADDRESS__)
    if (!onCi()) {
        EXPECT_LE(rf->seconds, rh->seconds * 1.25 + 0.05);
    }
#endif
}

namespace {

// 20 × 20 × 20 mm box (base at z = 0) with a 14 × 14 × 14 mm cavity in its mesh: 3 mm walls.
std::shared_ptr<const core::Mesh> cavityBox()
{
    return share(test::merge(test::makeBox({-10, -10, 0}, {10, 10, 20}),
                             test::makeBox({-7, -7, 3}, {7, 7, 17}, true)));
}

core::DrainHole throughHole(Vec3d point, Vec3d normal, double offset = 0)
{
    core::DrainHole h;
    h.id = 1;
    h.at = {point, normal};
    h.diameter = 3.0;
    h.depth = 5.0;
    h.through = true;
    h.offset = offset;
    return h;
}

} // namespace

TEST(PierceHoles, ValidationOfTheOffset)
{
    core::HollowState s;
    s.holes.push_back(throughHole({10, 0, 10}, {1, 0, 0}, 10.0));
    EXPECT_EQ(s.validate(), "");
    s.holes[0].offset = -10.5;
    EXPECT_NE(s.validate(), "");
}

TEST(PierceHoles, ThroughReachesAnStlCavity)
{
    const core::Bvh bvh(cavityBox());
    const Mat3d I = Mat3d::identity();
    auto d = core::resolveHoleDepth(throughHole({10, 0, 10}, {1, 0, 0}), bvh, I, std::nullopt);
    EXPECT_TRUE(d.found);
    EXPECT_NEAR(d.depth, 3.0, 0.01);
    EXPECT_NEAR(core::resolveHoleDepth(throughHole({10, 0, 10}, {1, 0, 0}, 1.0), bvh, I, {}).depth, 4.0, 0.01);
    EXPECT_NEAR(core::resolveHoleDepth(throughHole({10, 0, 10}, {1, 0, 0}, -1.0), bvh, I, {}).depth, 2.0, 0.01);
    // Scaled ×2: the wall is 6 mm.
    const Mat3d S = Mat3d::uniform(2.0);
    EXPECT_NEAR(core::resolveHoleDepth(throughHole({10, 0, 10}, {1, 0, 0}), bvh, S, {}).depth, 6.0, 0.01);
}

TEST(PierceHoles, TiltedHoleTouchesWithItsEdge)
{
    const core::Bvh bvh(cavityBox());
    auto h = throughHole({10, 0, 10}, {1, 0, 0});
    const double a = 30.0 * std::numbers::pi / 180.0;
    h.axis = Vec3d{std::cos(a), 0, std::sin(a)};
    // The lowest-x point of the bottom disc reaches x = 7 first: (3 - r sin 30°) / cos 30°.
    const double expected = (3.0 - 1.5 * std::sin(a)) / std::cos(a);
    EXPECT_NEAR(core::resolveHoleDepth(h, bvh, Mat3d::identity(), {}).depth, expected, 0.01);
}

TEST(PierceHoles, ThroughReachesTheHollowCavity)
{
    const core::Bvh bvh(share(test::makeSphere(40000, 20.0f)));
    const Mat3d I = Mat3d::identity();
    auto d = core::resolveHoleDepth(throughHole({20, 0, 0}, {1, 0, 0}), bvh, I, 2.0);
    EXPECT_TRUE(d.found);
    EXPECT_NEAR(d.depth, 2.0, 0.1);
    EXPECT_NEAR(core::resolveHoleDepth(throughHole({20, 0, 0}, {1, 0, 0}, 1.0), bvh, I, 2.0).depth, 3.0, 0.1);
    // Without Hollow the solid sphere is 40 mm across: nothing within 30 mm.
    auto none = core::resolveHoleDepth(throughHole({20, 0, 0}, {1, 0, 0}), bvh, I, std::nullopt);
    EXPECT_FALSE(none.found);
    EXPECT_DOUBLE_EQ(none.depth, core::HollowState::kMaxDepth);
}

TEST(PierceHoles, ResolveHolesKeepsManualHoles)
{
    const core::Bvh bvh(cavityBox());
    core::HollowState s;
    s.holes.push_back(throughHole({10, 0, 10}, {1, 0, 0}));
    auto manual = throughHole({-10, 0, 10}, {-1, 0, 0});
    manual.id = 2;
    manual.through = false;
    s.holes.push_back(manual);
    std::vector<core::HoleId> notFound;
    const auto r = core::resolveHoles(s, bvh, Mat3d::identity(), &notFound);
    EXPECT_NEAR(r.holes[0].depth, 3.0, 0.01);
    EXPECT_DOUBLE_EQ(r.holes[1].depth, 5.0);
    EXPECT_TRUE(notFound.empty());
}

TEST(PierceHoles, HoleOnAModelWithoutHollowIsCut)
{
    // Solid box, a 3 mm Manual hole 5 mm deep on its +X side.
    core::HollowState state;
    auto h = throughHole({10, 0, 10}, {1, 0, 0});
    h.through = false;
    state.holes.push_back(h);
    SliceInput in = screen();
    core::SliceObject o;
    o.mesh = share(test::makeBox({-10, -10, 0}, {10, 10, 20}));
    o.hollow = core::makeSliceHollow(&state, Mat3d::identity(), {});
    ASSERT_TRUE(o.hollow);
    EXPECT_FALSE(o.hollow->cavity);
    in.objects.push_back(o);
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    EXPECT_EQ(pixelAt(*r, 8.0, 0, 10.0), 0);   // inside the hole
    EXPECT_EQ(pixelAt(*r, 3.0, 0, 10.0), 255); // beyond its depth
    EXPECT_EQ(pixelAt(*r, 8.0, 0, 15.0), 255); // above it
    EXPECT_EQ(pixelAt(*r, 0.0, 0, 10.0), 255); // no cavity without Hollow
}

TEST(PierceHoles, ThroughHoleOpensAnStlCavityInTheLayers)
{
    core::HollowState state;
    state.holes.push_back(throughHole({10, 0, 10}, {1, 0, 0}));
    SliceInput in = screen();
    core::SliceObject o;
    o.mesh = cavityBox();
    o.hollow = core::makeSliceHollow(&state, Mat3d::identity(), {});
    in.objects.push_back(o);
    const auto r = core::slice(in);
    ASSERT_TRUE(r);
    EXPECT_EQ(pixelAt(*r, 8.5, 0, 10.0), 0);   // the hole through the 3 mm wall
    EXPECT_EQ(pixelAt(*r, 8.5, 0, 14.0), 255); // wall above the hole
    EXPECT_EQ(pixelAt(*r, 8.5, 0, 6.0), 255);  // wall below the hole
}
