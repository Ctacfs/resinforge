#pragma once

#include "resinforge/core/mesh.hpp"
#include "resinforge/core/result.hpp"

#include <filesystem>
#include <span>
#include <vector>

namespace resinforge::core {

// Reads an STL file (binary or ASCII). Errors describe the problem, not the file name.
Result<Mesh> readStl(const std::filesystem::path& path);

// Parses STL data from memory. Binary is detected by `84 + 50 * count == size`,
// so binary files whose header starts with "solid" are handled correctly.
Result<Mesh> parseStl(std::span<const char> data);

// Serializes a mesh as binary STL (normals are computed from the triangle winding).
std::vector<char> writeBinaryStl(const Mesh& mesh);

} // namespace resinforge::core
