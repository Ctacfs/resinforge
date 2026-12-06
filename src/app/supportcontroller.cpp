#include "supportcontroller.h"

#include "preferences.h"
#include "scenecontroller.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QPointer>
#include <QSaveFile>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <bit>
#include <functional>

namespace core = resinforge::core;
using resinforge::settings::SupportProfileStore;

namespace {
SupportController* s_instance = nullptr;

QString localPath(const QUrl& url)
{
    return url.isLocalFile() ? url.toLocalFile() : url.toString();
}

QVariantMap result(bool ok, const QString& error = {})
{
    return {{QStringLiteral("ok"), ok}, {QStringLiteral("error"), error}};
}

void hashCombine(std::size_t& seed, std::size_t v)
{
    seed ^= v + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2);
}
void hashDouble(std::size_t& seed, double d)
{
    hashCombine(seed, std::hash<std::uint64_t>{}(std::bit_cast<std::uint64_t>(d)));
}
} // namespace

SupportController::SupportController(const QString& profileDirectory, SceneController* scene, QObject* parent)
    : QObject(parent), m_scene(scene), m_store(profileDirectory)
{
    Q_ASSERT(!s_instance);
    s_instance = this;
    loadProfile(SupportProfileStore::defaultId());
    connect(m_scene, &SceneController::objectsChanged, this, &SupportController::onSceneChanged);
}

SupportController::~SupportController()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
    // Background BVH builds finish on their own (they only touch m_bvhs through a shared reference below).
    QThreadPool::globalInstance()->waitForDone();
}

SupportController* SupportController::instance()
{
    return s_instance;
}

SupportController* SupportController::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

void SupportController::setActive(bool active)
{
    if (active == m_active) {
        return;
    }
    m_active = active;
    if (!active) {
        m_pending.reset();
        m_ghost.reset();
        emit toolChanged();
    } else {
        prepare();
    }
    emit activeChanged();
    emit geometryChanged();
}

void SupportController::setTool(const QString& tool)
{
    const bool edit = tool == QLatin1String("edit");
    if (edit != m_editTool) {
        m_editTool = edit;
        m_pending.reset();
        m_ghost.reset();
        emit toolChanged();
        emit geometryChanged();
    }
}

QString SupportController::kind() const
{
    return m_bridge ? QStringLiteral("bridge") : QStringLiteral("column");
}

void SupportController::setKind(const QString& kind)
{
    const bool bridge = kind == QLatin1String("bridge");
    if (bridge != m_bridge) {
        m_bridge = bridge;
        m_pending.reset();
        emit toolChanged();
        emit geometryChanged();
    }
}

void SupportController::setModelOnly(bool on)
{
    if (on != m_modelOnly) {
        m_modelOnly = on;
        emit toolChanged();
    }
}

int SupportController::supportCount() const
{
    int n = 0;
    for (const auto& o : m_scene->scene().objects()) {
        n += o.supports ? static_cast<int>(o.supports->supports.size()) : 0;
    }
    return n;
}

int SupportController::changedModels() const
{
    int n = 0;
    for (const auto& o : m_scene->scene().objects()) {
        n += o.supports && o.supports->changedAfterSupports && !o.supports->supports.empty() ? 1 : 0;
    }
    return n;
}

void SupportController::setMessage(const QString& text)
{
    if (text != m_message) {
        m_message = text;
        emit messageChanged();
    }
}

void SupportController::setSelection(std::vector<std::pair<core::ObjectId, core::SupportId>> s)
{
    if (s != m_selection) {
        m_selection = std::move(s);
        emit selectionChanged();
        emit geometryChanged();
    }
}

void SupportController::cancel()
{
    if (m_tipDrag) {
        endTipDrag(true);
        return;
    }
    if (m_move) {
        cancelMove();
        return;
    }
    if (m_pending) {
        m_pending.reset();
        emit toolChanged();
        emit geometryChanged();
        return;
    }
    clearSelection();
}

void SupportController::clearSelection()
{
    setSelection({});
}

int SupportController::deleteSelected()
{
    if (m_selection.empty()) {
        return 0;
    }
    const auto n = m_scene->scene().removeSupports(m_selection);
    m_selection.clear();
    emit selectionChanged();
    m_scene->supportsEdited();
    return static_cast<int>(n);
}

