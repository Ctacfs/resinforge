#include "viewportrenderer.h"

#include "hollowcontroller.h"
#include "islandcontroller.h"
#include "supportcontroller.h"
#include "viewportitem.h"

#include <QFile>
#include <QMetaObject>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <rhi/qshader.h>
#include <vector>

using namespace resintinker;

namespace {

QShader loadShader(const QString& name)
{
    QFile f(QStringLiteral(":/shaders/") + name + QStringLiteral(".qsb"));
    if (!f.open(QIODevice::ReadOnly)) {
        qFatal("Cannot load shader %s", qPrintable(name));
    }
    return QShader::fromSerialized(f.readAll());
}

QMatrix4x4 toQt(core::Vec3 eye, core::Vec3 target, core::Vec3 up)
{
    QMatrix4x4 m;
    m.lookAt({eye.x, eye.y, eye.z}, {target.x, target.y, target.z}, {up.x, up.y, up.z});
    return m;
}

struct ColorVertex
{
    float x, y, z;
    float r, g, b;
};

constexpr float kBackground[3] = {0.12f, 0.13f, 0.15f};
constexpr float kPlateFill[3] = {0.19f, 0.21f, 0.24f};
constexpr float kGrid[3] = {0.27f, 0.29f, 0.33f};
constexpr float kOutline[3] = {0.55f, 0.60f, 0.68f};
constexpr float kVolume[3] = {0.24f, 0.26f, 0.30f};
constexpr float kModelColor[4] = {0.70f, 0.73f, 0.78f, 1.0f};
constexpr float kSelectedColor[4] = {0.56f, 0.72f, 0.95f, 1.0f};
constexpr float kOutOfVolumeColor[4] = {0.86f, 0.36f, 0.34f, 1.0f};
constexpr float kSelectedOutOfVolumeColor[4] = {0.94f, 0.60f, 0.56f, 1.0f};
constexpr float kSupportColor[4] = {0.62f, 0.66f, 0.58f, 1.0f};
// Selected and active as in Blender: orange, and a brighter yellow-orange for the active support.
constexpr float kSupportSelectedColor[4] = {0.93f, 0.50f, 0.15f, 1.0f};
constexpr float kSupportActiveColor[4] = {1.00f, 0.82f, 0.38f, 1.0f};
// Steep tips/branches: printed, but a warning (magenta: orange is taken by the selection).
constexpr float kSupportSteepColor[4] = {0.85f, 0.30f, 0.80f, 1.0f};
constexpr float kSupportInvalidColor[4] = {0.90f, 0.25f, 0.22f, 1.0f};
constexpr float kSupportGhostColor[4] = {0.40f, 0.85f, 0.95f, 1.0f};

// Uniform block layouts (std140): mesh = mvp + modelView + color + info; flat = mvp.
constexpr std::size_t kMaxIslandMarkers = 500;
constexpr quint32 kMeshUboSize = 64 + 64 + 16 + 16 + 16 + 16 + 16; // ... overhang, clip, zRow
constexpr quint32 kFlatUboSize = 64 + 16; // mvp + params (x: alpha)

std::vector<ColorVertex> buildPlateVertices(const core::BuildVolume& volume, int& fillCount, int& lineCount)
{
    const float hw = float(volume.width / 2);
    const float hd = float(volume.depth / 2);
    const float h = float(volume.height);
    auto v = [](float x, float y, float z, const float* c) { return ColorVertex{x, y, z, c[0], c[1], c[2]}; };

    std::vector<ColorVertex> out;
    const float zf = -0.05f; // fill slightly below Z = 0 so grid lines win the depth test
    out.push_back(v(-hw, -hd, zf, kPlateFill));
    out.push_back(v(hw, -hd, zf, kPlateFill));
    out.push_back(v(hw, hd, zf, kPlateFill));
    out.push_back(v(-hw, -hd, zf, kPlateFill));
    out.push_back(v(hw, hd, zf, kPlateFill));
    out.push_back(v(-hw, hd, zf, kPlateFill));
    fillCount = static_cast<int>(out.size());

    auto line = [&](float x0, float y0, float z0, float x1, float y1, float z1, const float* c) {
        out.push_back(v(x0, y0, z0, c));
        out.push_back(v(x1, y1, z1, c));
    };
    // 10 mm grid, aligned to the plate center.
    for (float x = 10.0f; x < hw; x += 10.0f) {
        line(x, -hd, 0, x, hd, 0, kGrid);
        line(-x, -hd, 0, -x, hd, 0, kGrid);
    }
    line(0, -hd, 0, 0, hd, 0, kGrid);
    for (float y = 10.0f; y < hd; y += 10.0f) {
        line(-hw, y, 0, hw, y, 0, kGrid);
        line(-hw, -y, 0, hw, -y, 0, kGrid);
    }
    line(-hw, 0, 0, hw, 0, 0, kGrid);
    // Printable area outline.
    line(-hw, -hd, 0, hw, -hd, 0, kOutline);
    line(hw, -hd, 0, hw, hd, 0, kOutline);
    line(hw, hd, 0, -hw, hd, 0, kOutline);
    line(-hw, hd, 0, -hw, -hd, 0, kOutline);
    // Build volume: verticals and top rectangle.
    for (auto [x, y] : {std::pair{-hw, -hd}, std::pair{hw, -hd}, std::pair{hw, hd}, std::pair{-hw, hd}}) {
        line(x, y, 0, x, y, h, kVolume);
    }
    line(-hw, -hd, h, hw, -hd, h, kVolume);
    line(hw, -hd, h, hw, hd, h, kVolume);
    line(hw, hd, h, -hw, hd, h, kVolume);
    line(-hw, hd, h, -hw, -hd, h, kVolume);
    lineCount = static_cast<int>(out.size()) - fillCount;
    return out;
}

} // namespace

