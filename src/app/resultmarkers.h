#pragma once

// Island and closed-cavity markers anchored to their models: kept (greyed) while the result is recomputed and
// moved with the model in the meantime; markers of removed models are dropped.

#include "resintinker/core/markers.hpp"
#include "scenecontroller.h"

#include <functional>
#include <vector>

// Current transforms of the scene's models (what a result computed now refers to).
inline std::vector<resintinker::core::AnchorFrame> anchorFrames(SceneController& scene)
{
    std::vector<resintinker::core::AnchorFrame> frames;
    for (const resintinker::core::SceneObject& o : scene.scene().objects()) {
        frames.push_back({o.id, scene.worldTransform(o)});
    }
    return frames;
}

// World positions of the anchored markers with the models' current transforms. `keep` filters by model (e.g.
// only hollowed ones); markers of models no longer in the scene are skipped. `indices` (optional) receives,
// for each position, the index of its marker.
inline std::vector<resintinker::core::Vec3d>
anchoredPositions(SceneController& scene, const std::vector<resintinker::core::AnchoredMarker>& markers,
                  const std::function<bool(const resintinker::core::SceneObject&)>& keep = {},
                  std::vector<std::size_t>* indices = nullptr)
{
    std::vector<resintinker::core::Vec3d> out;
    for (std::size_t k = 0; k < markers.size(); ++k) {
        const auto& m = markers[k];
        if (m.object == 0) {
            out.push_back(m.local);
        } else {
            const resintinker::core::SceneObject* o = scene.scene().find(m.object);
            if (!o || (keep && !keep(*o))) {
                continue;
            }
            out.push_back(resintinker::core::markerWorld(m, scene.worldTransform(*o)));
        }
        if (indices) {
            indices->push_back(k);
        }
    }
    return out;
}
