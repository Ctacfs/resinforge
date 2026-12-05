#include "scenecontroller.h"

#include "preferences.h"

#include "resinforge/core/stl.hpp"

#include <QFileInfo>
#include <QFutureWatcher>
#include <QJSEngine>
#include <QQmlEngine>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>

using namespace resinforge;

namespace {
SceneController* s_instance = nullptr;
constexpr double kInchHintMaxMm = 10.0;
} // namespace

QMatrix4x4 toQMatrix(const core::WorldTransform& w)
{
    const auto& l = w.linear.m;
    const auto& t = w.translation;
    return QMatrix4x4(float(l[0][0]), float(l[0][1]), float(l[0][2]), float(t.x), //
                      float(l[1][0]), float(l[1][1]), float(l[1][2]), float(t.y), //
                      float(l[2][0]), float(l[2][1]), float(l[2][2]), float(t.z), //
                      0.0f, 0.0f, 0.0f, 1.0f);
}

// ---------------------------------------------------------------------------------------------
// ModelListModel

ModelListModel::ModelListModel(SceneController* scene) : QAbstractListModel(scene), m_scene(scene) {}

int ModelListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_rows;
}

QVariant ModelListModel::data(const QModelIndex& index, int role) const
{
    const auto& objs = m_scene->scene().objects();
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(objs.size())) {
        return {};
    }
    const core::SceneObject& o = objs[static_cast<std::size_t>(index.row())];
    switch (role) {
    case NameRole: return QString::fromStdString(o.name);
    case TrianglesRole: return o.mesh ? static_cast<qint64>(o.mesh->triangleCount()) : 0;
    case OutOfVolumeRole: return m_scene->violations(o) != core::kInsideVolume;
    case SelectedRole: return m_scene->scene().isSelected(o.id);
    case ObjectIdRole: return static_cast<qulonglong>(o.id);
    default: return {};
    }
}

QHash<int, QByteArray> ModelListModel::roleNames() const
{
    return {{NameRole, "name"},
            {TrianglesRole, "triangles"},
            {OutOfVolumeRole, "outOfVolume"},
            {SelectedRole, "selected"},
            {ObjectIdRole, "objectId"}};
}

void ModelListModel::refresh(bool structureChanged)
{
    const int rows = static_cast<int>(m_scene->scene().objects().size());
    if (structureChanged || rows != m_rows) {
        beginResetModel();
        m_rows = rows;
        endResetModel();
    } else if (m_rows > 0) {
        emit dataChanged(index(0), index(m_rows - 1), {OutOfVolumeRole, SelectedRole});
    }
}

// ---------------------------------------------------------------------------------------------
// SceneController

SceneController::SceneController(core::BuildVolume volume, QObject* parent)
    : QObject(parent), m_scene(volume), m_list(this)
{
    Q_ASSERT(!s_instance);
    s_instance = this;
    m_clock.start();
}

SceneController::~SceneController()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

SceneController* SceneController::instance()
{
    return s_instance;
}

SceneController* SceneController::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

double SceneController::spacing() const
{
    const Preferences* prefs = Preferences::instance();
    return prefs ? prefs->models().arrangeSpacing : core::ModelSettings{}.arrangeSpacing;
}

QString SceneController::title() const
{
    const auto& objs = m_scene.objects();
    if (objs.empty()) {
        return {};
    }
    if (objs.size() == 1) {
        return QString::fromStdString(objs.front().name);
    }
    return tr("%n models", nullptr, static_cast<int>(objs.size()));
}

QString SceneController::inchHintText() const
{
    const core::SceneObject* o = m_scene.find(m_inchHintId);
    if (!o) {
        return {};
    }
    auto* self = const_cast<SceneController*>(this);
    const core::Vec3d s = self->m_scene.boundsCache().worldBounds(*o).size();
    return tr("%1 is only %2 × %3 × %4 mm — it looks like it was exported in inches.")
        .arg(QString::fromStdString(o->name))
        .arg(s.x, 0, 'f', 1)
        .arg(s.y, 0, 'f', 1)
        .arg(s.z, 0, 'f', 1);
}