ViewportRenderer::ViewportRenderer() = default;
ViewportRenderer::~ViewportRenderer() = default;

void ViewportRenderer::releaseResources()
{
    m_pickPipeline.reset();
    m_pickSrb.reset();
    m_pickUbuf.reset();
    m_pickRt.reset();
    m_pickRp.reset();
    m_pickDepth.reset();
    m_pickTex.reset();
    m_meshPipeline.reset();
    m_meshBlendBackPipeline.reset();
    m_meshBlendFrontPipeline.reset();
    m_fillBlendPipeline.reset();
    m_lineBlendPipeline.reset();
    m_plateUbuf.reset();
    m_plateSrb.reset();
    m_meshSrb.reset();
    m_meshUbuf.reset();
    m_gpuMeshes.clear();
    m_slotCapacity = 0;
    m_fillPipeline.reset();
    m_gizmoPipeline.reset();
    m_overlayLinePipeline.reset();
    m_gizmoVbuf.reset();
    m_gizmoCapacity = 0;
    m_linePipeline.reset();
    m_flatSrb.reset();
    m_flatUbuf.reset();
    m_plateVbuf.reset();
    m_plateUploaded = false;
    m_itemsGeneration = 0; // re-take the item list (and re-create vertex buffers) from the item
    m_rpFormat.clear();
    m_pickAwaitingDelivery = false;
}

void ViewportRenderer::ensureSlots(int count)
{
    if (count <= m_slotCapacity && m_meshUbuf) {
        return;
    }
    m_slotCapacity = std::max({count, m_slotCapacity * 2, 8});
    const auto bytes = m_slotStride * static_cast<quint32>(m_slotCapacity);
    const auto stages = QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage;
    m_meshUbuf.reset(m_rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, bytes));
    m_meshUbuf->create();
    // Rebuilding the same SRB objects keeps the pipelines (created against them) valid.
    m_meshSrb->setBindings({QRhiShaderResourceBinding::uniformBufferWithDynamicOffset(
        0, stages, m_meshUbuf.get(), kMeshUboSize)});
    m_meshSrb->create();
    if (m_pickSrb) {
        m_pickUbuf.reset(m_rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, bytes));
        m_pickUbuf->create();
        m_pickSrb->setBindings({QRhiShaderResourceBinding::uniformBufferWithDynamicOffset(
            0, stages, m_pickUbuf.get(), kMeshUboSize)});
        m_pickSrb->create();
    }
}

void ViewportRenderer::syncMeshes()
{
    // Drop buffers of meshes no model uses any more; add entries (uploaded in render()) for new ones.
    std::erase_if(m_gpuMeshes, [this](const auto& entry) {
        return std::none_of(m_items.begin(), m_items.end(),
                            [&](const RenderItem& it) { return it.mesh.get() == entry.first; });
    });
    for (const RenderItem& it : m_items) {
        if (it.mesh && !m_gpuMeshes.contains(it.mesh.get())) {
            GpuMesh g;
            g.mesh = it.mesh;
            m_gpuMeshes.emplace(it.mesh.get(), std::move(g));
            if (it.style == RenderItem::Model) {
                ++m_vertexUploads;
            }
        }
    }
}

void ViewportRenderer::initialize(QRhiCommandBuffer*)
{
    if (m_rhi != rhi()) {
        // New QRhi (first run or device change): drop all resources created with the old one.
        releaseResources();
        m_rhi = rhi();
    }
    // initialize() runs whenever the color buffer is recreated (e.g. on resize). Pipelines only
    // need rebuilding when the render pass format changes (e.g. sample count).
    const QVector<quint32> format = renderTarget()->renderPassDescriptor()->serializedFormat();
    if (!m_meshPipeline || format != m_rpFormat) {
        m_rpFormat = format;
        createMainPipelines();
    }
    if (!m_pickPipeline) {
        createPickResources();
    }
}

