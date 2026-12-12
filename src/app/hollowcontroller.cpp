#include "hollowcontroller.h"

#include "backgroundwork.h"
#include "preferences.h"
#include "printercontroller.h"
#include "resintinker/core/slicer.hpp"
#include "resintinker/core/support.hpp"
#include "resultmarkers.h"
#include "scenecontroller.h"
#include "viewportitem.h"
#include "supportcontroller.h"

#include <QJSEngine>
#include <QPointer>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <stop_token>
#include <thread>

namespace core = resintinker::core;

namespace {
HollowController* s_instance = nullptr;
const std::string kDragKey = "hole-drag";
const std::string kOffsetKey = "hole-offset";
constexpr double kCoarseMm = 0.1; // pixel and layer size of the background check

bool viewHidden(core::ViewCategory c)
{
    const Preferences* prefs = Preferences::instance();
    return prefs && prefs->view().hidden(c);
}

const core::PlacedObject* placedOf(const std::vector<core::PlacedObject>& all, core::ObjectId id)
{
    for (const auto& p : all) {
        if (p.object->id == id) {
            return &p;
        }
    }
    return nullptr;
}

core::DrainHole* findHole(core::HollowState& s, core::HoleId id)
{
    for (core::DrainHole& h : s.holes) {
        if (h.id == id) {
            return &h;
        }
    }
    return nullptr;
}
} // namespace

struct HollowController::Job
{
    std::stop_source stop;
    std::atomic<bool> done{false};
    std::vector<double> key;
    std::vector<core::AnchorFrame> frames; // model transforms the result refers to
    std::jthread thread;                   // last member: joined first on destruction
};

HollowController::HollowController(SceneController* scene, SupportController* supports,
                                   Preferences* preferences, QObject* parent)
    : QObject(parent), m_scene(scene), m_supports(supports), m_preferences(preferences)
{
    Q_ASSERT(!s_instance);
    s_instance = this;
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(kDebounceMs);
    connect(&m_debounce, &QTimer::timeout, this, &HollowController::startCheck);
    connect(m_scene, &SceneController::objectsChanged, this, &HollowController::onSceneChanged);
    connect(m_scene, &SceneController::selectionChanged, this, &HollowController::targetChanged);
    connect(this, &HollowController::selectionChanged, this, &HollowController::depthInfoChanged);
    connect(this, &HollowController::targetChanged, this, &HollowController::depthInfoChanged);
    connect(m_scene, &SceneController::objectsChanged, this, &HollowController::depthInfoChanged);
    if (PrinterController* printers = PrinterController::instance()) {
        connect(printers, &PrinterController::printerChanged, this, &HollowController::schedule);
    }
    if (m_preferences) {
        connect(m_preferences, &Preferences::viewChanged, this, &HollowController::schedule);
    }
    if (m_supports) {
        connect(m_supports, &SupportController::geometryChanged, this, &HollowController::geometryChanged);
    }
}

HollowController::~HollowController()
{
    cancelCheck();
    m_retired.clear(); // joins
    s_instance = nullptr;
}

HollowController* HollowController::instance()
{
    return s_instance;
}

HollowController* HollowController::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

void HollowController::setActive(bool active)
{
    if (active == m_active) {
        return;
    }
    m_active = active;
    if (!active) {
        endDrag(true);
        if (m_growing || m_adding) {
            m_growing = false;
            m_adding = false;
            emit toolChanged();
        }
        leave();
    } else if (m_supports) {
        (void)m_supports->placed(); // starts the BVH builds for picking
    }
    emit activeChanged();
    emit geometryChanged();
    schedule();
}

// --- target model ------------------------------------------------------------------------------------------

const core::SceneObject* HollowController::target() const
{
    const core::Scene& scene = m_scene->scene();
    if (scene.objects().size() == 1) {
        return &scene.objects().front();
    }
    const auto& sel = scene.selection();
    return sel.size() == 1 ? scene.find(sel.front()) : nullptr;
}

QString HollowController::targetName() const
{
    const core::SceneObject* o = target();
    return o ? QString::fromStdString(o->name) : QString();
}

bool HollowController::hollowEnabled() const
{
    const core::SceneObject* o = target();
    return o && o->hollowed();
}

double HollowController::wall() const
{
    const core::SceneObject* o = target();
    return o && o->hollow ? o->hollow->wall : core::HollowState{}.wall;
}

int HollowController::holeCount() const
{
    const core::SceneObject* o = target();
    return o && o->hollow ? static_cast<int>(o->hollow->holes.size()) : 0;
}

double HollowController::holeDepth() const
{
    if (m_depthEdited) {
        return m_depth;
    }
    return std::clamp(wall() + 1.0, core::HollowState::kMinDepth, core::HollowState::kMaxDepth);
}

void HollowController::setHoleDiameter(double mm)
{
    if (!std::isfinite(mm)) {
        return;
    }
    mm = std::clamp(mm, core::HollowState::kMinDiameter, core::HollowState::kMaxDiameter);
    if (mm != m_diameter) {
        m_diameter = mm;
        emit newHoleChanged();
        refreshPreview();
    }
    applyToSelected([mm](core::DrainHole& h) { h.diameter = mm; });
}