void SupportController::clearSupports()
{
    std::vector<core::ObjectId> ids = m_scene->scene().selection();
    if (ids.empty()) {
        for (const auto& o : m_scene->scene().objects()) {
            ids.push_back(o.id);
        }
    }
    m_scene->scene().clearSupports(ids);
    m_scene->supportsEdited();
}

void SupportController::onSceneChanged()
{
    const auto& scene = m_scene->scene();
    auto sel = m_selection;
    std::erase_if(sel, [&](const auto& p) {
        const core::SceneObject* o = scene.find(p.first);
        return !o || !o->supports || !o->supports->find(p.second);
    });
    setSelection(std::move(sel));
    if (m_pending && !scene.find(m_pending->object)) {
        m_pending.reset();
        emit toolChanged();
    }
    emit countsChanged();
    emit plateChanged();
}

// --- geometry ------------------------------------------------------------------------------------------

std::size_t SupportController::othersKey() const
{
    std::size_t seed = 0;
    for (const auto& o : m_scene->scene().objects()) {
        hashCombine(seed, std::hash<const void*>{}(o.mesh.get()));
        const core::Placement& p = o.placement;
        for (const auto& row : p.base.m) {
            for (double v : row) {
                hashDouble(seed, v);
            }
        }
        for (double v : {p.rotationDeg.x, p.rotationDeg.y, p.rotationDeg.z, p.scale.x, p.scale.y, p.scale.z,
                         p.position.x, p.position.y, p.effectiveElevation(), double(p.unit)}) {
            hashDouble(seed, v);
        }
    }
    return seed;
}

void SupportController::prepare()
{
    for (const auto& o : m_scene->scene().objects()) {
        if (m_bvhs.ready(o.mesh.get())) {
            continue;
        }
        ++m_preparing;
        if (m_preparing == 1) {
            emit preparingChanged();
        }
        std::shared_ptr<const core::Mesh> mesh = o.mesh;
        core::BvhCache* cache = &m_bvhs;
        QPointer<SupportController> self(this);
        (void)QtConcurrent::run([mesh, cache, self] {
            cache->get(mesh);
            QMetaObject::invokeMethod(qApp, [self] {
                if (!self) {
                    return;
                }
                if (--self->m_preparing == 0) {
                    emit self->preparingChanged();
                }
                emit self->geometryChanged();
            });
        });
    }
}

std::optional<std::vector<core::PlacedObject>> SupportController::placed(bool block)
{
    std::vector<core::PlacedObject> out;
    bool missing = false;
    for (const core::SceneObject& o : m_scene->scene().objects()) {
        if (!block && !m_bvhs.ready(o.mesh.get())) {
            missing = true;
            continue;
        }
        const core::WorldTransform w = m_scene->worldTransform(o);
        out.push_back({&o, m_bvhs.get(o.mesh), w.linear, w.translation});
    }
    if (missing) {
        if (m_preparing == 0) {
            prepare();
        }
        return std::nullopt;
    }
    return out;
}

const SupportController::Cache* SupportController::geometry(const core::SceneObject& o,
                                                            const std::vector<core::PlacedObject>& all,
                                                            bool withSelection)
{
    auto& map = withSelection ? m_display : m_slice;
    Cache& c = map[o.id];
    std::vector<core::SupportId> sel;
    if (withSelection) {
        for (const auto& [obj, sid] : m_selection) {
            if (obj == o.id) {
                sel.push_back(sid);
            }
        }
    }
    const std::size_t key = othersKey();
    const core::SupportPlate& plate = m_scene->scene().plate();
    if (c.valid && c.supports == o.supports && c.placement == o.placement && c.plate == plate &&
        c.selected == sel && c.othersKey == key) {
        return &c;
    }
    const auto self = std::find_if(all.begin(), all.end(),
                                   [&](const core::PlacedObject& p) { return p.object->id == o.id; });
    if (self == all.end()) {
        return nullptr;
    }
    core::SupportGeometry g = core::buildSupportGeometry(*self, all, plate, sel);
    c.supports = o.supports;
    c.placement = o.placement;
    c.plate = plate;
    c.selected = std::move(sel);
    c.othersKey = key;
    c.valid = true;
    c.tips = std::make_shared<const core::Mesh>(std::move(g.tips));
    c.stems = std::make_shared<const core::Mesh>(std::move(g.stems));
    c.raft = std::make_shared<const core::Mesh>(std::move(g.raft));
    c.selectedTips = std::make_shared<const core::Mesh>(std::move(g.selectedTips));
    c.selectedStems = std::make_shared<const core::Mesh>(std::move(g.selectedStems));
    c.invalid = std::make_shared<const core::Mesh>(std::move(g.invalid));
    c.built = std::move(g.built);
    c.invalidCount = g.invalidCount;
    return &c;
}