void ViewportRenderer::createMainPipelines()
{
    if (!m_flatUbuf) {
        m_flatUbuf.reset(m_rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, kFlatUboSize));
        m_flatUbuf->create();
        m_flatSrb.reset(m_rhi->newShaderResourceBindings());
        m_flatSrb->setBindings({QRhiShaderResourceBinding::uniformBuffer(
            0, QRhiShaderResourceBinding::VertexStage, m_flatUbuf.get())});
        m_flatSrb->create();
        m_plateUbuf.reset(m_rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, kFlatUboSize));
        m_plateUbuf->create();
        m_plateSrb.reset(m_rhi->newShaderResourceBindings());
        m_plateSrb->setBindings({QRhiShaderResourceBinding::uniformBuffer(
            0, QRhiShaderResourceBinding::VertexStage, m_plateUbuf.get())});
        m_plateSrb->create();

        m_slotStride = static_cast<quint32>(m_rhi->ubufAligned(kMeshUboSize));
        m_meshSrb.reset(m_rhi->newShaderResourceBindings());
        ensureSlots(8);

        m_plateUploaded = false;
    }

    QRhiRenderPassDescriptor* rp = renderTarget()->renderPassDescriptor();
    const int samples = renderTarget()->sampleCount();

    const QShader flatVs = loadShader(QStringLiteral("flat.vert"));
    const QShader flatFs = loadShader(QStringLiteral("flat.frag"));
    QRhiVertexInputLayout flatLayout;
    flatLayout.setBindings({{sizeof(ColorVertex)}});
    flatLayout.setAttributes({{0, 0, QRhiVertexInputAttribute::Float3, 0},
                              {0, 1, QRhiVertexInputAttribute::Float3, 3 * sizeof(float)}});

    QRhiGraphicsPipeline::TargetBlend blend;
    blend.enable = true;
    blend.srcColor = QRhiGraphicsPipeline::SrcAlpha;
    blend.dstColor = QRhiGraphicsPipeline::OneMinusSrcAlpha;
    blend.srcAlpha = QRhiGraphicsPipeline::One;
    blend.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;
    auto makeFlat = [&](QRhiGraphicsPipeline::Topology topology, bool depth = true, bool blended = false) {
        std::unique_ptr<QRhiGraphicsPipeline> p(m_rhi->newGraphicsPipeline());
        p->setTopology(topology);
        p->setDepthTest(depth);
        p->setDepthWrite(depth && !blended);
        if (blended) {
            p->setTargetBlends({blend});
        }
        p->setSampleCount(samples);
        p->setShaderStages({{QRhiShaderStage::Vertex, flatVs}, {QRhiShaderStage::Fragment, flatFs}});
        p->setVertexInputLayout(flatLayout);
        p->setShaderResourceBindings(m_flatSrb.get());
        p->setRenderPassDescriptor(rp);
        p->create();
        return p;
    };
    m_fillPipeline = makeFlat(QRhiGraphicsPipeline::Triangles);
    m_linePipeline = makeFlat(QRhiGraphicsPipeline::Lines);
    m_gizmoPipeline = makeFlat(QRhiGraphicsPipeline::Triangles, false);
    m_overlayLinePipeline = makeFlat(QRhiGraphicsPipeline::Lines, false);
    m_fillBlendPipeline = makeFlat(QRhiGraphicsPipeline::Triangles, true, true);
    m_lineBlendPipeline = makeFlat(QRhiGraphicsPipeline::Lines, true, true);

    QRhiVertexInputLayout meshLayout;
    meshLayout.setBindings({{3 * sizeof(float)}});
    meshLayout.setAttributes({{0, 0, QRhiVertexInputAttribute::Float3, 0}});
    m_meshPipeline.reset(m_rhi->newGraphicsPipeline());
    m_meshPipeline->setDepthTest(true);
    m_meshPipeline->setDepthWrite(true);
    m_meshPipeline->setCullMode(QRhiGraphicsPipeline::None);
    m_meshPipeline->setSampleCount(samples);
    m_meshPipeline->setShaderStages({{QRhiShaderStage::Vertex, loadShader(QStringLiteral("mesh.vert"))},
                                     {QRhiShaderStage::Fragment, loadShader(QStringLiteral("mesh.frag"))}});
    m_meshPipeline->setVertexInputLayout(meshLayout);
    m_meshPipeline->setShaderResourceBindings(m_meshSrb.get());
    m_meshPipeline->setRenderPassDescriptor(rp);
    m_meshPipeline->create();

    // Semi-transparent items are drawn in two passes, back faces then front faces: their triangles are not sorted,
    // and mixing the two (cap color inside a cut) in draw order would show as blotches.
    for (auto [pipeline, cull] : {std::pair{&m_meshBlendBackPipeline, QRhiGraphicsPipeline::Front},
                                  std::pair{&m_meshBlendFrontPipeline, QRhiGraphicsPipeline::Back}}) {
        pipeline->reset(m_rhi->newGraphicsPipeline());
        (*pipeline)->setDepthTest(true);
        (*pipeline)->setDepthWrite(false);
        (*pipeline)->setTargetBlends({blend});
        (*pipeline)->setCullMode(cull);
        (*pipeline)->setSampleCount(samples);
        (*pipeline)->setShaderStages({{QRhiShaderStage::Vertex, loadShader(QStringLiteral("mesh.vert"))},
                                      {QRhiShaderStage::Fragment, loadShader(QStringLiteral("mesh.frag"))}});
        (*pipeline)->setVertexInputLayout(meshLayout);
        (*pipeline)->setShaderResourceBindings(m_meshSrb.get());
        (*pipeline)->setRenderPassDescriptor(rp);
        (*pipeline)->create();
    }
}

