#pragma once

#include <QImage>
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

// 2D view of one sliced layer (from the `Slicing` singleton's result): fitted into the item, plate seen from
// above (+Y up), wheel zoom towards the cursor, drag to pan, double-click to fit, nearest filtering when
// zoomed in. `imageRect` is the drawn image rectangle (for the outline drawn in QML).
class LayerPreviewItem : public QQuickItem
{
    Q_OBJECT
    QML_NAMED_ELEMENT(LayerPreview)
    Q_PROPERTY(int layerIndex READ layerIndex WRITE setLayerIndex NOTIFY layerIndexChanged)
    Q_PROPERTY(QRectF imageRect READ imageRect NOTIFY viewChanged)
    Q_PROPERTY(double zoom READ zoom NOTIFY viewChanged)
    // Plate size in mm of the shown result (the printer the layers were sliced for), for the rulers.
    Q_PROPERTY(double plateWidthMm READ plateWidthMm NOTIFY viewChanged)
    Q_PROPERTY(double plateDepthMm READ plateDepthMm NOTIFY viewChanged)

public:
    explicit LayerPreviewItem(QQuickItem* parent = nullptr);

    int layerIndex() const { return m_layer; }
    void setLayerIndex(int layer);
    QRectF imageRect() const;
    double zoom() const { return m_zoom; }
    double plateWidthMm() const { return m_plateWidthMm; }
    double plateDepthMm() const { return m_plateDepthMm; }
    Q_INVOKABLE void fit();
    // Last decode + upload preparation time in ms (for tests).
    Q_INVOKABLE double lastDecodeMs() const { return m_decodeMs; }
    Q_INVOKABLE int pixelAt(int x, int y) const; // decoded value, -1 outside

signals:
    void layerIndexChanged();
    void viewChanged();

protected:
    QSGNode* updatePaintNode(QSGNode* old, UpdatePaintNodeData*) override;
    void wheelEvent(QWheelEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;
    void geometryChange(const QRectF& n, const QRectF& o) override;

private:
    void reload();
    QRectF baseRect() const; // fitted rect at zoom 1

    int m_layer = 0;
    QImage m_image;
    bool m_imageDirty = false;
    const void* m_resultId = nullptr;
    double m_zoom = 1.0;
    QPointF m_pan; // offset in item pixels
    QPointF m_dragLast;
    bool m_dragging = false;
    double m_decodeMs = 0;
    double m_plateWidthMm = 0;
    double m_plateDepthMm = 0;
};
