#pragma once

// Double-precision vectors and 3x3 matrices for placement math (no Qt dependency).

#include <array>
#include <cmath>

namespace resintinker::core {

constexpr double kPiD = 3.14159265358979323846;
constexpr double degToRadD(double deg) { return deg * kPiD / 180.0; }
constexpr double radToDegD(double rad) { return rad * 180.0 / kPiD; }

struct Vec2d
{
    double x = 0.0;
    double y = 0.0;
    constexpr bool operator==(const Vec2d&) const = default;
};

struct Vec3d
{
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;

    constexpr Vec3d operator+(Vec3d o) const { return {x + o.x, y + o.y, z + o.z}; }
    constexpr Vec3d operator-(Vec3d o) const { return {x - o.x, y - o.y, z - o.z}; }
    constexpr Vec3d operator*(double s) const { return {x * s, y * s, z * s}; }
    constexpr double operator[](int i) const { return i == 0 ? x : (i == 1 ? y : z); }
    constexpr double& operator[](int i) { return i == 0 ? x : (i == 1 ? y : z); }
    constexpr bool operator==(const Vec3d&) const = default;
};

// Row-major 3x3 matrix; vectors are columns (v' = M * v).
struct Mat3d
{
    std::array<std::array<double, 3>, 3> m{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};

    static constexpr Mat3d identity() { return {}; }
    static constexpr Mat3d scale(Vec3d s)
    {
        Mat3d r;
        r.m = {{{s.x, 0, 0}, {0, s.y, 0}, {0, 0, s.z}}};
        return r;
    }
    static constexpr Mat3d uniform(double s) { return scale({s, s, s}); }
    // Right-handed rotation about a principal axis (0 = X, 1 = Y, 2 = Z).
    // Rotation about an arbitrary (not necessarily unit) axis, Rodrigues' formula.
    static Mat3d rotationAbout(Vec3d axis, double radians)
    {
        const double n = std::sqrt(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z);
        if (n == 0.0) {
            return {};
        }
        const double x = axis.x / n, y = axis.y / n, z = axis.z / n;
        const double c = std::cos(radians), s = std::sin(radians), t = 1.0 - c;
        Mat3d r;
        r.m = {{{t * x * x + c, t * x * y - s * z, t * x * z + s * y},
                {t * x * y + s * z, t * y * y + c, t * y * z - s * x},
                {t * x * z - s * y, t * y * z + s * x, t * z * z + c}}};
        return r;
    }

    static Mat3d rotation(int axis, double radians)
    {
        const double c = std::cos(radians);
        const double s = std::sin(radians);
        Mat3d r;
        switch (axis) {
        case 0: r.m = {{{1, 0, 0}, {0, c, -s}, {0, s, c}}}; break;
        case 1: r.m = {{{c, 0, s}, {0, 1, 0}, {-s, 0, c}}}; break;
        default: r.m = {{{c, -s, 0}, {s, c, 0}, {0, 0, 1}}}; break;
        }
        return r;
    }

    constexpr Mat3d operator*(const Mat3d& o) const
    {
        Mat3d r;
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < 3; ++j) {
                r.m[i][j] = m[i][0] * o.m[0][j] + m[i][1] * o.m[1][j] + m[i][2] * o.m[2][j];
            }
        }
        return r;
    }
    // Inverse (adjugate / determinant); identity for a singular matrix.
    Mat3d inverse() const
    {
        const auto& a = m;
        const double c00 = a[1][1] * a[2][2] - a[1][2] * a[2][1];
        const double c01 = a[1][2] * a[2][0] - a[1][0] * a[2][2];
        const double c02 = a[1][0] * a[2][1] - a[1][1] * a[2][0];
        const double det = a[0][0] * c00 + a[0][1] * c01 + a[0][2] * c02;
        if (std::abs(det) < 1e-300) {
            return {};
        }
        const double k = 1.0 / det;
        Mat3d r;
        r.m = {{{c00 * k, (a[0][2] * a[2][1] - a[0][1] * a[2][2]) * k, (a[0][1] * a[1][2] - a[0][2] * a[1][1]) * k},
                {c01 * k, (a[0][0] * a[2][2] - a[0][2] * a[2][0]) * k, (a[0][2] * a[1][0] - a[0][0] * a[1][2]) * k},
                {c02 * k, (a[0][1] * a[2][0] - a[0][0] * a[2][1]) * k, (a[0][0] * a[1][1] - a[0][1] * a[1][0]) * k}}};
        return r;
    }

    constexpr Vec3d operator*(Vec3d v) const
    {
        return {m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z, m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z,
                m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z};
    }
    constexpr Mat3d transposed() const
    {
        Mat3d r;
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < 3; ++j) {
                r.m[i][j] = m[j][i];
            }
        }
        return r;
    }
    constexpr bool operator==(const Mat3d&) const = default;
};

constexpr double dot(Vec3d a, Vec3d b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr Vec3d cross(Vec3d a, Vec3d b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double length(Vec3d v) { return std::sqrt(dot(v, v)); }
inline Vec3d normalize(Vec3d v)
{
    const double l = length(v);
    return l > 0.0 ? v * (1.0 / l) : Vec3d{};
}

inline bool approxEqual(const Mat3d& a, const Mat3d& b, double eps = 1e-9)
{
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j) {
            if (std::abs(a.m[i][j] - b.m[i][j]) > eps) {
                return false;
            }
        }
    }
    return true;
}

} // namespace resintinker::core