void ViewportRenderer::createPickResources()
{
    m_pickIdSupported = m_rhi->isTextureFormatSupported(QRhiTexture::RGBA32F);
    m_pickSupported = m_pickIdSupported || m_rhi->isTextureFormatSupported(QRhiTexture::R32F);
    if (!m_pickSupported) {
        qWarning(
            "Float textures not supported: zoom-to-cursor falls back to the plate plane, no click selection");
        return;
    }
    if (!m_pickIdSupported) {
        qWarning("RGBA32F render targets not supported: click selection unavailable (use the model list)");
    }
    m_pickTex.reset(m_rhi->newTexture(m_pickIdSupported ? QRhiTexture::RGBA32F : QRhiTexture::R32F,
                                      QSize(1, 1), 1,
                                      QRhiTexture::RenderTarget | QRhiTexture::UsedAsTransferSource));
    m_pickTex->create();
    m_pickDepth.reset(m_rhi->newRenderBuffer(QRhiRenderBuffer::DepthStencil, QSize(1, 1)));
    m_pickDepth->create();
    QRhiTextureRenderTargetDescription desc{QRhiColorAttachment(m_pickTex.get())};
    desc.setDepthStencilBuffer(m_pickDepth.get());
    m_pickRt.reset(m_rhi->newTextureRenderTarget(desc));
    m_pickRp.reset(m_pickRt->newCompatibleRenderPassDescriptor());
    m_pickRt->setRenderPassDescriptor(m_pickRp.get());
    m_pickRt->create();

    m_pickSrb.reset(m_rhi->newShaderResourceBindings());
    const int capacity = m_slotCapacity;
    m_slotCapacity = 0; // force (re)creation of both slot buffers, now that the pick SRB exists
    ensureSlots(std::max(capacity, 8));

    QRhiVertexInputLayout layout;
    layout.setBindings({{3 * sizeof(float)}});
    layout.setAttributes({{0, 0, QRhiVertexInputAttribute::Float3, 0}});
    m_pickPipeline.reset(m_rhi->newGraphicsPipeline());
    m_pickPipeline->setDepthTest(true);
    m_pickPipeline->setDepthWrite(true);
    m_pickPipeline->setCullMode(QRhiGraphicsPipeline::None);
    m_pickPipeline->setShaderStages({{QRhiShaderStage::Vertex, loadShader(QStringLiteral("mesh.vert"))},
                                     {QRhiShaderStage::Fragment, loadShader(QStringLiteral("pick.frag"))}});
    m_pickPipeline->setVertexInputLayout(layout);
    m_pickPipeline->setShaderResourceBindings(m_pickSrb.get());
    m_pickPipeline->setRenderPassDescriptor(m_pickRp.get());
    m_pickPipeline->create();

    m_pickReadback.completed = [this] {
        float px[4] = {-1.0f, 0.0f, 0.0f, 0.0f};
        const auto n = std::min<qsizetype>(m_pickReadback.data.size(), static_cast<qsizetype>(sizeof(px)));
        if (n >= static_cast<qsizetype>(sizeof(float))) {
            std::memcpy(px, m_pickReadback.data.constData(), static_cast<std::size_t>(n));
        }
        m_pickDistance = px[0] > 0.0f ? px[0] : -1.0f;
        m_pickObject = (m_pickIdSupported && px[0] > 0.0f) ? px[1] : 0.0f;
        m_pickCompletedId = m_pickRenderedId;
    };
}

