// Timing check for STL loading. Reports the time; correctness is asserted, timing is informational
// (performance budgets are verified on the reference machine, not enforced on arbitrary CI runners).

#include "mesh_generators.hpp"

#include "resintinker/core/stl.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>

using namespace resintinker::core;

TEST(StlPerf, ReadOneMillionTriangleBinary)
{
    const Mesh src = resintinker::test::makeSphere(1'000'000);
    ASSERT_GE(src.triangleCount(), 1'000'000u);
    const auto path = std::filesystem::temp_directory_path() / "resintinker_perf_1m.stl";
    {
        const auto data = writeBinaryStl(src);
        std::ofstream(path, std::ios::binary).write(data.data(), static_cast<std::streamsize>(data.size()));
    }
    // Warm the page cache so we measure parsing, not the disk.
    (void)readStl(path);

    const auto t0 = std::chrono::steady_clock::now();
    const auto r = readStl(path);
    const auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::filesystem::remove(path);

    ASSERT_TRUE(r.ok()) << r.error().message;
    EXPECT_EQ(r.value().triangleCount(), src.triangleCount());
    RecordProperty("read_ms", std::to_string(ms));
    std::printf("[ perf ] readStl: %zu triangles in %.1f ms\n", src.triangleCount(), ms);
}