void HollowController::setHoleDepth(double mm)
{
    if (!std::isfinite(mm)) {
        return;
    }
    m_depth = std::clamp(mm, core::HollowState::kMinDepth, core::HollowState::kMaxDepth);
    m_depthEdited = true;
    emit newHoleChanged();
    refreshPreview();
    const double d = m_depth;
    applyToSelected([d](core::DrainHole& h) { h.depth = d; });
}

void HollowController::setHoleThrough(bool on)
{
    if (on != m_through) {
        m_through = on;
        emit newHoleChanged();
        refreshPreview();
    }
    applyToSelected([on](core::DrainHole& h) { h.through = on; });
}

void HollowController::setHoleOffset(double mm)
{
    if (!std::isfinite(mm)) {
        return;
    }
    mm = std::clamp(std::round(mm * 10.0) / 10.0, -core::HollowState::kMaxOffset, core::HollowState::kMaxOffset);
    if (mm != m_offset) {
        m_offset = mm;
        emit newHoleChanged();
        refreshPreview();
    }
    applyToSelected([mm](core::DrainHole& h) { h.offset = mm; });
}

void HollowController::dragOffset(double mm)
{
    if (!std::isfinite(mm)) {
        return;
    }
    mm = std::clamp(std::round(mm * 10.0) / 10.0, -core::HollowState::kMaxOffset, core::HollowState::kMaxOffset);
    if (mm != m_offset) {
        m_offset = mm;
        emit newHoleChanged();
        refreshPreview();
    }
    applyToSelected([mm](core::DrainHole& h) { h.offset = mm; }, true);
}

void HollowController::offsetDragEnded()
{
    m_scene->scene().endGesture(0, kOffsetKey);
}

void HollowController::loadActiveHole()
{
    if (m_selection.empty()) {
        return;
    }
    const auto [objId, holeId] = m_selection.back();
    const core::SceneObject* o = m_scene->scene().find(objId);
    const core::DrainHole* h = o && o->hollow ? o->hollow->find(holeId) : nullptr;
    if (!h) {
        return;
    }
    if (m_diameter == h->diameter && m_depthEdited && m_depth == h->depth && m_through == h->through &&
        m_offset == h->offset) {
        return;
    }
    m_diameter = h->diameter;
    m_depth = h->depth;
    m_depthEdited = true;
    m_through = h->through;
    m_offset = h->offset;
    emit newHoleChanged();
}

core::DrainHole HollowController::resolved(const core::SceneObject& o, const core::DrainHole& hole,
                                           const core::Mat3d& linear, bool* found) const
{
    if (found) {
        *found = true;
    }
    if (!hole.through || !o.mesh) {
        return hole;
    }
    const std::optional<double> wall =
        o.hollowed() ? std::optional<double>(o.hollow->wall) : std::nullopt;
    core::DrainHole out = hole;
    for (const DepthEntry& e : m_depthCache) {
        if (e.mesh == o.mesh.get() && e.hole == hole && e.linear == linear && e.wall == wall) {
            out.depth = e.depth.depth;
            if (found) {
                *found = e.depth.found;
            }
            return out;
        }
    }
    core::BvhCache& bvhs = m_supports->bvhs();
    if (!bvhs.ready(o.mesh.get())) {
        return hole; // still building: the Manual depth until it is ready
    }
    const core::HoleDepth d = core::resolveHoleDepth(hole, *bvhs.get(o.mesh), linear, wall);
    if (m_depthCache.size() >= 256) {
        m_depthCache.clear();
    }
    m_depthCache.push_back({o.mesh.get(), hole, linear, wall, d});
    out.depth = d.depth;
    if (found) {
        *found = d.found;
    }
    return out;
}

QString HollowController::activeDepth() const
{
    if (m_selection.empty()) {
        return {};
    }
    const auto [objId, holeId] = m_selection.back();
    const core::SceneObject* o = m_scene->scene().find(objId);
    const core::DrainHole* h = o && o->hollow ? o->hollow->find(holeId) : nullptr;
    if (!h) {
        return {};
    }
    auto length = [](double mm, int decimals) { return Preferences::lengthText(mm, decimals); };
    if (!h->through) {
        return tr("Manual: %1").arg(length(h->depth, 1));
    }
    bool found = true;
    const core::DrainHole r = resolved(*o, *h, m_scene->worldTransform(*o).linear, &found);
    return found ? tr("Through: %1").arg(length(r.depth, 1))
                 : tr("Through: no inner surface within %1").arg(length(core::HollowState::kMaxDepth, 0));
}

void HollowController::edit(core::ObjectId id, core::HollowState state, const std::string& key, bool gesture)
{
    if (m_scene->scene().setHollow(id, std::make_shared<const core::HollowState>(std::move(state)), key,
                                   gesture)) {
        m_scene->supportsEdited();
    }
}

void HollowController::setHollowEnabled(bool on)
{
    const core::SceneObject* o = target();
    if (!o) {
        return;
    }
    core::HollowState s = o->hollow ? *o->hollow : core::HollowState{};
    s.enabled = on;
    edit(o->id, std::move(s));
}

