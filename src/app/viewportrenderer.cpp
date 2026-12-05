#include "viewportrenderer.h"

#include "printerprofile.h"
#include "viewportitem.h"

#include <QFile>
#include <QMetaObject>
#include <rhi/qshader.h>

#include <cstring>
#include <vector>

using namespace resinforge;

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
constexpr float kOutOfVolumeColor[4] = {0.86f, 0.36f, 0.34f, 1.0f};

// Uniform block layouts (std140): mesh = mvp + modelView + color; flat = mvp.
constexpr quint32 kMeshUboSize = 64 + 64 + 16;
constexpr quint32 kFlatUboSize = 64;

std::vector<ColorVertex> buildPlateVertices(int& fillCount, int& lineCount)
{
    const float hw = kPhotonMono4K.plateWidthMm / 2;
    const float hd = kPhotonMono4K.plateDepthMm / 2;
    const float h = kPhotonMono4K.buildHeightMm;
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
    m_meshSrb.reset();
    m_meshUbuf.reset();
    m_meshVbuf.reset();
    m_fillPipeline.reset();
    m_linePipeline.reset();
    m_flatSrb.reset();
    m_flatUbuf.reset();
    m_plateVbuf.reset();
    m_plateUploaded = false;
    m_uploadedGeneration = 0;
    m_meshVertexCount = 0;
    m_rpFormat.clear();
    m_pickAwaitingDelivery = false;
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
        m_flatSrb->setBindings({QRhiShaderResourceBinding::uniformBuffer(0, QRhiShaderResourceBinding::VertexStage,
                                                                         m_flatUbuf.get())});
        m_flatSrb->create();

        m_meshUbuf.reset(m_rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, kMeshUboSize));
        m_meshUbuf->create();
        m_meshSrb.reset(m_rhi->newShaderResourceBindings());
        m_meshSrb->setBindings({QRhiShaderResourceBinding::uniformBuffer(
            0, QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage,
            m_meshUbuf.get())});
        m_meshSrb->create();

        int fill = 0, lines = 0;
        const auto plate = buildPlateVertices(fill, lines);
        m_plateFillVertices = fill;
        m_plateLineVertices = lines;
        m_plateVbuf.reset(m_rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer,
                                           static_cast<quint32>(plate.size() * sizeof(ColorVertex))));
        m_plateVbuf->create();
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

    auto makeFlat = [&](QRhiGraphicsPipeline::Topology topology) {
        std::unique_ptr<QRhiGraphicsPipeline> p(m_rhi->newGraphicsPipeline());
        p->setTopology(topology);
        p->setDepthTest(true);
        p->setDepthWrite(true);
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
}

void ViewportRenderer::createPickResources()
{
    m_pickSupported = m_rhi->isTextureFormatSupported(QRhiTexture::R32F);
    if (!m_pickSupported) {
        qWarning("R32F textures not supported: zoom-to-cursor falls back to the plate plane");
        return;
    }
    m_pickTex.reset(m_rhi->newTexture(QRhiTexture::R32F, QSize(1, 1), 1,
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

    m_pickUbuf.reset(m_rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, kMeshUboSize));
    m_pickUbuf->create();
    m_pickSrb.reset(m_rhi->newShaderResourceBindings());
    m_pickSrb->setBindings({QRhiShaderResourceBinding::uniformBuffer(
        0, QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage, m_pickUbuf.get())});
    m_pickSrb->create();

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
        float d = -1.0f;
        if (m_pickReadback.data.size() >= static_cast<qsizetype>(sizeof(float))) {
            std::memcpy(&d, m_pickReadback.data.constData(), sizeof(float));
        }
        m_pickDistance = d > 0.0f ? d : -1.0f;
        m_pickCompletedId = m_pickRenderedId;
    };
}

void ViewportRenderer::synchronize(QQuickRhiItem* rhiItem)
{
    auto* item = static_cast<ViewportItem*>(rhiItem);
    m_item = rhiItem;

    // Deliver a finished pick to the GUI thread (queued: never mutate item state from here).
    if (const quint64 done = m_pickCompletedId.load(); done != 0 && done == m_pickRenderedId) {
        const float distance = m_pickDistance;
        QMetaObject::invokeMethod(item, [item, done, distance] { item->applyPick(done, distance); },
                                  Qt::QueuedConnection);
        m_pickCompletedId = 0;
        m_pickAwaitingDelivery = false;
    }

    if (item->m_meshGeneration != m_meshGeneration) {
        ++m_vertexUploads; // a new mesh is uploaded in the next render()
        m_mesh = item->m_mesh;
        m_meshGeneration = item->m_meshGeneration;
        item->m_meshTakenGeneration = m_meshGeneration; // GUI thread is blocked during synchronize
    }
    m_model = item->m_modelMatrix;
    m_outOfVolume = item->m_outOfVolume;
    item->m_vertexUploads = m_vertexUploads;

    const core::OrbitCamera& cam = item->m_camera;
    const QSize px = renderTarget()->pixelSize();
    const float aspect = px.height() > 0 ? float(px.width()) / float(px.height()) : 1.0f;
    const auto [nearPlane, farPlane] = cam.clipPlanes(item->sceneBounds());
    m_view = toQt(cam.eye(), cam.target(), cam.up());
    m_proj.setToIdentity();
    m_proj.perspective(qRadiansToDegrees(cam.fovY()), aspect, nearPlane, farPlane);

    if (item->m_pickInFlight && item->m_pickId != m_pickRequestedId) {
        m_pickRequestedId = item->m_pickId;
        m_pickNdc = item->m_pickNdc;
        if (!m_pickSupported || !m_mesh) {
            // Nothing to pick against: answer immediately with "no hit".
            const quint64 id = m_pickRequestedId;
            QMetaObject::invokeMethod(item, [item, id] { item->applyPick(id, -1.0f); }, Qt::QueuedConnection);
            m_pickRenderedId = id;
        }
    }

    // A pick result is read back asynchronously and only delivered in a later synchronize().
    // Calling update() from the render thread does not schedule a new frame, so ask the item
    // (on the GUI thread) for another frame until the result has been delivered.
    const bool pickPending = m_pickAwaitingDelivery ||
                             (m_pickSupported && m_mesh && m_pickRequestedId != m_pickRenderedId);
    if (pickPending) {
        QMetaObject::invokeMethod(item, [item] { item->update(); }, Qt::QueuedConnection);
    }
}