core::ObjectId SceneController::singleSelection() const
{
    return m_scene.selection().size() == 1 ? m_scene.selection().front() : 0;
}

core::WorldTransform SceneController::worldTransform(const core::SceneObject& object)
{
    return core::solvePlacement(object.placement, m_scene.boundsCache().linearBounds(object));
}

unsigned SceneController::violations(const core::SceneObject& object)
{
    return core::volumeViolations(worldTransform(object).bounds, m_scene.volume());
}

core::Boundsd SceneController::boundsOf(const std::vector<core::ObjectId>& ids)
{
    core::Boundsd all;
    for (const core::SceneObject& o : m_scene.objects()) {
        if (!ids.empty() && std::find(ids.begin(), ids.end(), o.id) == ids.end()) {
            continue;
        }
        const core::Boundsd b = worldTransform(o).bounds;
        if (!b.valid) {
            continue;
        }
        if (!all.valid) {
            all = b;
            continue;
        }
        for (int i = 0; i < 3; ++i) {
            all.min[i] = std::min(all.min[i], b.min[i]);
            all.max[i] = std::max(all.max[i], b.max[i]);
        }
    }
    return all;
}

void SceneController::setBuildVolume(core::BuildVolume volume)
{
    m_scene.setVolume(volume);
    sceneChanged(false);
}

void SceneController::sceneChanged(bool structure)
{
    // The inch hint goes away once its model is changed or deleted.
    if (m_inchHintId != 0) {
        const core::SceneObject* o = m_scene.find(m_inchHintId);
        if (!o || !(o->placement == m_inchHintPlacement)) {
            setInchHint(0);
        }
    }
    m_list.refresh(structure);
    emit objectsChanged();
    emit selectionChanged(); // undo/redo and deletion may prune the selection
}

void SceneController::setInchHint(core::ObjectId id)
{
    if (const core::SceneObject* o = m_scene.find(id)) {
        m_inchHintPlacement = o->placement;
    } else {
        id = 0;
    }
    if (id != m_inchHintId) {
        m_inchHintId = id;
        emit inchHintChanged();
    }
}

void SceneController::setPlacement(core::ObjectId id, const core::Placement& placement, const std::string& mergeKey,
                                   bool gesture)
{
    m_scene.setPlacement(id, placement, mergeKey, gesture);
    sceneChanged(false);
}

void SceneController::endGesture(core::ObjectId id, const std::string& key)
{
    m_scene.endGesture(id, key);
    sceneChanged(false);
}

void SceneController::cancelGesture(core::ObjectId id, const std::string& key)
{
    m_scene.cancelGesture(id, key);
    sceneChanged(false);
}

void SceneController::addFiles(const QList<QUrl>& urls)
{
    for (const QUrl& url : urls) {
        const QString path = url.isLocalFile() ? url.toLocalFile() : url.toString();
        const QString fileName = QFileInfo(path).fileName();
        if (path.isEmpty() || (!url.isLocalFile() && !url.scheme().isEmpty())) {
            emit loadFailed(tr("Cannot open %1: only local files are supported").arg(url.toString()));
            continue;
        }
        ++m_loadingCount;
        emit loadingCountChanged();
        const qint64 startNs = m_clock.nsecsElapsed();
        auto* watcher = new QFutureWatcher<core::Result<core::Mesh>>(this);
        connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, fileName, startNs] {
            onLoaded(fileName, watcher->future().takeResult(), startNs);
            watcher->deleteLater();
        });
        watcher->setFuture(QtConcurrent::run([path]() -> core::Result<core::Mesh> {
            auto result = core::readStl(path.toStdString());
            if (result.ok()) {
                result.value().placeOnPlate(); // centers the vertices once; placement does the rest
            }
            return result;
        }));
    }
}