void HollowController::setWall(double mm)
{
    const core::SceneObject* o = target();
    if (!o || !std::isfinite(mm)) {
        return;
    }
    core::HollowState s = o->hollow ? *o->hollow : core::HollowState{};
    s.wall =
        std::clamp(std::round(mm * 10.0) / 10.0, core::HollowState::kMinWall, core::HollowState::kMaxWall);
    edit(o->id, std::move(s));
    if (!m_depthEdited) {
        emit newHoleChanged();
    }
}

core::InfillSettings HollowController::infill() const
{
    const core::SceneObject* o = target();
    return o && o->hollow ? o->hollow->infill : core::InfillSettings{};
}

double HollowController::infillShare() const
{
    return core::infillFillShare(infill());
}

void HollowController::editInfill(const std::function<void(core::InfillSettings&)>& change)
{
    const core::SceneObject* o = target();
    if (!o) {
        return;
    }
    core::HollowState s = o->hollow ? *o->hollow : core::HollowState{};
    change(s.infill);
    // Struts stay thinner than half the cell (0.1 mm steps).
    using F = core::InfillSettings;
    s.infill.cellMm = std::clamp(std::round(s.infill.cellMm * 2.0) / 2.0, F::kMinCell, F::kMaxCell);
    const double maxStrut = std::min(F::kMaxStrut, std::floor((s.infill.cellMm * 0.5 - 0.05) * 10.0) / 10.0);
    s.infill.strutMm = std::clamp(std::round(s.infill.strutMm * 10.0) / 10.0, F::kMinStrut, maxStrut);
    if (o->hollow && s.infill == o->hollow->infill) {
        emit targetChanged(); // let the fields snap back to the stored value
        return;
    }
    edit(o->id, std::move(s));
}

void HollowController::setInfillEnabled(bool on)
{
    editInfill([on](core::InfillSettings& f) { f.enabled = on; });
}

void HollowController::setInfillCell(double mm)
{
    if (std::isfinite(mm)) {
        editInfill([mm](core::InfillSettings& f) { f.cellMm = mm; });
    }
}

void HollowController::setInfillStrut(double mm)
{
    if (std::isfinite(mm)) {
        editInfill([mm](core::InfillSettings& f) { f.strutMm = mm; });
    }
}

void HollowController::setInfillBraces(bool on)
{
    editInfill([on](core::InfillSettings& f) { f.braces = on; });
}

// --- selection ---------------------------------------------------------------------------------------------

void HollowController::setMessage(const QString& text)
{
    if (text != m_message) {
        m_message = text;
        emit messageChanged();
    }
}

void HollowController::setSelection(std::vector<HoleRef> s)
{
    const bool hadChannel = m_channel.has_value();
    m_channel.reset();
    if (s == m_selection && !hadChannel) {
        return;
    }
    m_selection = std::move(s);
    loadActiveHole();
    emit selectionChanged();
    emit geometryChanged();
}

void HollowController::clearSelection()
{
    setSelection({});
}

void HollowController::onSceneChanged()
{
    const core::Scene& scene = m_scene->scene();
    auto sel = m_selection;
    std::erase_if(sel, [&](const HoleRef& r) {
        const core::SceneObject* o = scene.find(r.first);
        return !o || !o->hollow || !o->hollow->find(r.second);
    });
    const auto channel = m_channel;
    setSelection(std::move(sel));
    loadActiveHole(); // undo/redo: the panel follows the active hole
    if (channel) {
        const core::SceneObject* o = scene.find(channel->object);
        const core::DrainHole* h = o && o->hollow ? o->hollow->find(channel->hole) : nullptr;
        if (h && channel->channel < int(h->channels.size())) {
            m_channel = channel;
        } else {
            emit selectionChanged();
        }
    }
    emit targetChanged();
    emit geometryChanged();
    schedule();
}

void HollowController::cancel()
{
    if (m_drag) {
        endDrag(true);
    } else if (m_growing) {
        stopGrow();
    } else if (m_adding) {
        setAdding(false);
    } else {
        clearSelection();
    }
}

int HollowController::deleteSelected()
{
    core::Scene& scene = m_scene->scene();
    if (m_channel) {
        const core::SceneObject* o = scene.find(m_channel->object);
        if (o && o->hollow) {
            core::HollowState s = *o->hollow;
            core::DrainHole* h = findHole(s, m_channel->hole);
            if (h && m_channel->channel < int(h->channels.size())) {
                h->channels.erase(h->channels.begin() + m_channel->channel);
                m_channel.reset();
                edit(o->id, std::move(s));
                emit selectionChanged();
                return 1;
            }
        }
        return 0;
    }
    int removed = 0;
    // One undo step per model (a selection usually lives on one model).
    std::vector<core::ObjectId> objects;
    for (const auto& [obj, hole] : m_selection) {
        if (std::find(objects.begin(), objects.end(), obj) == objects.end()) {
            objects.push_back(obj);
        }
    }
    for (core::ObjectId id : objects) {
        const core::SceneObject* o = scene.find(id);
        if (!o || !o->hollow) {
            continue;
        }
        core::HollowState s = *o->hollow;
        const auto before = s.holes.size();
        std::erase_if(s.holes, [&](const core::DrainHole& h) {
            return std::find(m_selection.begin(), m_selection.end(), HoleRef{id, h.id}) != m_selection.end();
        });
        removed += static_cast<int>(before - s.holes.size());
        edit(id, std::move(s));
    }
    setSelection({});
    return removed;
}

