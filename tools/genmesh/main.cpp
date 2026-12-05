// Generates synthetic binary STL files for manual and performance testing.
// Usage: resinforge_genmesh <min-triangles> <output.stl>

#include "mesh_generators.hpp"

#include "resinforge/core/stl.hpp"

#include <cstdio>
#include <cstdlib>
#include <fstream>

int main(int argc, char** argv)
{
    if (argc != 3) {
        std::fprintf(stderr, "usage: %s <min-triangles> <output.stl>\n", argv[0]);
        return 2;
    }
    const auto count = std::strtoull(argv[1], nullptr, 10);
    const auto mesh = resinforge::test::makeSphere(count, 30.0f);
    const auto data = resinforge::core::writeBinaryStl(mesh);
    std::ofstream out(argv[2], std::ios::binary);
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    if (!out) {
        std::fprintf(stderr, "cannot write %s\n", argv[2]);
        return 1;
    }
    std::printf("wrote %zu triangles to %s\n", mesh.triangleCount(), argv[2]);
    return 0;
}
