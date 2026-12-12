#pragma once

// Previews for the Home screen: the core CPU renderer (resinforge/core/thumbnail.hpp) to a QImage / PNG.

#include "resinforge/core/mesh.hpp"
#include "resinforge/core/placement.hpp"

#include <QByteArray>
#include <QImage>

#include <span>
#include <vector>

namespace Previews {

// Card preview size in pixels (2× the card's preview area for HiDPI screens).
inline constexpr int kWidth = 524;
inline constexpr int kHeight = 392;

struct PlacedMesh
{
    const resinforge::core::Mesh* mesh = nullptr;
    resinforge::core::Placement placement;
};

// Renders the meshes as placed; a null image for an empty input. Call from a worker thread.
QImage render(std::span<const PlacedMesh> meshes);
// Renders one mesh as it is in its file.
QImage render(const resinforge::core::Mesh& mesh);
QByteArray toPng(const QImage& image);

} // namespace Previews