int HollowController::applyToSelected(const std::function<void(core::DrainHole&)>& change, bool gesture)
{
    core::Scene& scene = m_scene->scene();
    int changed = 0;
    std::vector<core::ObjectId> objects;
    for (const auto& [obj, hole] : m_selection) {
        if (std::find(objects.begin(), objects.end(), obj) == objects.end()) {
            objects.push_back(obj);
        }
    }
    for (core::ObjectId id : objects) {
        const core::SceneObject* o = scene.find(id);
        if (!o || !o->hollow) {
            continue;
        }
        core::HollowState s = *o->hollow;
        int here = 0;
        for (core::DrainHole& h : s.holes) {
            if (std::find(m_selection.begin(), m_selection.end(), HoleRef{id, h.id}) == m_selection.end()) {
                continue;
            }
            const core::DrainHole before = h;
            change(h);
            if (!(h == before)) {
                ++here;
            }
        }
        if (here > 0) {
            edit(id, std::move(s), gesture ? kOffsetKey : std::string{}, gesture);
            changed += here;
        }
    }
    if (changed > 0 && !gesture) {
        // A Through hole that found nothing: say so.
        setMessage(activeDepth().contains(QStringLiteral("no inner surface"))
                       ? tr("No inner surface within %1: the hole is %1 deep")
                             .arg(Preferences::lengthText(core::HollowState::kMaxDepth, 0))
                       : QString());
    }
    return changed;
}

// --- E: channels -------------------------------------------------------------------------------------------

void HollowController::startGrow()
{
    if (m_selection.empty()) {
        setMessage(tr("Select a drain hole first, then press E to add channels to it"));
        return;
    }
    if (!m_growing) {
        m_growing = true;
        emit toolChanged();
    }
    setMessage(tr("Click the model where the channel should come out (Esc stops)"));
    refreshPreview();
}

void HollowController::setAdding(bool on)
{
    if (on == m_adding) {
        return;
    }
    m_adding = on;
    emit toolChanged();
    setMessage({});
    refreshPreview();
}

void HollowController::stopGrow()
{
    if (m_growing) {
        m_growing = false;
        emit toolChanged();
    }
    setMessage({});
    refreshPreview();
}

// --- picking and viewport input ----------------------------------------------------------------------------

std::optional<HollowController::Pick> HollowController::pickHole(core::Vec3d origin, core::Vec3d dir) const
{
    std::optional<Pick> best;
    if (viewHidden(core::ViewCategory::Holes)) {
        return best;
    }
    for (const core::SceneObject& o : m_scene->scene().objects()) {
        if (!o.hollow || o.hollow->holes.empty()) {
            continue;
        }
        const core::WorldTransform w = m_scene->worldTransform(o);
        for (const core::DrainHole& h : o.hollow->holes) {
            const auto cyl = core::holeCylinders(resolved(o, h, w.linear), w.linear, w.translation);
            for (std::size_t k = 0; k < cyl.size(); ++k) {
                const auto t =
                    core::rayCapsule(cyl[k].a, cyl[k].b, std::max(cyl[k].radius, 0.6), origin, dir);
                const auto clip = ViewportItem::viewClip();
                if (t && (!best || *t < best->t) && (!clip || clip->contains((origin + dir * *t).z))) {
                    best = Pick{o.id, h.id, static_cast<int>(k) - 1, *t};
                }
            }
        }
    }
    return best;
}

void HollowController::click(core::Vec3d origin, core::Vec3d dir, bool ctrl)
{
    struct Refresh // the preview under the cursor follows the new state
    {
        HollowController* self;
        ~Refresh() { self->refreshPreview(); }
    } refresh{this};
    dir = core::normalize(dir);
    const auto all = m_supports ? m_supports->placed() : std::nullopt;
    if (!all) {
        setMessage(tr("Preparing the models…"));
        emit holeAdded(false);
        return;
    }
    const auto hole = pickHole(origin, dir);
    const auto surface =
        viewHidden(core::ViewCategory::Models) ? std::nullopt : core::castRay(*all, origin, dir, ViewportItem::viewClip());
    core::Scene& scene = m_scene->scene();
    if (m_growing && !ctrl) {
        if (!surface || m_selection.empty()) {
            return;
        }
        const auto [objId, holeId] = m_selection.back();
        const core::SceneObject& obj = *(*all)[surface->objectIndex].object;
        if (obj.id != objId || !obj.hollow) {
            setMessage(tr("A channel must end on the same model as its hole"));
            return;
        }
        core::HollowState s = *obj.hollow;
        if (core::DrainHole* h = findHole(s, holeId)) {
            h->channels.push_back(surface->local);
            edit(obj.id, std::move(s));
            setMessage(tr("Channel added. Click again for another one (Esc stops)"));
        }
        return;
    }
    const bool holeFirst = hole && (!surface || hole->t <= surface->t + 1.0);
    if (ctrl) {
        if (hole) {
            auto sel = m_selection;
            const HoleRef key{hole->object, hole->hole};
            if (const auto it = std::find(sel.begin(), sel.end(), key); it != sel.end()) {
                sel.erase(it);
            } else {
                sel.push_back(key);
            }
            setSelection(std::move(sel));
        }
        return;
    }
    if (holeFirst) {
        setSelection({{hole->object, hole->hole}});
        if (hole->channel >= 0) {
            m_channel = ChannelRef{hole->object, hole->hole, hole->channel};
            setMessage(tr("Channel selected: X removes it"));
            emit selectionChanged();
        } else {
            setMessage({});
        }
        return;
    }
    if (!surface) {
        clearSelection();
        if (!m_adding) {
            m_scene->clearSelection();
        }
        return;
    }
    const core::SceneObject& obj = *(*all)[surface->objectIndex].object;
    if (!m_adding) { // Select tool: the model only
        clearSelection();
        setMessage({});
        m_scene->selectObject(obj.id, Qt::NoModifier);
        return;
    }
    core::HollowState s = obj.hollow ? *obj.hollow : core::HollowState{};
    core::DrainHole h;
    h.id = s.nextId++;
    h.at = surface->local;
    h.diameter = m_diameter;
    h.depth = holeDepth();
    h.through = m_through;
    h.offset = m_offset;
    s.holes.push_back(h);
    scene.select(obj.id);
    edit(obj.id, std::move(s));
    setSelection({{obj.id, h.id}});
    bool found = true;
    if (const core::SceneObject* placed = scene.find(obj.id)) {
        resolved(*placed, h, m_scene->worldTransform(*placed).linear, &found);
    }
    setMessage(found ? QString()
                     : tr("No inner surface within %1: the hole is %1 deep")
                           .arg(Preferences::lengthText(core::HollowState::kMaxDepth, 0)));
    emit holeAdded(true);
}

