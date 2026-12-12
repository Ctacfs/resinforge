// Generates synthetic binary STL files for manual and performance testing.
// Usage: resintinker_genmesh [--handle] <min-triangles> <output.stl>
//   --handle: add a box sticking out along +X (asymmetric model, e.g. for rotation tests)

#include "mesh_generators.hpp"
#include "resintinker/core/stl.hpp"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

int main(int argc, char** argv)
{
    const bool handle = argc == 4 && std::string(argv[1]) == "--handle";
    if (argc != 3 && !handle) {
        std::fprintf(stderr, "usage: %s [--handle] <min-triangles> <output.stl>\n", argv[0]);
        return 2;
    }
    if (handle) {
        ++argv;
    }
    const auto count = std::strtoull(argv[1], nullptr, 10);
    const auto mesh = handle ? resintinker::test::makeSphereWithHandle(count, 30.0f)
                             : resintinker::test::makeSphere(count, 30.0f);
    const auto data = resintinker::core::writeBinaryStl(mesh);
    std::ofstream out(argv[2], std::ios::binary);
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    if (!out) {
        std::fprintf(stderr, "cannot write %s\n", argv[2]);
        return 1;
    }
    std::printf("wrote %zu triangles to %s\n", mesh.triangleCount(), argv[2]);
    return 0;
}