std::vector<SupportController::DisplayItem> SupportController::displayItems()
{
    std::vector<DisplayItem> items;
    const auto& objects = m_scene->scene().objects();
    std::erase_if(m_display, [&](const auto& kv) { return !m_scene->scene().find(kv.first); });
    std::erase_if(m_slice, [&](const auto& kv) { return !m_scene->scene().find(kv.first); });
    const bool any = std::any_of(objects.begin(), objects.end(),
                                 [](const auto& o) { return o.supports && !o.supports->supports.empty(); });
    std::size_t invalid = 0;
    if (any || m_active) {
        if (const auto all = placed()) {
            for (const core::SceneObject& o : objects) {
                if (!o.supports || o.supports->supports.empty()) {
                    m_display.erase(o.id);
                    continue;
                }
                const Cache* c = geometry(o, *all, true);
                if (!c) {
                    continue;
                }
                invalid += c->invalidCount;
                const auto add = [&](const std::shared_ptr<const core::Mesh>& m, DisplayItem::Style style,
                                     DisplayItem::Part part) {
                    if (!m->empty()) {
                        items.push_back({o.id, m, style, part});
                    }
                };
                add(c->tips, DisplayItem::Normal, DisplayItem::Tips);
                add(c->stems, DisplayItem::Normal, DisplayItem::Stems);
                add(c->raft, DisplayItem::Normal, DisplayItem::Raft);
                add(c->selectedTips, DisplayItem::Selected, DisplayItem::Tips);
                add(c->selectedStems, DisplayItem::Selected, DisplayItem::Stems);
                add(c->invalid, DisplayItem::Invalid, DisplayItem::Tips);
            }
        }
    }
    if (m_active && m_ghost) {
        items.push_back({0, m_ghost, DisplayItem::Ghost, DisplayItem::Tips});
    }
    if (invalid != m_invalidCount) {
        m_invalidCount = invalid;
        QMetaObject::invokeMethod(this, &SupportController::countsChanged, Qt::QueuedConnection);
    }
    return items;
}

std::vector<std::shared_ptr<const core::Mesh>> SupportController::sliceMeshes()
{
    std::vector<std::shared_ptr<const core::Mesh>> out;
    const auto& objects = m_scene->scene().objects();
    if (std::none_of(objects.begin(), objects.end(),
                     [](const auto& o) { return o.supports && !o.supports->supports.empty(); })) {
        return out;
    }
    const auto all = placed(true);
    for (const core::SceneObject& o : objects) {
        if (!o.supports || o.supports->supports.empty()) {
            continue;
        }
        if (const Cache* c = geometry(o, *all, false)) {
            for (const auto& m : {c->tips, c->stems, c->raft, c->selectedTips, c->selectedStems}) {
                if (!m->empty()) {
                    out.push_back(m);
                }
            }
        }
    }
    return out;
}

namespace {
// View block: hidden categories do not take clicks (they pass through to what is behind).
bool viewHidden(core::ViewCategory c)
{
    const Preferences* prefs = Preferences::instance();
    return prefs && prefs->view().hidden(c);
}

// Place tool: supports that are not fully visible (stems or tips semi-transparent or hidden) let clicks
// through to the model, as with "Model only". Selection (Edit, Ctrl+click) still reaches semi-transparent
// supports.
bool supportsFaded()
{
    const Preferences* prefs = Preferences::instance();
    return prefs && (prefs->view().mode(core::ViewCategory::Stems) != core::Visibility::Visible ||
                     prefs->view().mode(core::ViewCategory::Tips) != core::Visibility::Visible);
}

std::optional<core::SurfaceHit> castVisible(const std::vector<core::PlacedObject>& objects,
                                            core::Vec3d origin, core::Vec3d dir)
{
    if (viewHidden(core::ViewCategory::Models)) {
        return std::nullopt;
    }
    return core::castRay(objects, origin, dir);
}
} // namespace