bool HollowController::beginDrag(core::Vec3d origin, core::Vec3d dir)
{
    if (!m_active || m_growing || m_selection.empty()) {
        return false;
    }
    const auto hole = pickHole(origin, core::normalize(dir));
    if (!hole || hole->channel >= 0 ||
        std::find(m_selection.begin(), m_selection.end(), HoleRef{hole->object, hole->hole}) ==
            m_selection.end()) {
        return false;
    }
    m_drag = Drag{hole->object, hole->hole, false, {}, {}};
    return true;
}

std::vector<HollowController::Handle> HollowController::handles() const
{
    std::vector<Handle> out;
    if (!m_active) {
        return out;
    }
    for (std::size_t k = 0; k < m_selection.size(); ++k) {
        const core::SceneObject* o = m_scene->scene().find(m_selection[k].first);
        const core::DrainHole* h = o && o->hollow ? o->hollow->find(m_selection[k].second) : nullptr;
        if (!h) {
            continue;
        }
        const core::WorldTransform w = m_scene->worldTransform(*o);
        const bool rotating = m_drag && m_drag->rotate && m_drag->object == o->id && m_drag->hole == h->id;
        out.push_back({core::holeHandle(*h, w.linear, w.translation), rotating || k + 1 == m_selection.size(),
                       m_selection[k]});
    }
    return out;
}

bool HollowController::beginRotate(int handle, core::Vec3d dir)
{
    const auto hs = handles();
    if (handle < 0 || handle >= int(hs.size()) || m_growing) {
        return false;
    }
    m_drag = Drag{hs[std::size_t(handle)].hole.first, hs[std::size_t(handle)].hole.second, true,
                  hs[std::size_t(handle)].world, core::normalize(dir)};
    emit geometryChanged();
    return true;
}

int HollowController::resetDirection()
{
    int changed = 0;
    for (const auto& [id, holeId] : m_selection) {
        const core::SceneObject* o = m_scene->scene().find(id);
        if (!o || !o->hollow) {
            continue;
        }
        core::HollowState s = *o->hollow;
        core::DrainHole* h = findHole(s, holeId);
        if (h && h->axis) {
            h->axis.reset();
            ++changed;
            edit(id, std::move(s));
        }
    }
    return changed;
}

