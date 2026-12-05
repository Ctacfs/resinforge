#include "mesh_generators.hpp"

#include "resinforge/core/stl.hpp"

#include <gtest/gtest.h>

#include <string>

using namespace resinforge::core;

namespace {
Result<Mesh> parseText(const std::string& s)
{
    return parseStl(std::span<const char>(s.data(), s.size()));
}
} // namespace

TEST(AsciiStl, MatchesBinaryGeometry)
{
    const Mesh src = resinforge::test::makeSphere(500);
    const auto ascii = parseText(resinforge::test::toAsciiStl(src));
    const auto binary = parseStl(writeBinaryStl(src));
    ASSERT_TRUE(ascii.ok()) << ascii.error().message;
    ASSERT_TRUE(binary.ok());
    ASSERT_EQ(ascii.value().triangleCount(), binary.value().triangleCount());
    const auto& a = ascii.value().positions();
    const auto& b = binary.value().positions();
    for (std::size_t i = 0; i < a.size(); ++i) {
        ASSERT_NEAR(a[i], b[i], 1e-5f) << "at " << i;
    }
}

TEST(AsciiStl, WindowsLineEndings)
{
    const auto r = parseText(resinforge::test::toAsciiStl(resinforge::test::makeTetrahedron(), "\r\n"));
    ASSERT_TRUE(r.ok()) << r.error().message;
    EXPECT_EQ(r.value().triangleCount(), 4u);
}

TEST(AsciiStl, ScientificNotationAndPlusSign)
{
    const std::string s = "solid x\nfacet normal 0 0 1\nouter loop\n"
                          "vertex 1e1 +2.5 -3E-1\nvertex 0 0 0\nvertex 1 0 0\n"
                          "endloop\nendfacet\nendsolid x\n";
    const auto r = parseText(s);
    ASSERT_TRUE(r.ok()) << r.error().message;
    EXPECT_FLOAT_EQ(r.value().positions()[0], 10.0f);
    EXPECT_FLOAT_EQ(r.value().positions()[1], 2.5f);
    EXPECT_FLOAT_EQ(r.value().positions()[2], -0.3f);
}

TEST(AsciiStl, InvalidNumberReportsLine)
{
    const std::string s = "solid x\nfacet normal 0 0 1\nouter loop\n"
                          "vertex 1 2 abc\nvertex 0 0 0\nvertex 1 0 0\nendloop\nendfacet\nendsolid x\n";
    const auto r = parseText(s);
    ASSERT_FALSE(r.ok());
    EXPECT_NE(r.error().message.find("line 4"), std::string::npos) << r.error().message;
}

TEST(AsciiStl, MissingEndsolidIsRejected)
{
    std::string s = resinforge::test::toAsciiStl(resinforge::test::makeTetrahedron());
    s.resize(s.find("endsolid"));
    EXPECT_FALSE(parseText(s).ok());
}

TEST(AsciiStl, IncompleteTriangleIsRejected)
{
    const std::string s = "solid x\nfacet normal 0 0 1\nouter loop\nvertex 0 0 0\nvertex 1 0 0\n"
                          "endloop\nendfacet\nendsolid x\n";
    EXPECT_FALSE(parseText(s).ok());
}

TEST(AsciiStl, EmptySolidIsRejected)
{
    EXPECT_FALSE(parseText("solid empty\nendsolid empty\n").ok());
}