std::optional<std::pair<core::ObjectId, core::SupportPick>> SupportController::pickAny(core::Vec3d origin,
                                                                                       core::Vec3d dir)
{
    std::optional<std::pair<core::ObjectId, core::SupportPick>> best;
    if (viewHidden(core::ViewCategory::Stems) && viewHidden(core::ViewCategory::Tips)) {
        return best;
    }
    for (const auto& [id, c] : m_display) {
        if (const auto p = core::pickSupport(c.built, origin, dir); p && (!best || p->t < best->second.t)) {
            best = std::pair{id, *p};
        }
    }
    return best;
}

// --- viewport input -----------------------------------------------------------------------------------

void SupportController::click(core::Vec3d origin, core::Vec3d dir, bool ctrl)
{
    if (m_move) {
        confirmMove(); // a click confirms the G move
        return;
    }
    dir = core::normalize(dir);
    const auto all = placed();
    if (!all) {
        setMessage(tr("Preparing the models for supports…"));
        emit supportAdded(false);
        return;
    }
    displayItems(); // make sure the pick data matches the scene
    const auto support = pickAny(origin, dir);
    const auto surface = castVisible(*all, origin, dir);
    const bool supportFirst = support && (!surface || support->second.t <= surface->t + 1e-6);
    if (ctrl) {
        if (support) {
            auto sel = m_selection;
            const std::pair key{support->first, support->second.id};
            if (const auto it = std::find(sel.begin(), sel.end(), key); it != sel.end()) {
                sel.erase(it);
            } else {
                sel.push_back(key);
            }
            setSelection(std::move(sel));
        }
        return;
    }
    if (m_editTool) {
        if (support) {
            setSelection({{support->first, support->second.id}});
        } else {
            clearSelection();
        }
        return;
    }
    if (!m_modelOnly && !supportsFaded() && supportFirst) {
        setSelection({{support->first, support->second.id}});
        return;
    }
    if (!surface) {
        return;
    }
    const core::SceneObject& obj = *(*all)[surface->objectIndex].object;
    const std::string paramError = m_effective.params.validate();
    if (!paramError.empty()) {
        setMessage(tr("Support profile: %1").arg(QString::fromStdString(paramError)));
        emit supportAdded(false);
        return;
    }
    core::Support s;
    s.params = m_effective.params;
    if (m_bridge) {
        if (!m_pending) {
            m_pending = Pending{obj.id, surface->local};
            m_ghost = std::make_shared<const core::Mesh>(
                core::buildTipPreview(surface->world, surface->worldNormal, m_effective.params));
            setMessage(tr("Pick the second point of the bridge (Esc cancels)"));
            emit toolChanged();
            emit geometryChanged();
            return;
        }
        if (m_pending->object != obj.id) {
            setMessage(tr("Both ends of a bridge must be on the same model"));
            emit supportAdded(false);
            return;
        }
        s.kind = core::SupportKind::Bridge;
        s.a = m_pending->tip;
        s.b = surface->local;
    } else {
        s.a = surface->local;
    }
    // Validate where the support will be: the first support lifts the model.
    std::vector<core::PlacedObject> objects = *all;
    core::PlacedObject& self = objects[surface->objectIndex];
    if (!obj.supports || obj.supports->supports.empty()) {
        core::SceneObject lifted = obj;
        lifted.placement.keepOnPlate = false;
        lifted.placement.elevation = m_scene->scene().plate().modelElevation();
        const core::WorldTransform w = m_scene->worldTransform(lifted);
        self.linear = w.linear;
        self.translation = w.translation;
    }
    const core::BuiltSupport b = core::resolveSupport(s, self, objects, m_scene->scene().plate());
    if (b.problem != core::SupportProblem::None) {
        setMessage(tr("Not placed: %1").arg(QString::fromStdString(core::supportProblemText(b.problem))));
        if (m_bridge) {
            m_pending.reset();
            m_ghost.reset();
            emit toolChanged();
            emit geometryChanged();
        }
        emit supportAdded(false);
        return;
    }
    m_scene->scene().addSupport(obj.id, s);
    m_pending.reset();
    if (m_bridge) {
        m_ghost.reset();
        emit toolChanged();
    }
    setMessage({});
    m_scene->supportsEdited();
    emit supportAdded(true);
}