void HollowController::drag(core::Vec3d origin, core::Vec3d dir)
{
    if (!m_drag) {
        return;
    }
    const auto all = m_supports ? m_supports->placed() : std::nullopt;
    const core::PlacedObject* owner = all ? placedOf(*all, m_drag->object) : nullptr;
    if (!owner || !owner->object->hollow) {
        return;
    }
    dir = core::normalize(dir);
    core::HollowState s = *owner->object->hollow;
    core::DrainHole* h = findHole(s, m_drag->hole);
    if (!h) {
        return;
    }
    if (m_drag->rotate) {
        // The handle follows the cursor on the plane through its start position facing the view; the hole
        // turns about its contact point toward it, at most kMaxTiltDeg from the surface normal.
        const double denom = core::dot(dir, m_drag->planeNormal);
        if (std::abs(denom) < 1e-9) {
            return;
        }
        const double t = core::dot(m_drag->planePoint - origin, m_drag->planeNormal) / denom;
        if (t <= 0) {
            return;
        }
        const core::Vec3d p = origin + dir * t;
        core::Vec3d contact, axis;
        h->axis.reset();
        holeFrame(*h, owner->linear, owner->translation, contact, axis); // axis = surface normal
        if (core::length(p - contact) < 1e-6) {
            return;
        }
        const core::Vec3d world = core::clampTilt(p - contact, axis, core::HollowState::kMaxTiltDeg);
        h->axis = core::normalize(owner->linear.inverse() * world);
        edit(m_drag->object, std::move(s), kDragKey, true);
        return;
    }
    // Of all surface points under the cursor, the one nearest to the hole's current position: a hole on the
    // bottom or on the far side keeps sliding there even when the ray enters the model elsewhere first.
    std::optional<core::SurfaceHit> hit;
    const core::Vec3d current = owner->linear * h->at.point + owner->translation;
    double bestDist = 0;
    core::Vec3d o = origin;
    for (int k = 0; k < 16; ++k) {
        const auto next = core::castRay({*owner}, o, dir, ViewportItem::viewClip());
        if (!next) {
            break;
        }
        const double d = core::length(next->world - current);
        if (!hit || d < bestDist) {
            hit = next;
            bestDist = d;
        }
        o = next->world + dir * 1e-3;
    }
    if (!hit) {
        return; // off the model: keep the last position
    }
    h->at = hit->local;
    if (h->axis) { // a tilted hole keeps its direction where the new surface allows it
        h->axis = core::clampTilt(*h->axis, core::normalize(h->at.normal), core::HollowState::kMaxTiltDeg);
    }
    edit(m_drag->object, std::move(s), kDragKey, true);
}

void HollowController::endDrag(bool cancel)
{
    if (!m_drag) {
        return;
    }
    m_drag.reset();
    emit geometryChanged();
    if (cancel) {
        m_scene->scene().cancelGesture(0, kDragKey);
    } else {
        m_scene->scene().endGesture(0, kDragKey);
    }
    m_scene->supportsEdited();
}

// --- hover preview -----------------------------------------------------------------------------------------

std::optional<core::HoleCylinder> HollowController::previewFor(core::Vec3d origin, core::Vec3d dir,
                                                               core::ObjectId& owner) const
{
    owner = 0;
    if (!m_active || m_drag || (!m_adding && !m_growing)) {
        return std::nullopt;
    }
    const auto all = m_supports ? m_supports->placed() : std::nullopt;
    if (!all) {
        return std::nullopt;
    }
    dir = core::normalize(dir);
    std::optional<core::SurfaceHit> surface;
    if (!viewHidden(core::ViewCategory::Models)) {
        surface = core::castRay(*all, origin, dir, ViewportItem::viewClip());
    }
    // Plain copies: GCC 13 reports the optional's members as maybe uninitialized otherwise.
    const core::ObjectId hitObject = surface ? (*all)[surface->objectIndex].object->id : core::ObjectId{0};
    if (m_growing) {
        if (m_selection.empty()) {
            return std::nullopt;
        }
        const auto [objId, holeId] = m_selection.back();
        const core::SceneObject* obj = m_scene->scene().find(objId);
        const core::DrainHole* hole = obj && obj->hollow ? obj->hollow->find(holeId) : nullptr;
        if (!hole) {
            return std::nullopt;
        }
        const core::WorldTransform w = m_scene->worldTransform(*obj);
        owner = objId;
        if (surface && hitObject == objId) {
            core::DrainHole h = *hole;
            h.channels = {surface->local};
            return core::holeCylinders(h, w.linear, w.translation).back();
        }
        // Off the model: a short channel from the mouth toward the closest point of the view ray.
        core::Vec3d contact, axis;
        core::holeFrame(*hole, w.linear, w.translation, contact, axis);
        const core::Vec3d p = origin + dir * std::max(0.0, core::dot(contact - origin, dir));
        const core::Vec3d d = p - contact;
        if (core::length(d) < 1e-6) {
            return std::nullopt;
        }
        return core::HoleCylinder{contact + core::normalize(d) * 20.0, contact, hole->diameter * 0.5};
    }
    if (!surface) {
        return std::nullopt;
    }
    if (const auto hole = pickHole(origin, dir); hole && hole->t <= surface->t + 1.0) {
        return std::nullopt; // a click would select that hole
    }
    const core::SceneObject* hit = m_scene->scene().find(hitObject);
    if (!hit) {
        return std::nullopt;
    }
    const core::SceneObject& obj = *hit;
    core::DrainHole h;
    h.at = surface->local;
    h.diameter = m_diameter;
    h.depth = holeDepth();
    h.through = m_through;
    h.offset = m_offset;
    const core::WorldTransform w = m_scene->worldTransform(obj);
    owner = obj.id;
    return core::holeCylinders(resolved(obj, h, w.linear), w.linear, w.translation).front();
}

void HollowController::setPreview(std::optional<core::HoleCylinder> c, core::ObjectId owner)
{
    const auto same = [](const core::HoleCylinder& x, const core::HoleCylinder& y) {
        return x.a == y.a && x.b == y.b && x.radius == y.radius;
    };
    if (c.has_value() == m_previewCylinder.has_value() && (!c || same(*c, *m_previewCylinder))) {
        return;
    }
    m_previewCylinder = c;
    m_previewOwner = owner;
    m_previewMesh =
        c ? std::make_shared<const core::Mesh>(core::buildCylinders(
                std::vector<std::tuple<core::Vec3d, core::Vec3d, double>>{{c->a, c->b, c->radius}}))
          : nullptr;
    emit geometryChanged();
}

