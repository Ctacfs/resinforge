#pragma once

#include "resinforge/core/mesh.hpp"

#include <QMatrix4x4>
#include <QQuickRhiItemRenderer>
#include <rhi/qrhi.h>

#include <QPointer>

#include <atomic>
#include <memory>

// Lives on the Qt Quick render thread. Receives scene state from ViewportItem in synchronize()
// and draws the build plate and the model. Also answers depth-pick requests used by
// zoom-to-cursor: the scene is rendered once into a 1x1 float target through a pick matrix
// and the eye-to-surface distance is read back asynchronously.
class ViewportRenderer : public QQuickRhiItemRenderer
{
public:
    ViewportRenderer();
    ~ViewportRenderer() override;

protected:
    void initialize(QRhiCommandBuffer* cb) override;
    void synchronize(QQuickRhiItem* item) override;
    void render(QRhiCommandBuffer* cb) override;

private:
    void createMainPipelines();
    void createPickResources();
    void releaseResources();

    QRhi* m_rhi = nullptr;
    QVector<quint32> m_rpFormat; // serialized render pass format the main pipelines were built for

    // Plate: position + color vertices; triangles first, then lines.
    std::unique_ptr<QRhiBuffer> m_plateVbuf;
    int m_plateFillVertices = 0;
    int m_plateLineVertices = 0;
    bool m_plateUploaded = false;
    std::unique_ptr<QRhiBuffer> m_flatUbuf;
    std::unique_ptr<QRhiShaderResourceBindings> m_flatSrb;
    std::unique_ptr<QRhiGraphicsPipeline> m_fillPipeline;
    std::unique_ptr<QRhiGraphicsPipeline> m_linePipeline;

    // Model.
    std::unique_ptr<QRhiBuffer> m_meshVbuf;
    std::unique_ptr<QRhiBuffer> m_meshUbuf;
    std::unique_ptr<QRhiShaderResourceBindings> m_meshSrb;
    std::unique_ptr<QRhiGraphicsPipeline> m_meshPipeline;
    std::shared_ptr<const resinforge::core::Mesh> m_mesh;
    quint64 m_meshGeneration = 0;
    quint64 m_uploadedGeneration = 0;
    quint32 m_meshVertexCount = 0;

    // Pick.
    bool m_pickSupported = false;
    std::unique_ptr<QRhiTexture> m_pickTex;
    std::unique_ptr<QRhiRenderBuffer> m_pickDepth;
    std::unique_ptr<QRhiTextureRenderTarget> m_pickRt;
    std::unique_ptr<QRhiRenderPassDescriptor> m_pickRp;
    std::unique_ptr<QRhiBuffer> m_pickUbuf;
    std::unique_ptr<QRhiShaderResourceBindings> m_pickSrb;
    std::unique_ptr<QRhiGraphicsPipeline> m_pickPipeline;
    QRhiReadbackResult m_pickReadback;
    quint64 m_pickRequestedId = 0; // latest id taken from the item
    quint64 m_pickRenderedId = 0;  // id whose pass has been recorded
    std::atomic<quint64> m_pickCompletedId{0};
    float m_pickDistance = -1.0f;
    bool m_pickAwaitingDelivery = false;
    QPointF m_pickNdc;

    // Per-frame state copied from the item.
    QMatrix4x4 m_view;
    QMatrix4x4 m_model;
    bool m_outOfVolume = false;
    quint64 m_vertexUploads = 0;
    QMatrix4x4 m_proj;
    QPointer<QQuickRhiItem> m_item;
};