void SupportController::hover(core::Vec3d origin, core::Vec3d dir)
{
    m_hoverOrigin = origin;
    m_hoverDir = core::normalize(dir);
    m_hasHover = true;
    if (m_move) {
        updateMove(origin, core::normalize(dir));
        return;
    }
    if (!m_active || m_editTool || m_pending) {
        return;
    }
    std::shared_ptr<const core::Mesh> ghost;
    if (const auto all = placed()) {
        const auto surface = castVisible(*all, origin, core::normalize(dir));
        const auto support =
            m_modelOnly || supportsFaded() ? std::nullopt : pickAny(origin, core::normalize(dir));
        if (surface && !(support && support->second.t <= surface->t)) {
            ghost = std::make_shared<const core::Mesh>(
                core::buildTipPreview(surface->world, surface->worldNormal, m_effective.params));
        }
    }
    if (ghost || m_ghost) {
        m_ghost = std::move(ghost);
        emit geometryChanged();
    }
}

void SupportController::leave()
{
    if (m_ghost && !m_pending) {
        m_ghost.reset();
        emit geometryChanged();
    }
}

// --- profiles ---------------------------------------------------------------------------------------

QVariantList SupportController::profiles() const
{
    QVariantList list;
    for (const auto& e : m_store.entries()) {
        list.append(QVariantMap{{QStringLiteral("id"), e.id},
                                {QStringLiteral("name"), QString::fromStdString(e.profile.name)},
                                {QStringLiteral("builtin"), e.builtin}});
    }
    return list;
}

bool SupportController::currentBuiltin() const
{
    const auto* e = m_store.find(m_currentId);
    return !e || e->builtin;
}

QVariantList SupportController::fields() const
{
    QVariantList list;
    for (const auto& f : core::supportFields()) {
        list.append(QVariantMap{{QStringLiteral("key"), QString::fromLatin1(f.key)},
                                {QStringLiteral("label"), QString::fromLatin1(f.label)},
                                {QStringLiteral("min"), f.min},
                                {QStringLiteral("max"), f.max},
                                {QStringLiteral("step"), f.step}});
    }
    return list;
}

QVariantMap SupportController::values() const
{
    QVariantMap m;
    for (const auto& f : core::supportFields()) {
        m.insert(QString::fromLatin1(f.key), m_effective.params.*f.member);
    }
    return m;
}

QStringList SupportController::modifiedFields() const
{
    QStringList l;
    for (const auto& f : core::supportFields()) {
        if (m_effective.params.*f.member != m_stored.params.*f.member) {
            l << QString::fromLatin1(f.key);
        }
    }
    return l;
}

QVariantMap SupportController::fieldErrors() const
{
    QVariantMap m;
    for (const auto& e : m_effective.validate()) {
        m.insert(QString::fromStdString(e.field), QString::fromStdString(e.message));
    }
    return m;
}

void SupportController::loadProfile(const QString& id)
{
    const auto* e = m_store.find(id);
    if (!e) {
        e = m_store.find(SupportProfileStore::defaultId());
    }
    m_currentId = e->id;
    m_stored = e->profile;
    m_effective = e->profile;
    emit currentChanged();
    emit valuesChanged();
}

void SupportController::selectProfile(const QString& id)
{
    loadProfile(id);
}

bool SupportController::setField(const QString& key, double value)
{
    for (const auto& f : core::supportFields()) {
        if (key == QLatin1String(f.key)) {
            if (!std::isfinite(value) || value < f.min || value > f.max) {
                return false;
            }
            m_effective.params.*f.member = value;
            emit valuesChanged();
            return true;
        }
    }
    return false;
}

void SupportController::resetEdits()
{
    m_effective = m_stored;
    emit valuesChanged();
}