void HollowController::hover(core::Vec3d origin, core::Vec3d dir)
{
    m_hoverRay = {origin, dir};
    core::ObjectId owner = 0;
    auto c = previewFor(origin, dir, owner);
    setPreview(std::move(c), owner);
}

void HollowController::leave()
{
    m_hoverRay.reset();
    setPreview(std::nullopt, 0);
}

void HollowController::refreshPreview()
{
    if (m_hoverRay) {
        hover(m_hoverRay->first, m_hoverRay->second);
    } else {
        setPreview(std::nullopt, 0);
    }
}

// --- display -----------------------------------------------------------------------------------------------

std::vector<HollowController::DisplayItem> HollowController::displayItems()
{
    std::vector<DisplayItem> out;
    std::unordered_map<core::ObjectId, Cache> next;
    for (const core::SceneObject& o : m_scene->scene().objects()) {
        if (!o.hollow || o.hollow->holes.empty()) {
            continue;
        }
        const core::WorldTransform w = m_scene->worldTransform(o);
        std::vector<core::HoleId> sel;
        for (const auto& [obj, hole] : m_selection) {
            if (obj == o.id) {
                sel.push_back(hole);
            }
        }
        const core::HoleId active = !m_selection.empty() && m_selection.back().first == o.id && m_active
                                        ? m_selection.back().second
                                        : 0;
        if (!m_active) {
            sel.clear();
        }
        Cache c;
        if (auto it = m_display.find(o.id); it != m_display.end() && it->second.state == o.hollow.get() &&
                                            it->second.linear == w.linear &&
                                            it->second.translation == w.translation &&
                                            it->second.selected == sel && it->second.active == active &&
                                            !(it->second.pending && m_supports->bvhs().ready(o.mesh.get()))) {
            c = it->second;
        } else {
            c.state = o.hollow.get();
            c.linear = w.linear;
            c.translation = w.translation;
            c.selected = sel;
            c.active = active;
            c.pending = !m_supports->bvhs().ready(o.mesh.get()) &&
                        std::any_of(o.hollow->holes.begin(), o.hollow->holes.end(),
                                    [](const core::DrainHole& h) { return h.through; });
            std::vector<std::tuple<core::Vec3d, core::Vec3d, double>> normal, selected, act;
            for (const core::DrainHole& h : o.hollow->holes) {
                auto& to = h.id == active                                         ? act
                           : std::find(sel.begin(), sel.end(), h.id) != sel.end() ? selected
                                                                                  : normal;
                for (const core::HoleCylinder& cyl :
                     core::holeCylinders(resolved(o, h, w.linear), w.linear, w.translation)) {
                    to.emplace_back(cyl.a, cyl.b, cyl.radius);
                }
                if (&to != &normal) { // selected: the tail to the rotation handle
                    core::Vec3d contact, axis;
                    core::holeFrame(h, w.linear, w.translation, contact, axis);
                    to.emplace_back(contact + axis * core::HollowState::kOutside,
                                    core::holeHandle(h, w.linear, w.translation), 0.2);
                }
            }
            auto mesh = [](const auto& list) {
                return list.empty() ? nullptr
                                    : std::make_shared<const core::Mesh>(core::buildCylinders(list));
            };
            c.normal = mesh(normal);
            c.selectedMesh = mesh(selected);
            c.activeMesh = mesh(act);
        }
        if (c.normal) {
            out.push_back({o.id, c.normal, DisplayItem::Normal});
        }
        if (c.selectedMesh) {
            out.push_back({o.id, c.selectedMesh, DisplayItem::Selected});
        }
        if (c.activeMesh) {
            out.push_back({o.id, c.activeMesh, DisplayItem::Active});
        }
        next.emplace(o.id, std::move(c));
    }
    m_display = std::move(next);
    if (m_previewMesh) {
        out.push_back({m_previewOwner, m_previewMesh, DisplayItem::Preview});
    }
    return out;
}

// --- trapped resin check -----------------------------------------------------------------------------------

bool HollowController::checkEnabled() const
{
    return m_active && m_preferences && m_preferences->view().trapped;
}

QVariantList HollowController::trappedList() const
{
    QVariantList out;
    for (const core::TrappedCavity& t : m_trapped) {
        const core::SceneObject* o = m_scene->scene().find(t.object);
        out.push_back(QVariantMap{{QStringLiteral("name"), o ? QString::fromStdString(o->name) : QString()},
                                  {QStringLiteral("volume"), t.volumeMm3},
                                  {QStringLiteral("x"), t.center.x},
                                  {QStringLiteral("y"), t.center.y},
                                  {QStringLiteral("z"), t.center.z}});
    }
    return out;
}

void HollowController::focusTrapped(int index)
{
    if (index < 0 || index >= int(m_trapped.size())) {
        return;
    }
    core::Vec3d c = m_trapped[std::size_t(index)].center;
    if (std::size_t(index) < m_trappedAnchors.size()) {
        const auto pos = anchoredPositions(*m_scene, {m_trappedAnchors[std::size_t(index)]});
        if (!pos.empty()) {
            c = pos[0]; // where the cavity is now (a stale result follows its model)
        }
    }
    emit focusRequested(QVector3D(float(c.x), float(c.y), float(c.z)));
}

