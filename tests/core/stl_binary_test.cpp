#include "mesh_generators.hpp"

#include "resintinker/core/stl.hpp"

#include <gtest/gtest.h>

#include <cstring>
#include <limits>
#include <filesystem>
#include <fstream>

using namespace resintinker::core;

namespace {
std::vector<char> binaryTetra()
{
    return writeBinaryStl(resintinker::test::makeTetrahedron());
}
} // namespace

TEST(BinaryStl, RoundTrip)
{
    const Mesh src = resintinker::test::makeTetrahedron();
    const auto r = parseStl(writeBinaryStl(src));
    ASSERT_TRUE(r.ok()) << r.error().message;
    EXPECT_EQ(r.value().triangleCount(), 4u);
    EXPECT_EQ(r.value().positions(), src.positions());
}

TEST(BinaryStl, HeaderStartingWithSolidIsStillBinary)
{
    auto data = binaryTetra();
    const char header[] = "solid exported-by-some-cad";
    std::memcpy(data.data(), header, sizeof(header) - 1);
    const auto r = parseStl(data);
    ASSERT_TRUE(r.ok()) << r.error().message;
    EXPECT_EQ(r.value().triangleCount(), 4u);
}

TEST(BinaryStl, TruncatedFileIsRejected)
{
    auto data = binaryTetra();
    data.resize(data.size() - 10);
    const auto r = parseStl(data);
    ASSERT_FALSE(r.ok());
    EXPECT_NE(r.error().message.find("size mismatch"), std::string::npos) << r.error().message;
}

TEST(BinaryStl, ExtraTrailingBytesAreRejected)
{
    auto data = binaryTetra();
    data.push_back('x');
    EXPECT_FALSE(parseStl(data).ok());
}

TEST(BinaryStl, ZeroTrianglesIsAnError)
{
    std::vector<char> data(84, 0);
    const auto r = parseStl(data);
    ASSERT_FALSE(r.ok());
    EXPECT_NE(r.error().message.find("no triangles"), std::string::npos);
}

TEST(BinaryStl, NaNCoordinatesAreRejected)
{
    auto data = binaryTetra();
    const float nan = std::numeric_limits<float>::quiet_NaN();
    std::memcpy(data.data() + 84 + 12, &nan, sizeof(nan));
    EXPECT_FALSE(parseStl(data).ok());
}

TEST(Stl, TooSmallOrGarbageIsRejected)
{
    EXPECT_FALSE(parseStl(std::vector<char>{}).ok());
    const std::string garbage(1000, '\x7f');
    EXPECT_FALSE(parseStl(std::span<const char>(garbage.data(), garbage.size())).ok());
}

TEST(Stl, ReadFromFileAndMissingFile)
{
    const auto path = std::filesystem::temp_directory_path() / "resintinker_test_tetra.stl";
    {
        const auto data = binaryTetra();
        std::ofstream(path, std::ios::binary).write(data.data(), static_cast<std::streamsize>(data.size()));
    }
    const auto r = readStl(path);
    std::filesystem::remove(path);
    ASSERT_TRUE(r.ok()) << r.error().message;
    EXPECT_EQ(r.value().triangleCount(), 4u);

    EXPECT_FALSE(readStl(path).ok());
}