void ViewportRenderer::render(QRhiCommandBuffer* cb)
{
    QRhiResourceUpdateBatch* rub = m_rhi->nextResourceUpdateBatch();

    if (!m_plateUploaded) {
        int fill = 0, lines = 0;
        const auto plate = buildPlateVertices(fill, lines);
        rub->uploadStaticBuffer(m_plateVbuf.get(), plate.data());
        m_plateUploaded = true;
    }

    if (m_uploadedGeneration != m_meshGeneration) {
        m_meshVbuf.reset();
        m_meshVertexCount = 0;
        if (m_mesh && !m_mesh->empty()) {
            const auto& pos = m_mesh->positions();
            const auto bytes = static_cast<quint32>(pos.size() * sizeof(float));
            m_meshVbuf.reset(m_rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, bytes));
            if (m_meshVbuf->create()) {
                rub->uploadStaticBuffer(m_meshVbuf.get(), pos.data());
                m_meshVertexCount = static_cast<quint32>(pos.size() / 3);
            } else {
                qWarning("Cannot allocate a %u byte vertex buffer for the model", bytes);
                m_meshVbuf.reset();
            }
        }
        m_uploadedGeneration = m_meshGeneration;
    }

    const QMatrix4x4 corr = m_rhi->clipSpaceCorrMatrix();
    const QMatrix4x4 vp = corr * m_proj * m_view;
    rub->updateDynamicBuffer(m_flatUbuf.get(), 0, 64, vp.constData());
    const QMatrix4x4 mvp = vp * m_model;
    const QMatrix4x4 modelView = m_view * m_model;
    rub->updateDynamicBuffer(m_meshUbuf.get(), 0, 64, mvp.constData());
    rub->updateDynamicBuffer(m_meshUbuf.get(), 64, 64, modelView.constData());
    rub->updateDynamicBuffer(m_meshUbuf.get(), 128, 16, m_outOfVolume ? kOutOfVolumeColor : kModelColor);

    const bool doPick = m_pickSupported && m_meshVbuf && m_pickRequestedId != m_pickRenderedId;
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
        const QMatrix4x4 pickMvp = corr * pick * m_proj * m_view * m_model;
        rub->updateDynamicBuffer(m_pickUbuf.get(), 0, 64, pickMvp.constData());
        rub->updateDynamicBuffer(m_pickUbuf.get(), 64, 64, modelView.constData());

        cb->beginPass(m_pickRt.get(), Qt::transparent, {1.0f, 0}, rub);
        rub = nullptr;
        cb->setGraphicsPipeline(m_pickPipeline.get());
        cb->setViewport({0, 0, 1, 1});
        cb->setShaderResources();
        const QRhiCommandBuffer::VertexInput in(m_meshVbuf.get(), 0);
        cb->setVertexInput(0, 1, &in);
        cb->draw(m_meshVertexCount);
        QRhiResourceUpdateBatch* readback = m_rhi->nextResourceUpdateBatch();
        readback->readBackTexture({m_pickTex.get()}, &m_pickReadback);
        cb->endPass(readback);
        m_pickRenderedId = m_pickRequestedId;
        m_pickAwaitingDelivery = true;
    }

    const QColor clear = QColor::fromRgbF(kBackground[0], kBackground[1], kBackground[2]);
    cb->beginPass(renderTarget(), clear, {1.0f, 0}, rub);
    const QSize px = renderTarget()->pixelSize();
    cb->setViewport({0, 0, float(px.width()), float(px.height())});

    cb->setGraphicsPipeline(m_fillPipeline.get());
    cb->setShaderResources();
    const QRhiCommandBuffer::VertexInput plateIn(m_plateVbuf.get(), 0);
    cb->setVertexInput(0, 1, &plateIn);
    cb->draw(static_cast<quint32>(m_plateFillVertices));

    cb->setGraphicsPipeline(m_linePipeline.get());
    cb->setShaderResources();
    cb->setVertexInput(0, 1, &plateIn);
    cb->draw(static_cast<quint32>(m_plateLineVertices), 1, static_cast<quint32>(m_plateFillVertices));

    if (m_meshVbuf) {
        cb->setGraphicsPipeline(m_meshPipeline.get());
        cb->setShaderResources();
        const QRhiCommandBuffer::VertexInput meshIn(m_meshVbuf.get(), 0);
        cb->setVertexInput(0, 1, &meshIn);
        cb->draw(m_meshVertexCount);
    }
    cb->endPass();

}
