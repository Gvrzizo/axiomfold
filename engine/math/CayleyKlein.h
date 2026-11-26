#pragma once

#include <array>
#include <cmath>
#include <cstdint>

namespace axiom::math {

struct Vec3d {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;

    constexpr Vec3d() = default;
    constexpr Vec3d(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}

    Vec3d operator-() const { return {-x, -y, -z}; }
    Vec3d operator+(const Vec3d& r) const { return {x + r.x, y + r.y, z + r.z}; }
    Vec3d operator-(const Vec3d& r) const { return {x - r.x, y - r.y, z - r.z}; }
    Vec3d operator*(double s) const { return {x * s, y * s, z * s}; }
    Vec3d operator/(double s) const { return {x / s, y / s, z / s}; }
    Vec3d& operator+=(const Vec3d& r) {
        x += r.x;
        y += r.y;
        z += r.z;
        return *this;
    }
    Vec3d& operator-=(const Vec3d& r) {
        x -= r.x;
        y -= r.y;
        z -= r.z;
        return *this;
    }
    Vec3d& operator*=(double s) {
        x *= s;
        y *= s;
        z *= s;
        return *this;
    }

    double dot(const Vec3d& r) const { return x * r.x + y * r.y + z * r.z; }
    Vec3d cross(const Vec3d& r) const {
        return {y * r.z - z * r.y, z * r.x - x * r.z, x * r.y - y * r.x};
    }
    double lengthSq() const { return dot(*this); }
    double length() const { return std::sqrt(lengthSq()); }
    Vec3d normalized() const {
        const double len = length();
        return (len > 1e-15) ? (*this * (1.0 / len)) : Vec3d{0.0, 0.0, 0.0};
    }
};

struct Vec4d {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
    double w = 1.0;

    constexpr Vec4d() = default;
    constexpr Vec4d(double x_, double y_, double z_, double w_) : x(x_), y(y_), z(z_), w(w_) {}

    Vec3d xyz() const { return {x, y, z}; }
    Vec4d operator+(const Vec4d& r) const { return {x + r.x, y + r.y, z + r.z, w + r.w}; }
    Vec4d operator-(const Vec4d& r) const { return {x - r.x, y - r.y, z - r.z, w - r.w}; }
    Vec4d operator*(double s) const { return {x * s, y * s, z * s, w * s}; }
    double dotEuclidean(const Vec4d& r) const { return x * r.x + y * r.y + z * r.z + w * r.w; }
};

// Column-major 4x4 matrix (OpenGL / GLSL layout: m[col * 4 + row]).
struct Mat4d {
    std::array<double, 16> m{};

    static Mat4d identity() {
        Mat4d res{};
        res(0, 0) = 1.0;
        res(1, 1) = 1.0;
        res(2, 2) = 1.0;
        res(3, 3) = 1.0;
        return res;
    }

    double& operator()(int row, int col) { return m[static_cast<size_t>(col * 4 + row)]; }
    double operator()(int row, int col) const { return m[static_cast<size_t>(col * 4 + row)]; }

    Vec4d col(int c) const { return {(*this)(0, c), (*this)(1, c), (*this)(2, c), (*this)(3, c)}; }
    void setCol(int c, const Vec4d& v) {
        (*this)(0, c) = v.x;
        (*this)(1, c) = v.y;
        (*this)(2, c) = v.z;
        (*this)(3, c) = v.w;
    }

    Vec4d operator*(const Vec4d& v) const;
    Mat4d operator*(const Mat4d& rhs) const;
    Mat4d transposed() const;

    std::array<float, 16> toFloatArray() const {
        std::array<float, 16> out{};
        for (size_t i = 0; i < 16; ++i) {
            out[i] = static_cast<float>(m[i]);
        }
        return out;
    }
};

// ============================================================================
// Unified Cayley-Klein Constant-Curvature Kernel (K < 0: H^3, K = 0: E^3, K > 0: S^3)
// Manifold constraint: <p, p>_{M_K} = K*(x^2 + y^2 + z^2) + w^2 = 1.
// ============================================================================

double cosK(double K, double d);
double sinK(double K, double d);
double sincK(double K, double r);

// Bilinear form <a, b>_{M_K} = K*(a.x*b.x + a.y*b.y + a.z*b.z) + a.w*b.w
double innerProductMK(double K, const Vec4d& a, const Vec4d& b);

// Exponential map from local Euclidean mesh vertex v in R^3 onto M_K.
Vec4d liftPoint(double K, const Vec3d& localVertex);

// Geodesic translation along unit direction `unitDir` by arc-length `distance`.
// Exact inverse is geodesicTranslate(K, unitDir, -distance).
Mat4d geodesicTranslate(double K, const Vec3d& unitDir, double distance);

// Singularity-free M_K Gram-Schmidt / polar re-orthonormalization of a 4x4 frame
// (supports both orientation-preserving parity=+1 and mirror-flipped parity=-1 frames).
Mat4d orthonormalizeFrame(double K, const Mat4d& driftedFrame);

// Unified hardware-HSR-preserving perspective matrix P_K (Weeks 2002 + Cayley-Klein).
// Degenerates bit-for-bit to standard OpenGL perspective projection at K = 0.
Mat4d curvedPerspective(double K, double fovYRadians, double aspect, double nearDist, double farDist);

// Lengyel (2005) homogeneous oblique near-plane replacement (zero fragment `discard`).
// `clipPlaneView` satisfies dot(clipPlaneView, p_view) >= 0 on the visible side behind the portal.
Mat4d applyObliqueNearPlane(const Mat4d& proj, const Vec4d& clipPlaneView);

// Generalized Superliminal retinal scale ratio s_K(newDist) / s_K(grabDist).
double retinalScaleRatio(double K, double grabDist, double newDist);

} // namespace axiom::math