QVariantMap SupportController::saveProfile()
{
    if (currentBuiltin()) {
        return result(false, tr("Built-in profiles cannot be changed; use Save as"));
    }
    const auto r = m_store.save(m_currentId, m_effective);
    if (!r.ok()) {
        return result(false, r.error);
    }
    m_stored = m_effective;
    emit profilesChanged();
    emit valuesChanged();
    return result(true);
}

QVariantMap SupportController::saveProfileAs(const QString& name)
{
    core::SupportProfile p = m_effective;
    p.name = name.trimmed().toStdString();
    const auto r = m_store.create(p);
    if (!r.ok()) {
        return result(false, r.error);
    }
    emit profilesChanged();
    loadProfile(r.id);
    return result(true);
}

QVariantMap SupportController::removeProfile()
{
    if (currentBuiltin()) {
        return result(false, tr("Built-in profiles cannot be deleted"));
    }
    const auto r = m_store.remove(m_currentId);
    if (!r.ok()) {
        return result(false, r.error);
    }
    emit profilesChanged();
    loadProfile(SupportProfileStore::defaultId());
    return result(true);
}

QVariantMap SupportController::exportProfile(const QUrl& file) const
{
    const QString path = localPath(file);
    QSaveFile f(path);
    const QByteArray json = SupportProfileStore::toJson(m_effective);
    if (!f.open(QIODevice::WriteOnly) || f.write(json) != json.size() || !f.commit()) {
        return result(false, tr("Cannot write %1: %2").arg(path, f.errorString()));
    }
    return result(true);
}

QVariantMap SupportController::importProfiles(const QList<QUrl>& files)
{
    QStringList errors;
    QString last;
    int imported = 0;
    for (const QUrl& url : files) {
        const QString path = localPath(url);
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) {
            errors << tr("%1: cannot read").arg(QFileInfo(path).fileName());
            continue;
        }
        core::SupportProfile p;
        QString error;
        if (!SupportProfileStore::fromJson(f.readAll(), p, &error)) {
            errors << QStringLiteral("%1: %2").arg(QFileInfo(path).fileName(), error);
            continue;
        }
        const auto r = m_store.create(p);
        if (!r.ok()) {
            errors << QStringLiteral("%1: %2").arg(QFileInfo(path).fileName(), r.error);
            continue;
        }
        last = r.id;
        ++imported;
    }
    if (imported > 0) {
        emit profilesChanged();
        loadProfile(last);
    }
    QVariantMap m = result(errors.isEmpty(), errors.join(QLatin1Char('\n')));
    m.insert(QStringLiteral("imported"), imported);
    return m;
}

// --- plate ------------------------------------------------------------------------------------------

bool SupportController::raft() const
{
    return m_scene->scene().plate().raft;
}
bool SupportController::raftMerged() const
{
    return m_scene->scene().plate().raftMerged;
}
double SupportController::raftThickness() const
{
    return m_scene->scene().plate().raftThickness;
}
double SupportController::raftMargin() const
{
    return m_scene->scene().plate().raftMargin;
}
double SupportController::raftChamfer() const
{
    return m_scene->scene().plate().raftChamfer;
}
double SupportController::lift() const
{
    return m_scene->scene().plate().lift;
}

void SupportController::setRaft(bool on)
{
    core::SupportPlate p = m_scene->scene().plate();
    if (p.raft == on) {
        return;
    }
    p.raft = on;
    m_scene->scene().setSupportPlate(p);
    m_scene->supportsEdited();
}

void SupportController::setRaftMerged(bool merged)
{
    core::SupportPlate p = m_scene->scene().plate();
    if (p.raftMerged == merged) {
        return;
    }
    p.raftMerged = merged;
    m_scene->scene().setSupportPlate(p);
    m_scene->supportsEdited();
}

void SupportController::setPlateValue(const QString& key, double value)
{
    core::SupportPlate p = m_scene->scene().plate();
    if (key == QLatin1String("raftThickness")) {
        p.raftThickness = value;
    } else if (key == QLatin1String("raftMargin")) {
        p.raftMargin = value;
    } else if (key == QLatin1String("raftChamfer")) {
        p.raftChamfer = value;
    } else if (key == QLatin1String("lift")) {
        p.lift = value;
    } else {
        return;
    }
    m_scene->scene().setSupportPlate(p);
    m_scene->supportsEdited();
}

