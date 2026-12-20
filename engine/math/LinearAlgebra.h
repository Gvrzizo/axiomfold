#pragma once

#include "engine/math/CayleyKlein.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace axiom::math {

constexpr double kPi = 3.14159265358979323846;

inline double degToRad(double deg) { return deg * (kPi / 180.0); }
inline double radToDeg(double rad) { return rad * (180.0 / kPi); }

struct Vec2f {
    float x = 0.0f;
    float y = 0.0f;

    constexpr Vec2f() = default;
    constexpr Vec2f(float x_, float y_) : x(x_), y(y_) {}

    Vec2f operator+(const Vec2f& r) const { return {x + r.x, y + r.y}; }
    Vec2f operator-(const Vec2f& r) const { return {x - r.x, y - r.y}; }
    Vec2f operator*(float s) const { return {x * s, y * s}; }
    float dot(const Vec2f& r) const { return x * r.x + y * r.y; }
    float cross(const Vec2f& r) const { return x * r.y - y * r.x; }
    float lengthSq() const { return dot(*this); }
    float length() const { return std::sqrt(lengthSq()); }
    Vec2f normalized() const {
        const float len = length();
        return (len > 1e-8f) ? (*this * (1.0f / len)) : Vec2f{0.0f, 0.0f};
    }
};

struct Vec3f {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    constexpr Vec3f() = default;
    constexpr Vec3f(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    static Vec3f fromDouble(const Vec3d& v) {
        return {static_cast<float>(v.x), static_cast<float>(v.y), static_cast<float>(v.z)};
    }
    Vec3d toDouble() const { return {x, y, z}; }

    Vec3f operator-() const { return {-x, -y, -z}; }
    Vec3f operator+(const Vec3f& r) const { return {x + r.x, y + r.y, z + r.z}; }
    Vec3f operator-(const Vec3f& r) const { return {x - r.x, y - r.y, z - r.z}; }
    Vec3f operator*(float s) const { return {x * s, y * s, z * s}; }
    Vec3f operator/(float s) const { return {x / s, y / s, z / s}; }

    float dot(const Vec3f& r) const { return x * r.x + y * r.y + z * r.z; }
    Vec3f cross(const Vec3f& r) const {
        return {y * r.z - z * r.y, z * r.x - x * r.z, x * r.y - y * r.x};
    }
    float lengthSq() const { return dot(*this); }
    float length() const { return std::sqrt(lengthSq()); }
    Vec3f normalized() const {
        const float len = length();
        return (len > 1e-8f) ? (*this * (1.0f / len)) : Vec3f{0.0f, 0.0f, 0.0f};
    }
};

struct Vec4f {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;

    constexpr Vec4f() = default;
    constexpr Vec4f(float x_, float y_, float z_, float w_) : x(x_), y(y_), z(z_), w(w_) {}
    Vec3f xyz() const { return {x, y, z}; }
};

struct AABB {
    Vec3f min{1e30f, 1e30f, 1e30f};
    Vec3f max{-1e30f, -1e30f, -1e30f};

    bool valid() const { return min.x <= max.x && min.y <= max.y && min.z <= max.z; }

    void expand(const Vec3f& p) {
        min.x = std::min(min.x, p.x);
        min.y = std::min(min.y, p.y);
        min.z = std::min(min.z, p.z);
        max.x = std::max(max.x, p.x);
        max.y = std::max(max.y, p.y);
        max.z = std::max(max.z, p.z);
    }

    Vec3f center() const { return valid() ? (min + max) * 0.5f : Vec3f{0.0f, 0.0f, 0.0f}; }
    Vec3f halfExtents() const { return valid() ? (max - min) * 0.5f : Vec3f{0.0f, 0.0f, 0.0f}; }
    float boundingRadius() const { return halfExtents().length(); }

    // Bound an affine image with |M| times its half extents. Transforming
    // all eight corners gives the same result. Retain double precision for
    // contact near a threshold, including very small portal scales.
    bool overlaps(const Mat4d& m, Vec3d lo, Vec3d hi) const {
        if (!valid()) return false;
        const Vec3d centre = (min.toDouble() + max.toDouble()) * .5;
        const Vec3d h = (max.toDouble() - min.toDouble()) * .5;
        const Vec3d c = (m * Vec4d{centre.x,centre.y,centre.z,1}).xyz();
        auto radius = [&](int row) {
            return std::abs(m(row,0))*h.x + std::abs(m(row,1))*h.y + std::abs(m(row,2))*h.z;
        };
        return c.x + radius(0) >= lo.x && c.x - radius(0) <= hi.x &&
               c.y + radius(1) >= lo.y && c.y - radius(1) <= hi.y &&
               c.z + radius(2) >= lo.z && c.z - radius(2) <= hi.z;
    }
};

struct IntRect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;

    int area() const { return (w > 0 && h > 0) ? (w * h) : 0; }

    IntRect intersect(const IntRect& r) const {
        const int x0 = std::max(x, r.x);
        const int y0 = std::max(y, r.y);
        const int x1 = std::min(x + w, r.x + r.w);
        const int y1 = std::min(y + h, r.y + r.h);
        if (x1 <= x0 || y1 <= y0) {
            return {x0, y0, 0, 0};
        }
        return {x0, y0, x1 - x0, y1 - y0};
    }
};

// Standard 4x4 Euclidean / tangent-space rotation & scale builders (column-major).
Mat4d translation(const Vec3d& t);
Mat4d scaleMatrix(double sx, double sy, double sz);
Mat4d rotationX(double radians);
Mat4d rotationY(double radians);
Mat4d rotationZ(double radians);
Mat4d rotationAxisAngle(const Vec3d& axis, double radians);
Mat4d fromBasisAndOrigin(const Vec3d& right, const Vec3d& up, const Vec3d& forwardPlusZ, const Vec3d& origin);

// Construct an M_K frame at local coordinates `pos` with tangent rotation `rot4`.
Mat4d makePoseFrame(double K, const Vec3d& pos, const Mat4d& rot4 = Mat4d::identity());

// Double-precision Gauss-Jordan 4x4 matrix inverse with partial pivoting.
Mat4d invert4x4(const Mat4d& mat, bool* outInvertible = nullptr);

// Extract row `r` (0..3) as a 4D covector.
inline Vec4d matRow(const Mat4d& mat, int r) {
    return {mat(r, 0), mat(r, 1), mat(r, 2), mat(r, 3)};
}

// Portal transfer matrices between srcFrame A (in srcCell) and dstFrame B (in dstCell).
// Both A and B have +Z pointing into their respective room interiors (viewer side z > 0).
// Crossing from src (z_A: + -> -) emerges out of dst into dstCell (z_B: - -> +) with
// physical scale multiplied by `scaleRatio` and handedness multiplied by `chiralityFlip`.
Mat4d computePortalSrcToDst(const Mat4d& srcFrame, const Mat4d& dstFrame, double scaleRatio = 1.0, int chiralityFlip = +1);
Mat4d computePortalDstToSrc(const Mat4d& srcFrame, const Mat4d& dstFrame, double scaleRatio = 1.0, int chiralityFlip = +1);

} // namespace axiom::math
