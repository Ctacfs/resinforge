#include "layerpreviewitem.h"

#include "slicecontroller.h"

#include <QElapsedTimer>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGTexture>
#include <algorithm>
#include <cmath>
#include <span>

LayerPreviewItem::LayerPreviewItem(QQuickItem* parent) : QQuickItem(parent)
{
    setFlag(ItemHasContents);
    setAcceptedMouseButtons(Qt::LeftButton | Qt::MiddleButton | Qt::RightButton);
    if (auto* s = SliceController::instance()) {
        connect(s, &SliceController::resultChanged, this, &LayerPreviewItem::reload);
    }
}

void LayerPreviewItem::setLayerIndex(int layer)
{
    if (layer != m_layer) {
        m_layer = layer;
        emit layerIndexChanged();
        reload();
    }
}

void LayerPreviewItem::reload()
{
    auto* s = SliceController::instance();
    const auto result = s ? s->result() : nullptr;
    if (!result || result->layers.empty()) {
        m_image = {};
        m_imageDirty = true;
        update();
        return;
    }
    if (result.get() != m_resultId) {
        m_resultId = result.get();
        m_plateWidthMm = result->width * result->pixelWidthMm;
        m_plateDepthMm = result->height * result->pixelDepthMm;
        emit viewChanged(); // aspect may differ
    }
    QElapsedTimer t;
    t.start();
    const int layer = std::clamp(m_layer, 0, int(result->layers.size()) - 1);
    if (m_image.width() != result->width || m_image.height() != result->height) {
        m_image = QImage(result->width, result->height, QImage::Format_Grayscale8);
    }
    const auto& img = result->layers[std::size_t(layer)];
    if (m_image.bytesPerLine() == result->width) {
        img.decode(std::span<std::uint8_t>(m_image.bits(), std::size_t(m_image.sizeInBytes())));
    } else {
        std::vector<std::uint8_t> buf(std::size_t(result->width) * std::size_t(result->height));
        img.decode(buf);
        for (int y = 0; y < result->height; ++y) {
            std::copy_n(buf.data() + std::size_t(y) * std::size_t(result->width), result->width,
                        m_image.scanLine(y));
        }
    }
    m_decodeMs = double(t.nsecsElapsed()) / 1e6;
    m_imageDirty = true;
    update();
}

int LayerPreviewItem::pixelAt(int x, int y) const
{
    if (m_image.isNull() || x < 0 || y < 0 || x >= m_image.width() || y >= m_image.height()) {
        return -1;
    }
    return m_image.constScanLine(y)[x];
}

QRectF LayerPreviewItem::baseRect() const
{
    auto* s = SliceController::instance();
    const auto result = s ? s->result() : nullptr;
    double aspect = 1.6;
    if (result && result->height > 0) {
        aspect = (result->width * result->pixelWidthMm) / (result->height * result->pixelDepthMm);
    }
    const double margin = 16;
    const double w = std::max(1.0, width() - 2 * margin), h = std::max(1.0, height() - 2 * margin);
    double rw = w, rh = w / aspect;
    if (rh > h) {
        rh = h;
        rw = h * aspect;
    }
    return {(width() - rw) / 2, (height() - rh) / 2, rw, rh};
}

QRectF LayerPreviewItem::imageRect() const
{
    const QRectF b = baseRect();
    const QPointF c(width() / 2, height() / 2);
    const QPointF tl = c + (b.topLeft() - c) * m_zoom + m_pan;
    return {tl, b.size() * m_zoom};
}

void LayerPreviewItem::fit()
{
    m_zoom = 1.0;
    m_pan = {};
    emit viewChanged();
    update();
}

QSGNode* LayerPreviewItem::updatePaintNode(QSGNode* old, UpdatePaintNodeData*)
{
    auto* node = static_cast<QSGImageNode*>(old);
    if (m_image.isNull()) {
        delete node;
        return nullptr;
    }
    if (!node) {
        node = window()->createImageNode();
        node->setOwnsTexture(true);
        // Image row 0 is the plate's minimum Y: show +Y up.
        node->setTextureCoordinatesTransform(QSGImageNode::MirrorVertically);
        m_imageDirty = true;
    }
    if (m_imageDirty) {
        node->setTexture(window()->createTextureFromImage(m_image));
        m_imageDirty = false;
    }
    const QRectF r = imageRect();
    node->setRect(r);
    const bool zoomedIn = r.width() > m_image.width();
    node->setFiltering(zoomedIn ? QSGTexture::Nearest : QSGTexture::Linear);
    node->setMipmapFiltering(QSGTexture::None);
    return node;
}

void LayerPreviewItem::wheelEvent(QWheelEvent* e)
{
    const int delta = e->angleDelta().y();
    if (delta == 0) {
        e->ignore();
        return;
    }
    const double factor = std::pow(1.0015, delta);
    const double next = std::clamp(m_zoom * factor, 0.5, 400.0);
    const double f = next / m_zoom;
    // Keep the point under the cursor fixed: p' = c + (p - c) * f with c = cursor.
    const QPointF center(width() / 2, height() / 2);
    const QPointF cursor = e->position();
    // imageRect topLeft = center + (b - center) * zoom + pan; scale around cursor.
    m_pan = (center + m_pan - cursor) * f + cursor - center;
    m_zoom = next;
    emit viewChanged();
    update();
    e->accept();
}

void LayerPreviewItem::mousePressEvent(QMouseEvent* e)
{
    m_dragging = true;
    m_dragLast = e->position();
    forceActiveFocus();
    e->accept();
}

void LayerPreviewItem::mouseMoveEvent(QMouseEvent* e)
{
    if (!m_dragging) {
        return;
    }
    m_pan += e->position() - m_dragLast;
    m_dragLast = e->position();
    emit viewChanged();
    update();
}

void LayerPreviewItem::mouseReleaseEvent(QMouseEvent*)
{
    m_dragging = false;
}

void LayerPreviewItem::mouseDoubleClickEvent(QMouseEvent*)
{
    fit();
}

void LayerPreviewItem::geometryChange(const QRectF& n, const QRectF& o)
{
    QQuickItem::geometryChange(n, o);
    emit viewChanged();
    update();
}