// ---------------------------------------------------------------------------------------------
// Editing: tip drag, G move, apply to selected

namespace {
core::Vec3d toWorld(const core::PlacedObject& o, core::Vec3d local)
{
    return o.linear * local + o.translation;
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
constexpr const char* kTipDragKey = "support-tip-drag";
constexpr const char* kMoveKey = "support-move";
} // namespace

bool SupportController::beginTipDrag(core::Vec3d origin, core::Vec3d dir)
{
    if (!m_active || !m_editTool || m_move || m_selection.empty()) {
        return false;
    }
    dir = core::normalize(dir);
    displayItems();
    const auto pick = pickAny(origin, dir);
    if (!pick || std::find(m_selection.begin(), m_selection.end(), std::pair{pick->first, pick->second.id}) ==
                     m_selection.end()) {
        return false;
    }
    const auto cache = m_display.find(pick->first);
    const core::SceneObject* obj = m_scene->scene().find(pick->first);
    if (cache == m_display.end() || !obj || !obj->supports) {
        return false;
    }
    const core::Support* support = obj->supports->find(pick->second.id);
    const auto built = std::find_if(cache->second.built.begin(), cache->second.built.end(),
                                    [&](const core::BuiltSupport& b) { return b.id == pick->second.id; });
    if (!support || built == cache->second.built.end()) {
        return false;
    }
    const core::Vec3d hit = origin + dir * pick->second.t;
    const double reach = 1.5 * support->params.tipLength + support->params.stemDiameter;
    const double da = core::length(hit - built->contactA);
    const double db = support->kind == core::SupportKind::Bridge ? core::length(hit - built->contactB) : 1e30;
    if (std::min(da, db) > reach) {
        return false; // pressed on the stem: navigate as usual
    }
    m_tipDrag = TipDrag{obj->id, *support, db < da};
    return true;
}

void SupportController::dragTip(core::Vec3d origin, core::Vec3d dir)
{
    if (!m_tipDrag) {
        return;
    }
    const auto all = placed();
    if (!all) {
        return;
    }
    const core::PlacedObject* owner = placedOf(*all, m_tipDrag->object);
    if (!owner) {
        return;
    }
    const auto hit = core::castRay({*owner}, origin, core::normalize(dir));
    if (!hit) {
        return; // off the model: keep the last position
    }
    core::Support s = m_tipDrag->start;
    (m_tipDrag->endB ? s.b : s.a) = hit->local;
    if (m_scene->scene().setSupports({{m_tipDrag->object, s}}, kTipDragKey, true)) {
        m_scene->supportsEdited();
    }
}

void SupportController::endTipDrag(bool cancel)
{
    if (!m_tipDrag) {
        return;
    }
    m_tipDrag.reset();
    if (cancel) {
        m_scene->scene().cancelGesture(0, kTipDragKey);
    } else {
        m_scene->scene().endGesture(0, kTipDragKey);
    }
    m_scene->supportsEdited();
}

std::optional<core::Vec3d> SupportController::movePoint(const std::vector<core::PlacedObject>& all,
                                                        core::Vec3d origin, core::Vec3d dir, bool onSurface,
                                                        core::Vec3d planePoint, core::Vec3d planeNormal) const
{
    if (onSurface) {
        if (const auto hit = castVisible(all, origin, dir)) {
            return hit->world;
        }
    }
    // Plane through the selection facing the camera (also when the cursor leaves the model).
    const double denom = core::dot(dir, planeNormal);
    if (std::abs(denom) < 1e-9) {
        return std::nullopt;
    }
    const double t = core::dot(planePoint - origin, planeNormal) / denom;
    return t > 0 ? std::optional(origin + dir * t) : std::nullopt;
}

void SupportController::startMove()
{
    if (!m_active || m_move || m_tipDrag || m_selection.empty() || !m_hasHover) {
        return;
    }
    const auto all = placed();
    if (!all) {
        return;
    }
    Move mv;
    core::Vec3d centroid{0, 0, 0};
    int n = 0;
    for (const auto& [objId, sid] : m_selection) {
        const core::SceneObject* obj = m_scene->scene().find(objId);
        const core::PlacedObject* p = placedOf(*all, objId);
        const core::Support* s = obj && obj->supports ? obj->supports->find(sid) : nullptr;
        if (!s || !p) {
            continue;
        }
        mv.start.push_back({objId, *s});
        centroid = centroid + toWorld(*p, s->a.point);
        ++n;
    }
    if (n == 0) {
        return;
    }
    mv.planePoint = centroid * (1.0 / n);
    mv.planeNormal = m_hoverDir * -1.0;
    const auto hit = castVisible(*all, m_hoverOrigin, m_hoverDir);
    mv.onSurface = hit.has_value();
    const auto p0 = movePoint(*all, m_hoverOrigin, m_hoverDir, mv.onSurface, mv.planePoint, mv.planeNormal);
    if (!p0) {
        return;
    }
    mv.startPoint = *p0;
    m_move = std::move(mv);
    m_ghost.reset();
    m_scene->scene().setSupports({}, kMoveKey, true); // opens the gesture
    setMessage(tr("Moving %n support(s): click or Enter to confirm, Esc or right button to cancel", "",
                  int(m_move->start.size())));
    emit toolChanged();
    emit geometryChanged();
}

void SupportController::updateMove(core::Vec3d origin, core::Vec3d dir)
{
    const auto all = placed();
    if (!all || !m_move) {
        return;
    }
    const auto p = movePoint(*all, origin, dir, m_move->onSurface, m_move->planePoint, m_move->planeNormal);
    if (!p) {
        return;
    }
    const core::Vec3d offset = *p - m_move->startPoint;
    std::vector<std::pair<core::ObjectId, core::Support>> moved;
    int stuck = 0;
    for (const auto& [objId, start] : m_move->start) {
        const core::PlacedObject* owner = placedOf(*all, objId);
        if (!owner) {
            continue;
        }
        core::Support s = start;
        bool ok = true;
        auto project = [&](core::SupportTip& tip) {
            const core::Vec3d target = toWorld(*owner, tip.point) + offset;
            const core::Vec3d d = core::normalize(target - origin);
            const auto hit = core::castRay({*owner}, origin, d);
            if (hit && core::length(hit->world - target) < 10.0) {
                tip = hit->local;
            } else {
                ok = false;
            }
        };
        project(s.a);
        if (s.kind == core::SupportKind::Bridge) {
            project(s.b);
        }
        if (!ok) {
            s = start; // no surface there: stays
            ++stuck;
        }
        moved.push_back({objId, s});
    }
    if (m_scene->scene().setSupports(moved, kMoveKey, true)) {
        m_scene->supportsEdited();
    }
    setMessage(stuck > 0
                   ? tr("%n support(s) cannot move there (no surface): they stay", "", stuck)
                   : tr("Moving %n support(s): click or Enter to confirm, Esc or right button to cancel", "",
                        int(m_move->start.size())));
}

void SupportController::confirmMove()
{
    if (!m_move) {
        return;
    }
    m_move.reset();
    m_scene->scene().endGesture(0, kMoveKey);
    m_scene->supportsEdited();
    setMessage({});
    emit toolChanged();
}

void SupportController::cancelMove()
{
    if (!m_move) {
        return;
    }
    m_move.reset();
    m_scene->scene().cancelGesture(0, kMoveKey);
    m_scene->supportsEdited();
    setMessage({});
    emit toolChanged();
}

int SupportController::applyToSelected()
{
    std::vector<std::pair<core::ObjectId, core::Support>> changed;
    for (const auto& [objId, sid] : m_selection) {
        const core::SceneObject* obj = m_scene->scene().find(objId);
        const core::Support* s = obj && obj->supports ? obj->supports->find(sid) : nullptr;
        if (s && !(s->params == m_effective.params)) {
            core::Support next = *s;
            next.params = m_effective.params;
            changed.push_back({objId, next});
        }
    }
    if (!changed.empty() && m_scene->scene().setSupports(changed)) {
        m_scene->supportsEdited();
    }
    return static_cast<int>(changed.size());
}
