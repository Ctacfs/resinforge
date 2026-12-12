#pragma once

// Previews for the Home screen: the core CPU renderer (resintinker/core/thumbnail.hpp) to a QImage / PNG.

#include "resintinker/core/mesh.hpp"
#include "resintinker/core/placement.hpp"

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
    const resintinker::core::Mesh* mesh = nullptr;
    resintinker::core::Placement placement;
};

// Renders the meshes as placed; a null image for an empty input. Call from a worker thread.
QImage render(std::span<const PlacedMesh> meshes);
// Renders one mesh as it is in its file.
QImage render(const resintinker::core::Mesh& mesh);
QByteArray toPng(const QImage& image);

} // namespace Previews