std::vector<core::Vec3d> HollowController::markerPositions() const
{
    return anchoredPositions(*m_scene, m_trappedAnchors,
                             [](const core::SceneObject& o) { return o.hollowed(); });
}

std::vector<double> HollowController::checkKey() const
{
    std::vector<double> k;
    for (const core::SceneObject& o : m_scene->scene().objects()) {
        if (!o.hollowed()) {
            continue;
        }
        const core::WorldTransform w = m_scene->worldTransform(o);
        k.push_back(double(reinterpret_cast<std::uintptr_t>(o.mesh.get())));
        k.push_back(double(reinterpret_cast<std::uintptr_t>(o.hollow.get())));
        for (const auto& row : w.linear.m) {
            k.insert(k.end(), row.begin(), row.end());
        }
        k.insert(k.end(), {w.translation.x, w.translation.y, w.translation.z});
    }
    if (PrinterController* printers = PrinterController::instance()) {
        const core::PrinterProfile& p = printers->current();
        k.insert(k.end(), {p.screenWidthMm, p.screenDepthMm});
    }
    return k;
}

void HollowController::schedule()
{
    if (!checkEnabled()) {
        cancelCheck();
        m_debounce.stop();
        if (m_checked || !m_trapped.empty()) {
            m_checked = false;
            m_trapped.clear();
            m_trappedAnchors.clear();
        }
        emit trappedChanged();
        return;
    }
    if (!m_job && m_checked && checkKey() == m_resultKey) {
        if (m_debounce.isActive()) {
            m_debounce.stop();
            emit trappedChanged();
        }
        return;
    }
    cancelCheck();
    m_checked = false;
    m_debounce.start();
    emit trappedChanged();
}

void HollowController::checkNow()
{
    m_debounce.stop();
    startCheck();
}

void HollowController::startCheck()
{
    std::erase_if(m_retired, [](const std::shared_ptr<Job>& j) { return j->done.load(); });
    cancelCheck();
    if (!checkEnabled()) {
        emit trappedChanged();
        return;
    }
    PrinterController* printers = PrinterController::instance();
    core::SliceInput input = core::SliceInput::forPrinter(printers->current(), kCoarseMm, 1);
    input.resolutionX = std::max(1, int(std::lround(input.screenWidthMm / kCoarseMm)));
    input.resolutionY = std::max(1, int(std::lround(input.screenDepthMm / kCoarseMm)));
    input.cavityCellMm = kCoarseMm;
    input.bvhs = &m_supports->bvhs();
    for (const core::SceneObject& o : m_scene->scene().objects()) {
        if (o.hollowed()) {
            const core::WorldTransform w = m_scene->worldTransform(o);
            input.objects.emplace_back(o.mesh, w.linear, w.translation,
                                       core::makeSliceHollow(o.hollow.get(), w.linear, w.translation), o.id);
        }
    }
    auto job = std::make_shared<Job>();
    job->key = checkKey();
    job->frames = anchorFrames(*m_scene);
    if (input.objects.empty()) {
        m_resultKey = job->key;
        m_trapped.clear();
        m_trappedAnchors.clear();
        m_checked = true;
        emit trappedChanged();
        emit checkFinished();
        return;
    }
    m_job = job;
    QPointer<HollowController> self(this);
    Job* raw = job.get();
    job->thread = std::jthread([raw, input = std::move(input), self] {
        const auto t0 = std::chrono::steady_clock::now();
        const std::stop_token stop = raw->stop.get_token();
        auto result = core::slice(input, nullptr, stop, backgroundThreads());
        raw->done = true;
        if (!result || stop.stop_requested() || !self) {
            return;
        }
        qInfo("trapped resin: %zu closed cavities (%.0f ms)", result->trapped.size(),
              std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
        QMetaObject::invokeMethod(
            self.data(),
            [self, raw, trapped = std::move(result->trapped)]() mutable {
                if (self) {
                    self->finishCheck(raw, std::move(trapped));
                }
            },
            Qt::QueuedConnection);
    });
    emit trappedChanged();
}

void HollowController::finishCheck(Job* job, std::vector<core::TrappedCavity> trapped)
{
    if (!m_job || m_job.get() != job) {
        std::erase_if(m_retired, [](const std::shared_ptr<Job>& j) { return j->done.load(); });
        return; // superseded
    }
    m_resultKey = job->key;
    m_retired.push_back(std::move(m_job));
    m_job.reset();
    m_trapped = std::move(trapped);
    m_trappedAnchors.clear();
    for (const core::TrappedCavity& t : m_trapped) {
        m_trappedAnchors.push_back(core::anchorMarker(t.center, job->frames, t.object));
    }
    m_checked = true;
    emit trappedChanged();
    emit checkFinished();
    std::erase_if(m_retired, [](const std::shared_ptr<Job>& j) { return j->done.load(); });
    if (checkKey() != m_resultKey) {
        schedule();
    }
}

void HollowController::cancelCheck()
{
    if (!m_job) {
        return;
    }
    m_job->stop.request_stop();
    m_retired.push_back(std::move(m_job));
    m_job.reset();
}
