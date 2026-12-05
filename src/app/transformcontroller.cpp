#include "transformcontroller.h"

#include <QJSEngine>
#include <QQmlEngine>
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <limits>

using namespace resinforge;

namespace {
TransformController* s_instance = nullptr;

constexpr double kInchHintMaxMm = 10.0;

std::string key(const char* prefix, int axis)
{
    return std::string(prefix) + static_cast<char>('0' + axis);
}

bool validAxis(int axis)
{
    return axis >= 0 && axis <= 2;
}
} // namespace

TransformController::TransformController(core::BuildVolume volume, QObject* parent)
    : QObject(parent), m_volume(volume)
{
    Q_ASSERT(!s_instance);
    s_instance = this;
}

TransformController::~TransformController()
{
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

TransformController* TransformController::instance()
{
    return s_instance;
}

TransformController* TransformController::create(QQmlEngine*, QJSEngine*)
{
    Q_ASSERT(s_instance);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

void TransformController::setModel(std::shared_ptr<const core::Mesh> mesh, core::ModelUnit unit)
{
    const bool hadModel = hasModel();
    m_mesh = std::move(mesh);
    core::Placement p;
    p.unit = unit;
    m_history.reset(p);
    m_cachedLinearBounds = {};
    recompute();
    if (hadModel != hasModel()) {
        emit modelChanged();
    }
    const core::Vec3d size = m_world.bounds.size();
    setInchHint(hasModel() && m_world.bounds.valid && unit != core::ModelUnit::Inch && size.x < kInchHintMaxMm &&
                size.y < kInchHintMaxMm && size.z < kInchHintMaxMm);
    emit placementChanged();
}

QMatrix4x4 TransformController::modelMatrix() const
{
    const auto& l = m_world.linear.m;
    const auto& t = m_world.translation;
    return QMatrix4x4(float(l[0][0]), float(l[0][1]), float(l[0][2]), float(t.x), //
                      float(l[1][0]), float(l[1][1]), float(l[1][2]), float(t.y), //
                      float(l[2][0]), float(l[2][1]), float(l[2][2]), float(t.z), //
                      0.0f, 0.0f, 0.0f, 1.0f);
}

double TransformController::worldSize(int axis) const
{
    return m_world.bounds.valid ? m_world.bounds.size()[axis] : 0.0;
}

QString TransformController::volumeWarning() const
{
    if (!outOfVolume()) {
        return {};
    }
    QStringList dirs;
    if (m_violations & core::kBeyondXMin) dirs << QStringLiteral("−X");
    if (m_violations & core::kBeyondXMax) dirs << QStringLiteral("+X");
    if (m_violations & core::kBeyondYMin) dirs << QStringLiteral("−Y");
    if (m_violations & core::kBeyondYMax) dirs << QStringLiteral("+Y");
    if (m_violations & core::kBelowPlate) dirs << tr("below the plate");
    if (m_violations & core::kAboveTop) dirs << tr("height");
    return tr("Outside the build volume: %1").arg(dirs.join(QStringLiteral(", ")));
}

void TransformController::recompute()
{
    if (!m_mesh) {
        m_world = {};
        m_violations = core::kInsideVolume;
        return;
    }
    const core::Placement& p = placement();
    const core::Mat3d linear = core::linearPart(p);
    if (!m_cachedLinearBounds.valid || !(linear == m_cachedLinear)) {
        m_cachedLinear = linear;
        m_cachedLinearBounds = core::transformedBounds(m_mesh->positions(), linear);
    }
    m_world = core::solvePlacement(p, m_cachedLinearBounds);
    m_violations = core::volumeViolations(m_world.bounds, m_volume);
}

void TransformController::commit(core::Placement next, const std::string& mergeKey)
{
    if (!m_mesh) {
        return;
    }
    next.clamp();
    if (!m_history.push(next, mergeKey)) {
        emit placementChanged(); // let fields drop rejected/unchanged input
        return;
    }
    setInchHint(false);
    recompute();
    emit placementChanged();
}

void TransformController::setInchHint(bool visible)
{
    if (m_inchHint != visible) {
        m_inchHint = visible;
        emit inchHintVisibleChanged();
    }
}

void TransformController::setProportional(bool v)
{
    if (m_proportional != v) {
        m_proportional = v;
        emit proportionalChanged();
    }
}

void TransformController::setRotationStep(double v)
{
    if (!std::isfinite(v)) {
        return;
    }
    v = std::clamp(std::abs(v), 0.1, 180.0);
    if (m_rotationStep != v) {
        m_rotationStep = v;
    }
    emit rotationStepChanged();
}

void TransformController::setPosition(int axis, double mm)
{
    if (!validAxis(axis) || !std::isfinite(mm)) {
        emit placementChanged();
        return;
    }
    core::Placement p = placement();
    if (axis == 0) {
        p.position.x = mm;
    } else if (axis == 1) {
        p.position.y = mm;
    } else {
        if (p.keepOnPlate) {
            emit placementChanged();
            return;
        }
        p.elevation = mm;
    }
    commit(p, key("pos", axis));
}

void TransformController::center()
{
    core::Placement p = placement();
    p.position = {};
    commit(p);
}

void TransformController::dropToPlate()
{
    core::Placement p = placement();
    p.elevation = 0.0;
    commit(p);
}

void TransformController::setKeepOnPlate(bool keep)
{
    core::Placement p = placement();
    if (!keep && p.keepOnPlate) {
        p.elevation = 0.0; // start editing from where the model is
    }
    p.keepOnPlate = keep;
    commit(p);
}

void TransformController::setRotation(int axis, double degrees)
{
    if (!validAxis(axis) || !std::isfinite(degrees)) {
        emit placementChanged();
        return;
    }
    core::Placement p = placement();
    p.rotationDeg[axis] = degrees;
    commit(p, key("rot", axis));
}

void TransformController::rotateStep(int axis, int sign)
{
    if (!validAxis(axis)) {
        return;
    }
    core::Placement p = placement();
    p.rotateAboutPlateAxis(axis, sign < 0 ? -m_rotationStep : m_rotationStep);
    commit(p);
}

void TransformController::scaleBy(int axis, double factor, const std::string& mergeKey)
{
    if (!validAxis(axis) || !std::isfinite(factor) || factor <= 0.0) {
        emit placementChanged();
        return;
    }
    core::Placement p = placement();
    if (m_proportional) {
        double lo = 0.0;
        double hi = std::numeric_limits<double>::infinity();
        for (int i = 0; i < 3; ++i) {
            lo = std::max(lo, core::Placement::kMinScale / p.scale[i]);
            hi = std::min(hi, core::Placement::kMaxScale / p.scale[i]);
        }
        factor = std::clamp(factor, lo, std::max(lo, hi));
        for (int i = 0; i < 3; ++i) {
            p.scale[i] *= factor;
        }
    } else {
        p.scale[axis] *= factor;
    }
    commit(p, mergeKey);
}

void TransformController::setScalePercent(int axis, double percent)
{
    if (!validAxis(axis)) {
        return;
    }
    scaleBy(axis, (percent / 100.0) / placement().scale[axis], key("scale", axis));
}

void TransformController::setSize(int axis, double mm)
{
    if (!validAxis(axis)) {
        return;
    }
    const double current = worldSize(axis);
    if (current <= 0.0) {
        emit placementChanged();
        return;
    }
    scaleBy(axis, mm / current, key("size", axis));
}

void TransformController::setUnit(int unit)
{
    if (unit < 0 || unit > 2) {
        return;
    }
    core::Placement p = placement();
    p.unit = static_cast<core::ModelUnit>(unit);
    commit(p);
}

void TransformController::apply()
{
    core::Placement p = placement();
    p.apply();
    commit(p);
}

void TransformController::reset()
{
    core::Placement p = placement();
    p.reset();
    commit(p);
}

void TransformController::undo()
{
    if (m_history.undo()) {
        setInchHint(false);
        recompute();
        emit placementChanged();
    }
}

void TransformController::redo()
{
    if (m_history.redo()) {
        setInchHint(false);
        recompute();
        emit placementChanged();
    }
}

void TransformController::acceptInchHint()
{
    setUnit(static_cast<int>(core::ModelUnit::Inch));
    setInchHint(false);
}

void TransformController::dismissInchHint()
{
    setInchHint(false);
}
