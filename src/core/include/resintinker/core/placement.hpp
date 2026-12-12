#pragma once

// Model placement on the build plate: base matrix + editable delta (rotation, scale, position).
// See openspec design "add-transforms", D1/D2. Vertices are never modified; the renderer and the
// slicer use mesh + worldMatrix.

#include "resintinker/core/mathd.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace resintinker::core {

enum class ModelUnit : std::uint8_t { Millimeter, Centimeter, Inch };

double unitFactor(ModelUnit unit);

struct ModelSettings
{
    ModelUnit defaultUnit = ModelUnit::Millimeter;
    double arrangeSpacing = 5.0; // mm, used by Arrange and the placement of added models

    static constexpr double kMaxSpacing = 50.0;
    void clamp();
    bool operator==(const ModelSettings&) const = default;
};

// Project files: crash-recovery autosave.
struct ProjectSettings
{
    bool autosave = true;
    int autosaveMinutes = 2;

    static constexpr int kMinMinutes = 1;
    static constexpr int kMaxMinutes = 30;
    void clamp();
    bool operator==(const ProjectSettings&) const = default;
};

struct Placement
{
    ModelUnit unit = ModelUnit::Millimeter;
    Mat3d base;                 // accumulated rotation*scale from previous Apply operations
    Vec3d rotationDeg{};        // delta: extrinsic X, then Y, then Z (plate axes)
    Vec3d scale{1.0, 1.0, 1.0}; // delta: along plate axes
    Vec2d position{};           // footprint center relative to the plate center, mm
    double elevation = 0.0;     // lowest point above the plate, mm (ignored while keepOnPlate)
    bool keepOnPlate = true;

    static constexpr double kMinScale = 0.01;
    static constexpr double kMaxScale = 100.0;

    // True when rotation/scale differ from the base state (Apply/Reset have something to do).
    [[nodiscard]] bool hasDelta() const;
    [[nodiscard]] double effectiveElevation() const { return keepOnPlate ? 0.0 : elevation; }

    // Makes the current rotation and scale part of the base state; the world matrix is unchanged.
    void apply();
    // Returns rotation and scale to the base state.
    void reset();
    // Turns the model around a plate axis by `degrees`, updating rotationDeg.
    void rotateAboutPlateAxis(int axis, double degrees);
    // Rotation about any world axis (e.g. the view direction), composed like rotateAboutPlateAxis.
    void rotateAboutWorldAxis(Vec3d axis, double degrees);
    // Clamps scale and elevation to their valid ranges.
    void clamp();

    bool operator==(const Placement&) const = default;
};

struct Boundsd
{
    Vec3d min{};
    Vec3d max{};
    bool valid = false;

    [[nodiscard]] Vec3d size() const { return max - min; }
    [[nodiscard]] Vec3d center() const { return (min + max) * 0.5; }
};

// R = Rz * Ry * Rx for the given angles in degrees.
Mat3d rotationFromEuler(Vec3d degrees);
// Inverse of rotationFromEuler: angles in (-180, 180], Y in [-90, 90]; X = 0 at gimbal lock.
Vec3d eulerFromRotation(const Mat3d& r);
// Normalizes an angle to (-180, 180] and snaps values within 1e-9 of a whole number.
double normalizeDegrees(double deg);

// Linear part of the world matrix: S * R * base * unit.
Mat3d linearPart(const Placement& p);

// Bounds of the positions (xyz triples) transformed by `linear`. Parallel (std::thread) for large inputs.
Boundsd transformedBounds(std::span<const float> positions, const Mat3d& linear);

struct WorldTransform
{
    Mat3d linear;
    Vec3d translation;
    Boundsd bounds; // world-space bounds of the placed model
};

// Solves the translation so the footprint center is at `position` and the lowest point at the
// effective elevation.
WorldTransform solvePlacement(const Placement& p, std::span<const float> positions);
// Same, from bounds already computed with transformedBounds(positions, linearPart(p)).
WorldTransform solvePlacement(const Placement& p, const Boundsd& linearBounds);

struct BuildVolume
{
    double width = 0;  // X, centered on the origin
    double depth = 0;  // Y, centered on the origin
    double height = 0; // Z, from 0
};

enum VolumeViolation : unsigned {
    kInsideVolume = 0,
    kBeyondXMin = 1u << 0,
    kBeyondXMax = 1u << 1,
    kBeyondYMin = 1u << 2,
    kBeyondYMax = 1u << 3,
    kBelowPlate = 1u << 4,
    kAboveTop = 1u << 5,
};

// Bitmask of VolumeViolation flags (tolerance 1 µm).
unsigned volumeViolations(const Boundsd& world, const BuildVolume& volume);

} // namespace resintinker::core
