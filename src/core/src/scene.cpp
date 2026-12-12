#include "resintinker/core/scene.hpp"

#include <algorithm>

namespace resintinker::core {

const Boundsd& BoundsCache::linearBounds(const SceneObject& object)
{
    const Mat3d linear = linearPart(object.placement);
    Entry& e = m_entries[object.id];
    if (e.mesh != object.mesh.get() || !(e.linear == linear) || !e.bounds.valid) {
        e.mesh = object.mesh.get();
        e.linear = linear;
        e.bounds = object.mesh ? transformedBounds(object.mesh->positions(), linear) : Boundsd{};
        ++m_computations;
    }
    return e.bounds;
}

Boundsd BoundsCache::worldBounds(const SceneObject& object)
{
    return solvePlacement(object.placement, linearBounds(object)).bounds;
}

void BoundsCache::copyEntry(ObjectId from, ObjectId to)
{
    const auto it = m_entries.find(from);
    if (it != m_entries.end()) {
        m_entries[to] = it->second;
    }
}

Scene::Scene(BuildVolume volume) : m_volume(volume) {}

const SceneObject* Scene::find(ObjectId id) const
{
    const auto& objs = objects();
    const auto it = std::find_if(objs.begin(), objs.end(), [id](const SceneObject& o) { return o.id == id; });
    return it == objs.end() ? nullptr : &*it;
}

int Scene::indexOf(ObjectId id) const
{
    const auto& objs = objects();
    for (std::size_t i = 0; i < objs.size(); ++i) {
        if (objs[i].id == id) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

Boundsd Scene::worldBounds(ObjectId id)
{
    const SceneObject* o = find(id);
    return o ? m_bounds.worldBounds(*o) : Boundsd{};
}

unsigned Scene::violations(ObjectId id)
{
    return volumeViolations(worldBounds(id), m_volume);
}

std::optional<Vec2d> Scene::freeSpotFor(const SceneObject& object, const std::vector<SceneObject>& others,
                                        double spacing)
{
    const Boundsd lb = m_bounds.linearBounds(object);
    if (!lb.valid) {
        return std::nullopt;
    }
    std::vector<Rect> occupied;
    occupied.reserve(others.size());
    for (const SceneObject& o : others) {
        const Boundsd wb = m_bounds.worldBounds(o);
        if (wb.valid) {
            occupied.push_back({{wb.min.x, wb.min.y}, {wb.max.x, wb.max.y}});
        }
    }
    return findFreeSpot({lb.size().x, lb.size().y}, occupied, m_volume, spacing);
}

ObjectId Scene::addPlaced(std::shared_ptr<const Mesh> mesh, std::string name, const Placement& placement,
                          std::shared_ptr<const ModelSource> source,
                          std::shared_ptr<const SupportSet> supports,
                          std::shared_ptr<const HollowState> hollow)
{
    SceneObject obj;
    obj.id = m_nextId++;
    obj.mesh = std::move(mesh);
    obj.name = std::move(name);
    obj.placement = placement;
    obj.source = std::move(source);
    obj.supports = std::move(supports);
    obj.hollow = std::move(hollow);
    const ObjectId id = obj.id;
    SceneState next = m_history.current();
    next.objects.push_back(std::move(obj));
    commit(std::move(next));
    m_selection = {id};
    return id;
}

void Scene::replaceAll(std::vector<SceneObject> objects, SupportPlate plate)
{
    SceneState next;
    next.plate = plate;
    for (SceneObject& o : objects) {
        o.id = m_nextId++;
        next.objects.push_back(std::move(o));
    }
    m_history.reset(std::move(next));
    m_selection.clear();
    afterHistoryMove();
}

bool Scene::replaceSource(const ModelSource* from, std::shared_ptr<const ModelSource> to)
{
    SceneState next = m_history.current();
    bool changed = false;
    for (SceneObject& o : next.objects) {
        if (o.source.get() == from && from != nullptr) {
            o.source = to;
            changed = true;
        }
    }
    if (changed) {
        commit(std::move(next));
    }
    return changed;
}

ObjectId Scene::add(std::shared_ptr<const Mesh> mesh, std::string name, ModelUnit unit, double spacing,
                    std::shared_ptr<const ModelSource> source)
{
    SceneObject obj;
    obj.id = m_nextId++;
    obj.mesh = std::move(mesh);
    obj.name = std::move(name);
    obj.source = std::move(source);
    obj.placement.unit = unit;
    SceneState next = m_history.current();
    if (const auto spot = freeSpotFor(obj, next.objects, spacing)) {
        obj.placement.position = *spot;
    }
    const ObjectId id = obj.id;
    next.objects.push_back(std::move(obj));
    commit(std::move(next));
    m_selection = {id};
    return id;
}

std::vector<ObjectId> Scene::duplicate(const std::vector<ObjectId>& ids, double spacing)
{
    SceneState next = m_history.current();
    std::vector<ObjectId> created;
    for (ObjectId src : ids) {
        const SceneObject* original = find(src);
        if (!original) {
            continue;
        }
        SceneObject copy = *original;
        copy.id = m_nextId++;
        (void)m_bounds.linearBounds(*original); // make sure the inherited entry is current
        m_bounds.copyEntry(original->id, copy.id);
        if (const auto spot = freeSpotFor(copy, next.objects, spacing)) {
            copy.placement.position = *spot;
        } else {
            copy.placement.position = {};
        }
        created.push_back(copy.id);
        next.objects.push_back(std::move(copy));
    }
    if (!created.empty()) {
        commit(std::move(next));
        m_selection = created;
    }
    return created;
}

void Scene::remove(const std::vector<ObjectId>& ids)
{
    SceneState next = m_history.current();
    std::erase_if(next.objects,
                  [&](const SceneObject& o) { return std::find(ids.begin(), ids.end(), o.id) != ids.end(); });
    commit(std::move(next));
}

void Scene::clear()
{
    SceneState next;
    next.plate = plate();
    commit(std::move(next));
}

namespace {
std::string objectKey(const std::string& key, ObjectId id)
{
    return key.empty() ? key : key + "#" + std::to_string(id);
}
} // namespace

bool Scene::setPlacement(ObjectId id, Placement placement, const std::string& mergeKey, bool gesture)
{
    const int index = indexOf(id);
    if (index < 0) {
        return false;
    }
    placement.clamp();
    SceneState next = m_history.current();
    SceneObject& o = next.objects[static_cast<std::size_t>(index)];
    if (o.supports && !o.supports->supports.empty() && !o.supports->changedAfterSupports &&
        !isZRotationOrIdentity(linearPart(o.placement), linearPart(placement))) {
        auto set = std::make_shared<SupportSet>(*o.supports);
        set->changedAfterSupports = true;
        o.supports = std::move(set);
    }
    o.placement = placement;
    const bool changed = !(next == m_history.current());
    commit(std::move(next), objectKey(mergeKey, id), gesture);
    return changed;
}

void Scene::endGesture(ObjectId id, const std::string& key)
{
    m_history.endGesture(objectKey(key, id));
    afterHistoryMove();
}

bool Scene::cancelGesture(ObjectId id, const std::string& key)
{
    const bool changed = m_history.cancelGesture(objectKey(key, id));
    afterHistoryMove();
    return changed;
}

void Scene::arrange(double spacing)
{
    SceneState next = m_history.current();
    std::vector<Vec2d> sizes;
    sizes.reserve(next.objects.size());
    for (const SceneObject& o : next.objects) {
        const Boundsd lb = m_bounds.linearBounds(o);
        sizes.push_back(lb.valid ? Vec2d{lb.size().x, lb.size().y} : Vec2d{});
    }
    const auto centers = arrangeRows(sizes, m_volume, spacing);
    for (std::size_t i = 0; i < next.objects.size(); ++i) {
        next.objects[i].placement.position = centers[i];
    }
    commit(std::move(next));
}

std::optional<SupportId> Scene::addSupport(ObjectId id, Support support)
{
    const int index = indexOf(id);
    if (index < 0) {
        return std::nullopt;
    }
    SceneState next = m_history.current();
    SceneObject& o = next.objects[static_cast<std::size_t>(index)];
    auto set = o.supports ? std::make_shared<SupportSet>(*o.supports) : std::make_shared<SupportSet>();
    if (set->supports.empty()) {
        set->changedAfterSupports = false;
        o.placement.keepOnPlate = false;
        o.placement.elevation = next.plate.modelElevation();
    }
    support.id = set->nextId++;
    set->supports.push_back(support);
    o.supports = std::move(set);
    commit(std::move(next));
    return support.id;
}

std::size_t Scene::removeSupports(const std::vector<std::pair<ObjectId, SupportId>>& ids)
{
    SceneState next = m_history.current();
    std::size_t removed = 0;
    for (SceneObject& o : next.objects) {
        if (!o.supports) {
            continue;
        }
        auto set = std::make_shared<SupportSet>(*o.supports);
        const std::size_t before = set->supports.size();
        std::erase_if(set->supports, [&](const Support& s) {
            return std::find(ids.begin(), ids.end(), std::pair{o.id, s.id}) != ids.end();
        });
        if (set->supports.size() != before) {
            removed += before - set->supports.size();
            if (set->supports.empty()) {
                set->changedAfterSupports = false;
            }
            o.supports = std::move(set);
        }
    }
    if (removed > 0) {
        commit(std::move(next));
    }
    return removed;
}

void Scene::clearSupports(const std::vector<ObjectId>& ids)
{
    SceneState next = m_history.current();
    bool changed = false;
    for (SceneObject& o : next.objects) {
        if (o.supports && !o.supports->supports.empty() &&
            std::find(ids.begin(), ids.end(), o.id) != ids.end()) {
            auto set = std::make_shared<SupportSet>();
            set->nextId = o.supports->nextId;
            o.supports = std::move(set);
            changed = true;
        }
    }
    if (changed) {
        commit(std::move(next));
    }
}

bool Scene::setSupports(const std::vector<std::pair<ObjectId, Support>>& supports,
                        const std::string& mergeKey, bool gesture)
{
    SceneState next = m_history.current();
    bool changed = false;
    for (SceneObject& o : next.objects) {
        if (!o.supports) {
            continue;
        }
        std::shared_ptr<SupportSet> set;
        for (const auto& [objectId, support] : supports) {
            if (objectId != o.id) {
                continue;
            }
            const SupportSet& source = set ? *set : *o.supports;
            const auto it = std::find_if(source.supports.begin(), source.supports.end(),
                                         [&](const Support& s) { return s.id == support.id; });
            if (it == source.supports.end() || *it == support) {
                continue;
            }
            if (!set) {
                set = std::make_shared<SupportSet>(*o.supports);
            }
            *std::find_if(set->supports.begin(), set->supports.end(),
                          [&](const Support& s) { return s.id == support.id; }) = support;
        }
        if (set) {
            o.supports = std::move(set);
            changed = true;
        }
    }
    if (changed || gesture) {
        commit(std::move(next), objectKey(mergeKey, 0), gesture);
    }
    return changed;
}

bool Scene::setHollow(ObjectId id, std::shared_ptr<const HollowState> hollow, const std::string& mergeKey,
                      bool gesture)
{
    SceneState next = m_history.current();
    bool changed = false;
    for (SceneObject& o : next.objects) {
        if (o.id != id) {
            continue;
        }
        const bool same = (!o.hollow && !hollow) || (o.hollow && hollow && *o.hollow == *hollow);
        if (!same) {
            o.hollow = std::move(hollow);
            changed = true;
        }
        break;
    }
    if (changed || gesture) {
        commit(std::move(next), objectKey(mergeKey, 0), gesture);
    }
    return changed;
}

void Scene::setSupportPlate(SupportPlate plate)
{
    plate.clamp();
    SceneState next = m_history.current();
    next.plate = plate;
    for (SceneObject& o : next.objects) {
        if (o.supports && !o.supports->supports.empty()) {
            o.placement.keepOnPlate = false;
            o.placement.elevation = plate.modelElevation();
        }
    }
    if (!(next == m_history.current())) {
        commit(std::move(next));
    }
}

void Scene::commit(SceneState next, const std::string& mergeKey, bool gesture)
{
    m_history.push(std::move(next), mergeKey, History<SceneState>::Clock::now(), gesture);
    afterHistoryMove();
}

bool Scene::undo()
{
    const bool moved = m_history.undo();
    afterHistoryMove();
    return moved;
}

bool Scene::redo()
{
    const bool moved = m_history.redo();
    afterHistoryMove();
    return moved;
}

void Scene::afterHistoryMove()
{
    std::erase_if(m_selection, [this](ObjectId id) { return find(id) == nullptr; });
}

bool Scene::isSelected(ObjectId id) const
{
    return std::find(m_selection.begin(), m_selection.end(), id) != m_selection.end();
}

void Scene::select(ObjectId id)
{
    m_selection.clear();
    if (id != 0 && find(id)) {
        m_selection.push_back(id);
    }
}

void Scene::toggle(ObjectId id)
{
    if (!find(id)) {
        return;
    }
    const auto it = std::find(m_selection.begin(), m_selection.end(), id);
    if (it != m_selection.end()) {
        m_selection.erase(it);
    } else {
        m_selection.push_back(id);
    }
}

void Scene::setSelection(std::vector<ObjectId> ids)
{
    m_selection.clear();
    for (ObjectId id : ids) {
        if (find(id) && !isSelected(id)) {
            m_selection.push_back(id);
        }
    }
}

void Scene::selectAll()
{
    m_selection.clear();
    for (const SceneObject& o : objects()) {
        m_selection.push_back(o.id);
    }
}

} // namespace resintinker::core