void ViewportRenderer::synchronize(QQuickRhiItem* rhiItem)
{
    auto* item = static_cast<ViewportItem*>(rhiItem);
    m_item = rhiItem;
    item->m_gpuTimeMs = m_gpuTimeMs; // GUI thread is blocked during synchronize

    // Deliver a finished pick to the GUI thread (queued: never mutate item state from here).
    if (const quint64 done = m_pickCompletedId.load(); done != 0 && done == m_pickRenderedId) {
        const float distance = m_pickDistance;
        const auto object = static_cast<quint64>(std::lround(m_pickObject));
        QMetaObject::invokeMethod(
            item, [item, done, distance, object] { item->applyPick(done, distance, object); },
            Qt::QueuedConnection);
        m_pickCompletedId = 0;
        m_pickAwaitingDelivery = false;
    }

    if (item->m_plateGeneration != m_plateGeneration) {
        m_plateGeneration = item->m_plateGeneration;
        m_plateVolume = item->m_plateVolume;
        m_plateUploaded = false;
    }
    if (item->m_itemsGeneration != m_itemsGeneration) {
        m_items = item->m_items; // GUI thread is blocked during synchronize
        m_itemsGeneration = item->m_itemsGeneration;
        syncMeshes();
        item->m_itemsTakenGeneration = m_itemsGeneration;
    }
    m_viewSettings = item->m_viewSettings;
    m_clip.reset();
    if (item->m_clip) {
        m_clip = std::pair{static_cast<float>(std::max(item->m_clip->low, -1e30)),
                           static_cast<float>(std::min(item->m_clip->high, 1e30))};
    }
    m_overhangs = item->overhangsShown();
    item->m_vertexUploads = m_vertexUploads;
    item->m_idPickSupported = m_pickIdSupported;

    const core::OrbitCamera& cam = item->m_camera;
    const QSize px = renderTarget()->pixelSize();
    const float aspect = px.height() > 0 ? float(px.width()) / float(px.height()) : 1.0f;
    const auto [nearPlane, farPlane] = cam.clipPlanes(item->sceneBounds());
    m_view = toQt(cam.eye(), cam.target(), cam.up());
    m_proj.setToIdentity();
    m_proj.perspective(qRadiansToDegrees(cam.fovY()), aspect, nearPlane, farPlane);

    // Gizmo: rebuilt every synchronized frame while shown (a few thousand vertices).
    m_gizmoVertices.clear();
    if (item->m_gizmoShownMode != core::GizmoMode::None) {
        core::GizmoView gv{cam, static_cast<float>(item->width()), static_cast<float>(item->height())};
        m_gizmoVertices = core::buildGizmo(item->m_gizmoShownMode, gv, item->m_gizmoCenter,
                                           item->m_gizmoHighlight, item->m_gizmoZLocked);
    }
    // Free edit handles: constant-size octahedra drawn on top like the gizmo (before m_markerFirst).
    if (const SupportController* supports = SupportController::instance(); supports && supports->active()) {
        core::GizmoView gv{cam, static_cast<float>(item->width()), static_cast<float>(item->height())};
        for (const SupportController::Handle& h : supports->handles()) {
            const core::Vec3 c{static_cast<float>(h.world.x), static_cast<float>(h.world.y),
                               static_cast<float>(h.world.z)};
            const float s = gv.worldPerPixel(c) * (h.highlighted ? 11.0f : 8.0f);
            const float rgb[3] = {h.highlighted ? 1.0f : 0.25f, h.highlighted ? 0.95f : 0.85f,
                                  h.highlighted ? 0.4f : (h.trunkTop ? 1.0f : 0.55f)};
            const core::Vec3 v[6] = {{c.x + s, c.y, c.z}, {c.x - s, c.y, c.z}, {c.x, c.y + s, c.z},
                                     {c.x, c.y - s, c.z}, {c.x, c.y, c.z + s}, {c.x, c.y, c.z - s}};
            static constexpr int faces[8][3] = {{0, 2, 4}, {2, 1, 4}, {1, 3, 4}, {3, 0, 4},
                                                {2, 0, 5}, {1, 2, 5}, {3, 1, 5}, {0, 3, 5}};
            for (int f = 0; f < 8; ++f) {
                const float shade = f < 4 ? 1.0f : 0.7f;
                for (int corner : faces[f]) {
                    m_gizmoVertices.push_back({v[corner].x, v[corner].y, v[corner].z, rgb[0] * shade,
                                               rgb[1] * shade, rgb[2] * shade});
                }
            }
        }
    }
    // Drain hole rotation handles (Hollow mode), drawn the same way.
    if (const HollowController* hollow = HollowController::instance(); hollow && hollow->active()) {
        core::GizmoView gv{cam, static_cast<float>(item->width()), static_cast<float>(item->height())};
        for (const HollowController::Handle& h : hollow->handles()) {
            const core::Vec3 c{static_cast<float>(h.world.x), static_cast<float>(h.world.y),
                               static_cast<float>(h.world.z)};
            const float s = gv.worldPerPixel(c) * (h.highlighted ? 9.0f : 7.0f);
            const float rgb[3] = {h.highlighted ? 1.0f : 0.25f, h.highlighted ? 0.95f : 0.85f,
                                  h.highlighted ? 0.4f : 1.0f};
            const core::Vec3 v[6] = {{c.x + s, c.y, c.z}, {c.x - s, c.y, c.z}, {c.x, c.y + s, c.z},
                                     {c.x, c.y - s, c.z}, {c.x, c.y, c.z + s}, {c.x, c.y, c.z - s}};
            static constexpr int faces[8][3] = {{0, 2, 4}, {2, 1, 4}, {1, 3, 4}, {3, 0, 4},
                                                {2, 0, 5}, {1, 2, 5}, {3, 1, 5}, {0, 3, 5}};
            for (int f = 0; f < 8; ++f) {
                const float shade = f < 4 ? 1.0f : 0.7f;
                for (int corner : faces[f]) {
                    m_gizmoVertices.push_back({v[corner].x, v[corner].y, v[corner].z, rgb[0] * shade,
                                               rgb[1] * shade, rgb[2] * shade});
                }
            }
        }
    }
    // Island markers (Supports mode): small red octahedra of constant screen size after the gizmo vertices,
    // drawn with the depth test (the model hides them; the island list keeps them findable).
    m_markerFirst = m_gizmoVertices.size();
    std::vector<core::Vec3d> markers; // islands (Supports mode) and closed cavities (Hollow mode)
    bool staleMarkers = false;        // the last result while a new one is computed: grey
    if (const IslandController* islands = IslandController::instance();
        islands && item->islandMarkersShown()) {
        markers = islands->markerPositions();
        staleMarkers = islands->stale();
    }
    if (const HollowController* hollow = HollowController::instance();
        hollow && item->trappedMarkersShown()) {
        const auto positions = hollow->markerPositions();
        markers.insert(markers.end(), positions.begin(), positions.end());
        staleMarkers = staleMarkers || hollow->stale();
    }
    if (!markers.empty()) {
        core::GizmoView gv{cam, static_cast<float>(item->width()), static_cast<float>(item->height())};
        const auto& list = markers;
        const std::size_t n = std::min<std::size_t>(list.size(), kMaxIslandMarkers);
        m_gizmoVertices.reserve(m_gizmoVertices.size() + n * 24);
        for (std::size_t k = 0; k < n; ++k) {
            if (m_clip && (list[k].z < m_clip->first || list[k].z > m_clip->second)) {
                continue; // its point is cut away
            }
            const core::Vec3 c{static_cast<float>(list[k].x), static_cast<float>(list[k].y),
                               static_cast<float>(list[k].z)};
            const float s = gv.worldPerPixel(c) * 6.0f;
            const core::Vec3 v[6] = {{c.x + s, c.y, c.z}, {c.x - s, c.y, c.z}, {c.x, c.y + s, c.z},
                                     {c.x, c.y - s, c.z}, {c.x, c.y, c.z + s}, {c.x, c.y, c.z - s}};
            static constexpr int faces[8][3] = {{0, 2, 4}, {2, 1, 4}, {1, 3, 4}, {3, 0, 4},
                                                {2, 0, 5}, {1, 2, 5}, {3, 1, 5}, {0, 3, 5}};
            for (int f = 0; f < 8; ++f) {
                const float shade = f < 4 ? 1.0f : 0.7f;
                for (int corner : faces[f]) {
                    const float r = staleMarkers ? 0.6f : 0.95f;
                    const float gb = staleMarkers ? 0.6f : 0.15f;
                    m_gizmoVertices.push_back(
                        {v[corner].x, v[corner].y, v[corner].z, r * shade, gb * shade, gb * shade});
                }
            }
        }
    }

    m_sectionFirst = m_gizmoVertices.size();
    if (item->m_sectionVisible) {
        m_gizmoVertices.insert(m_gizmoVertices.end(), item->m_sectionLines.begin(), item->m_sectionLines.end());
    }

    if (item->m_pickInFlight && item->m_pickId != m_pickRequestedId) {
        m_pickRequestedId = item->m_pickId;
        m_pickNdc = item->m_pickNdc;
        if (!m_pickSupported || m_items.empty()) {
            // Nothing to pick against: answer immediately with "no hit".
            const quint64 id = m_pickRequestedId;
            QMetaObject::invokeMethod(
                item, [item, id] { item->applyPick(id, -1.0f, 0); }, Qt::QueuedConnection);
            m_pickRenderedId = id;
        }
    }

    // A pick result is read back asynchronously and only delivered in a later synchronize().
    // Calling update() from the render thread does not schedule a new frame, so ask the item
    // (on the GUI thread) for another frame until the result has been delivered.
    const bool pickPending = m_pickAwaitingDelivery ||
                             (m_pickSupported && !m_items.empty() && m_pickRequestedId != m_pickRenderedId);
    if (pickPending) {
        QMetaObject::invokeMethod(item, [item] { item->update(); }, Qt::QueuedConnection);
    }
}