void SceneController::onLoaded(const QString& fileName, core::Result<core::Mesh> result, qint64 startNs)
{
    --m_loadingCount;
    emit loadingCountChanged();
    if (!result.ok()) {
        emit loadFailed(tr("Cannot open %1: %2").arg(fileName, QString::fromStdString(result.error().message)));
        return;
    }
    const bool wasEmpty = m_scene.empty();
    const Preferences* prefs = Preferences::instance();
    const core::ModelUnit unit = prefs ? prefs->models().defaultUnit : core::ModelUnit::Millimeter;
    const core::ObjectId id = m_scene.add(std::make_shared<const core::Mesh>(std::move(result).value()),
                                          fileName.toStdString(), unit, spacing());
    setInchHint(0); // another model was loaded
    sceneChanged(true);
    const core::Vec3d size = m_scene.worldBounds(id).size();
    if (unit != core::ModelUnit::Inch && size.x < kInchHintMaxMm && size.y < kInchHintMaxMm &&
        size.z < kInchHintMaxMm) {
        setInchHint(id);
    }
    if (wasEmpty) {
        emit firstModelAdded();
    }
    emit modelLoaded(static_cast<double>(m_clock.nsecsElapsed() - startNs) / 1e6);
}

void SceneController::removeAt(int row)
{
    const auto& objs = m_scene.objects();
    if (row < 0 || row >= static_cast<int>(objs.size())) {
        return;
    }
    m_scene.remove({objs[static_cast<std::size_t>(row)].id});
    sceneChanged(true);
}

void SceneController::removeSelected()
{
    if (m_scene.selection().empty()) {
        return;
    }
    m_scene.remove(m_scene.selection());
    sceneChanged(true);
}

void SceneController::clear()
{
    if (m_scene.empty()) {
        return;
    }
    m_scene.clear();
    sceneChanged(true);
}

void SceneController::duplicateSelected()
{
    if (m_scene.selection().empty()) {
        return;
    }
    m_scene.duplicate(m_scene.selection(), spacing());
    sceneChanged(true);
}

void SceneController::arrange()
{
    if (m_scene.empty()) {
        return;
    }
    m_scene.arrange(spacing());
    sceneChanged(false);
}

void SceneController::selectRow(int row, int modifiers)
{
    const auto& objs = m_scene.objects();
    if (row < 0 || row >= static_cast<int>(objs.size())) {
        return;
    }
    const auto mods = Qt::KeyboardModifiers(modifiers);
    const core::ObjectId id = objs[static_cast<std::size_t>(row)].id;
    if ((mods & Qt::ShiftModifier) && m_anchorRow >= 0 && m_anchorRow < static_cast<int>(objs.size())) {
        std::vector<core::ObjectId> range;
        for (int r = std::min(row, m_anchorRow); r <= std::max(row, m_anchorRow); ++r) {
            range.push_back(objs[static_cast<std::size_t>(r)].id);
        }
        m_scene.setSelection(std::move(range));
    } else if (mods & Qt::ControlModifier) {
        m_scene.toggle(id);
        m_anchorRow = row;
    } else {
        m_scene.select(id);
        m_anchorRow = row;
    }
    m_list.refresh(false);
    emit selectionChanged();
}

void SceneController::selectObject(core::ObjectId id, Qt::KeyboardModifiers modifiers)
{
    if (id != 0 && (modifiers & (Qt::ControlModifier | Qt::ShiftModifier))) {
        m_scene.toggle(id);
    } else if (id != 0 || !(modifiers & (Qt::ControlModifier | Qt::ShiftModifier))) {
        m_scene.select(id);
    }
    m_anchorRow = m_scene.indexOf(id);
    m_list.refresh(false);
    emit selectionChanged();
}

void SceneController::selectAll()
{
    m_scene.selectAll();
    m_list.refresh(false);
    emit selectionChanged();
}

void SceneController::clearSelection()
{
    m_scene.clearSelection();
    m_list.refresh(false);
    emit selectionChanged();
}

void SceneController::undo()
{
    if (m_scene.undo()) {
        sceneChanged(true);
    }
}

void SceneController::redo()
{
    if (m_scene.redo()) {
        sceneChanged(true);
    }
}

void SceneController::acceptInchHint()
{
    const core::SceneObject* o = m_scene.find(m_inchHintId);
    if (!o) {
        setInchHint(0);
        return;
    }
    core::Placement p = o->placement;
    p.unit = core::ModelUnit::Inch;
    const core::ObjectId id = o->id;
    setInchHint(0);
    setPlacement(id, p, {});
}

void SceneController::dismissInchHint()
{
    setInchHint(0);
}
