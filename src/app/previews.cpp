#include "previews.h"

#include "resinforge/core/thumbnail.hpp"

#include <QBuffer>

#include <cstring>

namespace Previews {
namespace {

QImage toImage(const resinforge::core::RgbaImage& img)
{
    QImage out(img.width, img.height, QImage::Format_RGBA8888);
    for (int y = 0; y < img.height; ++y) {
        std::memcpy(out.scanLine(y), img.pixels.data() + std::size_t(y) * std::size_t(img.width) * 4,
                    std::size_t(img.width) * 4);
    }
    return out;
}

resinforge::core::ThumbnailOptions options()
{
    resinforge::core::ThumbnailOptions o;
    o.width = kWidth;
    o.height = kHeight;
    return o;
}

} // namespace

QImage render(std::span<const PlacedMesh> meshes)
{
    std::vector<resinforge::core::ThumbnailPart> parts;
    for (const PlacedMesh& m : meshes) {
        if (!m.mesh || m.mesh->empty()) {
            continue;
        }
        const auto world = resinforge::core::solvePlacement(m.placement, m.mesh->positions());
        resinforge::core::ThumbnailPart part{m.mesh->positions()};
        for (int r = 0; r < 3; ++r) {
            for (int c = 0; c < 3; ++c) {
                part.transform[std::size_t(r * 4 + c)] = float(world.linear.m[std::size_t(r)][std::size_t(c)]);
            }
        }
        part.transform[3] = float(world.translation.x);
        part.transform[7] = float(world.translation.y);
        part.transform[11] = float(world.translation.z);
        parts.push_back(part);
    }
    if (parts.empty()) {
        return {};
    }
    return toImage(resinforge::core::renderThumbnail(parts, options()));
}

QImage render(const resinforge::core::Mesh& mesh)
{
    if (mesh.empty()) {
        return {};
    }
    const resinforge::core::ThumbnailPart part{mesh.positions()};
    return toImage(resinforge::core::renderThumbnail({&part, 1}, options()));
}

QByteArray toPng(const QImage& image)
{
    QByteArray bytes;
    QBuffer buf(&bytes);
    buf.open(QIODevice::WriteOnly);
    image.save(&buf, "PNG");
    return bytes;
}

} // namespace Previews