void ViewportRenderer::render(QRhiCommandBuffer* cb)
{
    // The whole window's frame, one or two frames late; 0 when the API has no timestamps.
    m_gpuTimeMs = m_rhi->isFeatureSupported(QRhi::Timestamps) ? cb->lastCompletedGpuTime() * 1000.0 : 0.0;
    QRhiResourceUpdateBatch* rub = m_rhi->nextResourceUpdateBatch();

    if (!m_plateUploaded) {
        // (Re)built when the printer changes: a few hundred vertices.
        int fill = 0, lines = 0;
        const auto plate = buildPlateVertices(m_plateVolume, fill, lines);
        m_plateFillVertices = fill;
        m_plateLineVertices = lines;
        const auto bytes = static_cast<quint32>(plate.size() * sizeof(ColorVertex));
        if (!m_plateVbuf || m_plateVbuf->size() != bytes) {
            m_plateVbuf.reset(m_rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, bytes));
            m_plateVbuf->create();
        }
        rub->uploadStaticBuffer(m_plateVbuf.get(), plate.data());
        m_plateUploaded = true;
    }

    for (auto& [key, g] : m_gpuMeshes) {
        if (g.uploaded || !g.mesh || g.mesh->empty()) {
            continue;
        }
        g.uploaded = true;
        const auto& pos = g.mesh->positions();
        const auto bytes = static_cast<quint32>(pos.size() * sizeof(float));
        g.vbuf.reset(m_rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, bytes));
        if (g.vbuf->create()) {
            rub->uploadStaticBuffer(g.vbuf.get(), pos.data());
            g.vertexCount = static_cast<quint32>(pos.size() / 3);
        } else {
            qWarning("Cannot allocate a %u byte vertex buffer for a model", bytes);
            g.vbuf.reset();
        }
    }
    ensureSlots(static_cast<int>(m_items.size()));

    const QMatrix4x4 corr = m_rhi->clipSpaceCorrMatrix();
    const QMatrix4x4 vp = corr * m_proj * m_view;
    rub->updateDynamicBuffer(m_flatUbuf.get(), 0, 64, vp.constData());
    const float flatParams[4] = {1.0f, 0.0f, 0.0f, 0.0f};
    rub->updateDynamicBuffer(m_flatUbuf.get(), 64, 16, flatParams);
    const float plateAlpha = m_viewSettings.alpha(resintinker::core::ViewCategory::Plate);
    rub->updateDynamicBuffer(m_plateUbuf.get(), 0, 64, vp.constData());
    const float plateParams[4] = {plateAlpha, 0.0f, 0.0f, 0.0f};
    rub->updateDynamicBuffer(m_plateUbuf.get(), 64, 16, plateParams);
    // Per item: alpha from the view settings (overlays always opaque); hidden items are neither drawn nor
    // picked.
    std::vector<float> alphas(m_items.size(), 1.0f);
    std::vector<std::size_t> opaque, blended;
    std::vector<std::pair<float, std::size_t>> blendedByDistance;
    const QMatrix4x4 viewInv = m_view.inverted();
    const QVector3D upView = m_view.mapVector(QVector3D(0, 0, 1)).normalized();
    const float overhang[4] = {upView.x(), upView.y(), upView.z(),
                               static_cast<float>(std::cos(m_viewSettings.overhangAngle * M_PI / 180.0))};
    const QVector3D eye = viewInv.map(QVector3D(0, 0, 0));
    for (std::size_t i = 0; i < m_items.size(); ++i) {
        const RenderItem& it = m_items[i];
        alphas[i] = it.overlay ? 1.0f : m_viewSettings.alpha(it.category);
        if (alphas[i] >= 1.0f) {
            opaque.push_back(i);
        } else if (alphas[i] > 0.0f) {
            const auto& b = it.mesh->bounds();
            const QVector3D c = it.model.map(QVector3D((b.min.x + b.max.x) * 0.5f, (b.min.y + b.max.y) * 0.5f,
                                                       (b.min.z + b.max.z) * 0.5f));
            blendedByDistance.push_back({(c - eye).lengthSquared(), i});
        }
    }
    std::sort(blendedByDistance.begin(), blendedByDistance.end(),
              [](const auto& a, const auto& b) { return a.first > b.first; }); // back to front
    for (const auto& [d, i] : blendedByDistance) {
        blended.push_back(i);
    }
    // Layer range clip: models, supports and holes (not the raft); cut models show their inside as the cap.
    std::array<float, 4> clipBuf{};
    auto clipOf = [&](const RenderItem& it) -> const float* {
        const bool clipped = m_clip && it.category != core::ViewCategory::Raft &&
                             it.category != core::ViewCategory::Plate;
        clipBuf = {clipped ? m_clip->first : 0.0f, clipped ? m_clip->second : 0.0f, clipped ? 1.0f : 0.0f,
                   clipped && it.style == RenderItem::Model ? 1.0f : 0.0f};
        return clipBuf.data();
    };
    std::vector<std::size_t> pickable = opaque;
    pickable.insert(pickable.end(), blended.begin(), blended.end());
    // Per-model uniforms; models whose buffer is missing are skipped when drawing.
    for (std::size_t i = 0; i < m_items.size(); ++i) {
        const RenderItem& it = m_items[i];
        const quint32 offset = static_cast<quint32>(i) * m_slotStride;
        const QMatrix4x4 mvp = vp * it.model;
        const QMatrix4x4 modelView = m_view * it.model;
        const float* color = it.outOfVolume ? (it.selected ? kSelectedOutOfVolumeColor : kOutOfVolumeColor)
                                            : (it.selected ? kSelectedColor : kModelColor);
        switch (it.style) {
        case RenderItem::Support:
            color = kSupportColor;
            break;
        case RenderItem::SupportSelected:
            color = kSupportSelectedColor;
            break;
        case RenderItem::SupportActive:
            color = kSupportActiveColor;
            break;
        case RenderItem::SupportSteep:
            color = kSupportSteepColor;
            break;
        case RenderItem::SupportInvalid:
            color = kSupportInvalidColor;
            break;
        case RenderItem::SupportGhost:
            color = kSupportGhostColor;
            break;
        case RenderItem::Model:
            break;
        }
        const bool tint = m_overhangs && it.style == RenderItem::Model;
        const float info[4] = {static_cast<float>(it.id), tint ? 1.0f : 0.0f, 0.0f, 0.0f};
        const float rgba[4] = {color[0], color[1], color[2], alphas[i]};
        rub->updateDynamicBuffer(m_meshUbuf.get(), offset, 64, mvp.constData());
        rub->updateDynamicBuffer(m_meshUbuf.get(), offset + 64, 64, modelView.constData());
        rub->updateDynamicBuffer(m_meshUbuf.get(), offset + 128, 16, rgba);
        rub->updateDynamicBuffer(m_meshUbuf.get(), offset + 144, 16, info);
        rub->updateDynamicBuffer(m_meshUbuf.get(), offset + 160, 16, overhang);
        rub->updateDynamicBuffer(m_meshUbuf.get(), offset + 176, 16, clipOf(it));
        const float zRow[4] = {it.model(2, 0), it.model(2, 1), it.model(2, 2), it.model(2, 3)};
        rub->updateDynamicBuffer(m_meshUbuf.get(), offset + 192, 16, zRow);
    }
    auto drawModels = [&](QRhiCommandBuffer* cmd, QRhiShaderResourceBindings* srb,
                          const std::vector<std::size_t>& order) {
        for (const std::size_t i : order) {
            const auto g = m_gpuMeshes.find(m_items[i].mesh.get());
            if (g == m_gpuMeshes.end() || !g->second.vbuf) {
                continue;
            }
            const QRhiCommandBuffer::DynamicOffset dyn(0, static_cast<quint32>(i) * m_slotStride);
            cmd->setShaderResources(srb, 1, &dyn);
            const QRhiCommandBuffer::VertexInput in(g->second.vbuf.get(), 0);
            cmd->setVertexInput(0, 1, &in);
            cmd->draw(g->second.vertexCount);
        }
    };

    const bool doPick = m_pickSupported && !m_items.empty() && m_pickRequestedId != m_pickRenderedId;
    // (Hidden items are skipped by the pick pass: clicks go through them.)
    if (doPick) {
        // Pick matrix: maps the one-pixel region around the cursor onto the whole 1x1 target.
        const QSize px = renderTarget()->pixelSize();
        const auto w = static_cast<float>(px.width());
        const auto h = static_cast<float>(px.height());
        QMatrix4x4 pick;
        pick(0, 0) = w;
        pick(0, 3) = -w * static_cast<float>(m_pickNdc.x());
        pick(1, 1) = h;
        pick(1, 3) = -h * static_cast<float>(m_pickNdc.y());
        const QMatrix4x4 pickVp = corr * pick * m_proj * m_view;
        for (std::size_t i = 0; i < m_items.size(); ++i) {
            const RenderItem& it = m_items[i];
            const quint32 offset = static_cast<quint32>(i) * m_slotStride;
            const QMatrix4x4 pickMvp = pickVp * it.model;
            const QMatrix4x4 modelView = m_view * it.model;
            const float info[4] = {static_cast<float>(it.id), 0.0f, 0.0f, 0.0f};
            rub->updateDynamicBuffer(m_pickUbuf.get(), offset, 64, pickMvp.constData());
            rub->updateDynamicBuffer(m_pickUbuf.get(), offset + 64, 64, modelView.constData());
            rub->updateDynamicBuffer(m_pickUbuf.get(), offset + 144, 16, info);
            rub->updateDynamicBuffer(m_pickUbuf.get(), offset + 176, 16, clipOf(it));
            const float zRow[4] = {it.model(2, 0), it.model(2, 1), it.model(2, 2), it.model(2, 3)};
            rub->updateDynamicBuffer(m_pickUbuf.get(), offset + 192, 16, zRow);
        }

        cb->beginPass(m_pickRt.get(), Qt::transparent, {1.0f, 0}, rub);
        rub = nullptr;
        cb->setGraphicsPipeline(m_pickPipeline.get());
        cb->setViewport({0, 0, 1, 1});
        drawModels(cb, m_pickSrb.get(), pickable);
        QRhiResourceUpdateBatch* readback = m_rhi->nextResourceUpdateBatch();
        readback->readBackTexture({m_pickTex.get()}, &m_pickReadback);
        cb->endPass(readback);
        m_pickRenderedId = m_pickRequestedId;
        m_pickAwaitingDelivery = true;
    }

    const auto gizmoCount = static_cast<quint32>(m_gizmoVertices.size());
    if (gizmoCount > 0) {
        if (gizmoCount > m_gizmoCapacity) {
            m_gizmoCapacity = std::max(gizmoCount, 4096u);
            m_gizmoVbuf.reset(
                m_rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::VertexBuffer,
                                 m_gizmoCapacity * static_cast<quint32>(sizeof(core::GizmoVertex))));
            m_gizmoVbuf->create();
        }
        if (!rub) {
            rub = m_rhi->nextResourceUpdateBatch(); // the pick pass consumed the first batch
        }
        rub->updateDynamicBuffer(m_gizmoVbuf.get(), 0,
                                 gizmoCount * static_cast<quint32>(sizeof(core::GizmoVertex)),
                                 m_gizmoVertices.data());
    }

    const QColor clear = QColor::fromRgbF(kBackground[0], kBackground[1], kBackground[2]);
    cb->beginPass(renderTarget(), clear, {1.0f, 0}, rub);
    const QSize px = renderTarget()->pixelSize();
    cb->setViewport({0, 0, float(px.width()), float(px.height())});

    const QRhiCommandBuffer::VertexInput plateIn(m_plateVbuf.get(), 0);
    auto drawPlate = [&](bool isBlended) {
        cb->setGraphicsPipeline(isBlended ? m_fillBlendPipeline.get() : m_fillPipeline.get());
        cb->setShaderResources(m_plateSrb.get());
        cb->setVertexInput(0, 1, &plateIn);
        cb->draw(static_cast<quint32>(m_plateFillVertices));
        cb->setGraphicsPipeline(isBlended ? m_lineBlendPipeline.get() : m_linePipeline.get());
        cb->setShaderResources(m_plateSrb.get());
        cb->setVertexInput(0, 1, &plateIn);
        cb->draw(static_cast<quint32>(m_plateLineVertices), 1, static_cast<quint32>(m_plateFillVertices));
    };
    if (plateAlpha >= 1.0f) {
        drawPlate(false);
    }
    if (!opaque.empty()) {
        cb->setGraphicsPipeline(m_meshPipeline.get());
        drawModels(cb, m_meshSrb.get(), opaque);
    }
    // Semi-transparent: the plate (farthest, under everything), then items back to front.
    if (plateAlpha > 0.0f && plateAlpha < 1.0f) {
        drawPlate(true);
    }
    const auto markerFirst = static_cast<quint32>(m_markerFirst);
    const auto sectionFirst = static_cast<quint32>(m_sectionFirst);
    if (sectionFirst > markerFirst && m_gizmoVbuf) {
        cb->setGraphicsPipeline(m_fillPipeline.get());
        cb->setShaderResources(m_flatSrb.get());
        const QRhiCommandBuffer::VertexInput markerIn(m_gizmoVbuf.get(), 0);
        cb->setVertexInput(0, 1, &markerIn);
        cb->draw(sectionFirst - markerFirst, 1, markerFirst);
    }
    for (std::size_t i : blended) { // back to front; per item its back faces, then its front faces
        const std::vector<std::size_t> one{i};
        cb->setGraphicsPipeline(m_meshBlendBackPipeline.get());
        drawModels(cb, m_meshSrb.get(), one);
        cb->setGraphicsPipeline(m_meshBlendFrontPipeline.get());
        drawModels(cb, m_meshSrb.get(), one);
    }
    if (markerFirst > 0 && m_gizmoVbuf) {
        cb->setGraphicsPipeline(m_gizmoPipeline.get());
        cb->setShaderResources(m_flatSrb.get());
        const QRhiCommandBuffer::VertexInput gizmoIn(m_gizmoVbuf.get(), 0);
        cb->setVertexInput(0, 1, &gizmoIn);
        cb->draw(markerFirst);
    }
    if (gizmoCount > sectionFirst && m_gizmoVbuf) { // section under the cursor, on top
        cb->setGraphicsPipeline(m_overlayLinePipeline.get());
        cb->setShaderResources(m_flatSrb.get());
        const QRhiCommandBuffer::VertexInput sectionIn(m_gizmoVbuf.get(), 0);
        cb->setVertexInput(0, 1, &sectionIn);
        cb->draw(gizmoCount - sectionFirst, 1, sectionFirst);
    }
    cb->endPass();
}
