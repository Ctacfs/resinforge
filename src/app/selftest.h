#pragma once

#include <QString>

class QQuickWindow;
class ViewportItem;
class TransformController;

// --self-test-transform: scripted transforms on the loaded model; checks placement values, undo/redo,
// the build volume check, zoom-to-cursor on the transformed model, that frames are produced and
// that no vertex data is re-uploaded. Saves a screenshot (model out of volume) and exits 0/1.
void runTransformSelfTest(QQuickWindow* window, ViewportItem* viewport, TransformController* transform,
                          const QString& screenshot);
