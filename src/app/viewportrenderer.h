#pragma once

#include "resintinker/core/gizmo.hpp"
#include "resintinker/core/mesh.hpp"
#include "resintinker/core/placement.hpp"
#include "resintinker/core/viewsettings.hpp"

#include <QMatrix4x4>
#include <QPointer>
#include <QQuickRhiItemRenderer>
#include <atomic>
#include <memory>
#include <optional>
#include <rhi/qrhi.h>
#include <unordered_map>
#include <vector>

struct RenderItem;

// Lives on the Qt Quick render thread. Receives scene state from ViewportItem in synchronize()
// and draws the build plate and all models (one draw per model, vertex buffers shared by models
// with the same mesh, per-model uniforms in dynamic-offset slots). Also answers pick requests for
// zoom-to-cursor and click selection: the scene is rendered once into a 1x1 float target through a
// pick matrix, and the eye-to-surface distance plus the object id are read back asynchronously.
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
    // Grows the per-model uniform slots to hold `count` models.
    void ensureSlots(int count);
    void syncMeshes();

    QRhi* m_rhi = nullptr;
    QVector<quint32> m_rpFormat; // serialized render pass format the main pipelines were built for

    // Plate: position + color vertices; triangles first, then lines.
    std::unique_ptr<QRhiBuffer> m_plateVbuf;
    int m_plateFillVertices = 0;
    double m_gpuTimeMs = 0.0; // GPU time of the last completed frame (0 without timestamps)
    int m_plateLineVertices = 0;
    bool m_plateUploaded = false;
    resintinker::core::BuildVolume m_plateVolume{134.4, 84.0, 165.0};
    quint64 m_plateGeneration = 0;
    std::unique_ptr<QRhiBuffer> m_flatUbuf;
    std::unique_ptr<QRhiShaderResourceBindings> m_flatSrb;
    std::unique_ptr<QRhiGraphicsPipeline> m_fillPipeline;
    std::unique_ptr<QRhiGraphicsPipeline> m_linePipeline;
    // Semi-transparent plate: blended variants with their own uniforms (alpha from the view settings).
    std::unique_ptr<QRhiGraphicsPipeline> m_fillBlendPipeline;
    std::unique_ptr<QRhiGraphicsPipeline> m_lineBlendPipeline;
    std::unique_ptr<QRhiBuffer> m_plateUbuf;
    std::unique_ptr<QRhiShaderResourceBindings> m_plateSrb;
    resintinker::core::ViewSettings m_viewSettings;
    bool m_overhangs = false;

    // Models.
    struct GpuMesh
    {
        std::shared_ptr<const resintinker::core::Mesh> mesh;
        std::unique_ptr<QRhiBuffer> vbuf;
        quint32 vertexCount = 0;
        bool uploaded = false;
    };
    std::unordered_map<const resintinker::core::Mesh*, GpuMesh> m_gpuMeshes;
    std::vector<RenderItem> m_items;
    quint64 m_itemsGeneration = 0;
    std::unique_ptr<QRhiBuffer> m_meshUbuf; // one slot per model
    std::unique_ptr<QRhiShaderResourceBindings> m_meshSrb;
    std::unique_ptr<QRhiGraphicsPipeline> m_meshPipeline;
    // Semi-transparent items: blend, no depth write; back faces, then front faces.
    std::unique_ptr<QRhiGraphicsPipeline> m_meshBlendBackPipeline, m_meshBlendFrontPipeline;
    quint32 m_slotStride = 0;
    int m_slotCapacity = 0;

    // Gizmo overlay (world-space color triangles, drawn last without depth test).
    std::unique_ptr<QRhiGraphicsPipeline> m_gizmoPipeline;
    std::unique_ptr<QRhiBuffer> m_gizmoVbuf;
    quint32 m_gizmoCapacity = 0;                                // vertices
    std::vector<resintinker::core::GizmoVertex> m_gizmoVertices; // gizmo, then island markers
    std::size_t m_markerFirst = 0;
    // Section under the cursor: lines on top (no depth test), after the gizmo vertices in the same buffer.
    std::unique_ptr<QRhiGraphicsPipeline> m_overlayLinePipeline;
    std::size_t m_sectionFirst = 0;
    // Layer range clip (world Z); null: none.
    std::optional<std::pair<float, float>> m_clip;

    // Pick.
    bool m_pickSupported = false;
    bool m_pickIdSupported = false; // RGBA32F target: the object id is read back too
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
    float m_pickObject = 0.0f;
    bool m_pickAwaitingDelivery = false;
    QPointF m_pickNdc;

    // Per-frame state copied from the item.
    QMatrix4x4 m_view;
    quint64 m_vertexUploads = 0;
    QMatrix4x4 m_proj;
    QPointer<QQuickRhiItem> m_item;
};
