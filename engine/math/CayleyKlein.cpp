#include "engine/math/CayleyKlein.h"

#include <algorithm>

namespace axiom::math {

Vec4d Mat4d::operator*(const Vec4d& v) const {
    return {
        (*this)(0, 0) * v.x + (*this)(0, 1) * v.y + (*this)(0, 2) * v.z + (*this)(0, 3) * v.w,
        (*this)(1, 0) * v.x + (*this)(1, 1) * v.y + (*this)(1, 2) * v.z + (*this)(1, 3) * v.w,
        (*this)(2, 0) * v.x + (*this)(2, 1) * v.y + (*this)(2, 2) * v.z + (*this)(2, 3) * v.w,
        (*this)(3, 0) * v.x + (*this)(3, 1) * v.y + (*this)(3, 2) * v.z + (*this)(3, 3) * v.w,
    };
}

Mat4d Mat4d::operator*(const Mat4d& rhs) const {
    Mat4d res{};
    for (int c = 0; c < 4; ++c) {
        for (int r = 0; r < 4; ++r) {
            double sum = 0.0;
            for (int k = 0; k < 4; ++k) {
                sum += (*this)(r, k) * rhs(k, c);
            }
            res(r, c) = sum;
        }
    }
    return res;
}

Mat4d Mat4d::transposed() const {
    Mat4d res{};
    for (int c = 0; c < 4; ++c) {
        for (int r = 0; r < 4; ++r) {
            res(r, c) = (*this)(c, r);
        }
    }
    return res;
}

double cosK(double K, double d) {
    const double kd2 = K * d * d;
    if (std::abs(kd2) <= 1e-6) {
        return 1.0 - 0.5 * kd2 + (kd2 * kd2) / 24.0 - (kd2 * kd2 * kd2) / 720.0;
    }
    if (K > 0.0) {
        return std::cos(std::sqrt(K) * d);
    }
    return std::cosh(std::sqrt(-K) * d);
}

double sinK(double K, double d) {
    const double kd2 = K * d * d;
    if (std::abs(kd2) <= 1e-6) {
        return d * (1.0 - kd2 / 6.0 + (kd2 * kd2) / 120.0 - (kd2 * kd2 * kd2) / 5040.0);
    }
    if (K > 0.0) {
        const double sk = std::sqrt(K);
        return std::sin(sk * d) / sk;
    }
    const double sk = std::sqrt(-K);
    return std::sinh(sk * d) / sk;
}

double sincK(double K, double r) {
    const double kr2 = K * r * r;
    if (std::abs(kr2) <= 1e-6) {
        return 1.0 - kr2 / 6.0 + (kr2 * kr2) / 120.0 - (kr2 * kr2 * kr2) / 5040.0;
    }
    return sinK(K, r) / r;
}

double innerProductMK(double K, const Vec4d& a, const Vec4d& b) {
    return K * (a.x * b.x + a.y * b.y + a.z * b.z) + a.w * b.w;
}

Vec4d liftPoint(double K, const Vec3d& localVertex) {
    const double r = localVertex.length();
    const double sc = sincK(K, r);
    const Vec3d p = localVertex * sc;
    return {p.x, p.y, p.z, cosK(K, r)};
}

Mat4d geodesicTranslate(double K, const Vec3d& unitDir, double distance) {
    const Vec3d u = unitDir.normalized();
    const double ck = cosK(K, distance);
    const double sk = sinK(K, distance);
    const double cm1 = ck - 1.0;

    Mat4d T = Mat4d::identity();
    T(0, 0) = 1.0 + cm1 * u.x * u.x;
    T(0, 1) = cm1 * u.x * u.y;
    T(0, 2) = cm1 * u.x * u.z;
    T(0, 3) = sk * u.x;

    T(1, 0) = cm1 * u.y * u.x;
    T(1, 1) = 1.0 + cm1 * u.y * u.y;
    T(1, 2) = cm1 * u.y * u.z;
    T(1, 3) = sk * u.y;

    T(2, 0) = cm1 * u.z * u.x;
    T(2, 1) = cm1 * u.z * u.y;
    T(2, 2) = 1.0 + cm1 * u.z * u.z;
    T(2, 3) = sk * u.z;

    T(3, 0) = -K * sk * u.x;
    T(3, 1) = -K * sk * u.y;
    T(3, 2) = -K * sk * u.z;
    T(3, 3) = ck;
    return T;
}

namespace {

Mat4d purePointTranslation(double K, const Vec4d& p, double sign) {
    const Vec3d q{p.x, p.y, p.z};
    const double w = p.w;
    // Guard near antipodal w -> -1 in S^3 by falling back to axis translation.
    if (1.0 + w <= 1e-9 && K > 0.0) {
        const double sk = std::sqrt(K);
        const Vec3d dir = (q.lengthSq() > 1e-20) ? q.normalized() : Vec3d{0.0, 0.0, 1.0};
        const double d = std::atan2(sk * q.length(), w) / sk;
        return geodesicTranslate(K, dir, sign * d);
    }
    const double factor = -K / (1.0 + w);
    Mat4d T = Mat4d::identity();
    T(0, 0) = 1.0 + factor * q.x * q.x;
    T(0, 1) = factor * q.x * q.y;
    T(0, 2) = factor * q.x * q.z;
    T(0, 3) = sign * q.x;

    T(1, 0) = factor * q.y * q.x;
    T(1, 1) = 1.0 + factor * q.y * q.y;
    T(1, 2) = factor * q.y * q.z;
    T(1, 3) = sign * q.y;

    T(2, 0) = factor * q.z * q.x;
    T(2, 1) = factor * q.z * q.y;
    T(2, 2) = 1.0 + factor * q.z * q.z;
    T(2, 3) = sign * q.z;

    T(3, 0) = -sign * K * q.x;
    T(3, 1) = -sign * K * q.y;
    T(3, 2) = -sign * K * q.z;
    T(3, 3) = w;
    return T;
}

} // namespace

Mat4d orthonormalizeFrame(double K, const Mat4d& driftedFrame) {
    // 1. Normalize position column p in M_K without dividing by K.
    Vec4d p = driftedFrame.col(3);
    const double normSq = innerProductMK(K, p, p);
    if (normSq > 1e-20) {
        const double invNorm = 1.0 / std::sqrt(normSq);
        p.x *= invNorm;
        p.y *= invNorm;
        p.z *= invNorm;
        p.w *= invNorm;
    } else {
        p = {0.0, 0.0, 0.0, 1.0};
    }
    if (K <= 0.0 && p.w < 0.0) {
        p.x = -p.x;
        p.y = -p.y;
        p.z = -p.z;
        p.w = -p.w;
    }

    // 2. Pull frame back to the origin where the tangent metric is purely Euclidean I_3.
    const Mat4d invTrans = purePointTranslation(K, p, -1.0);
    const Mat4d atOrigin = invTrans * driftedFrame;

    Vec3d c0 = atOrigin.col(0).xyz();
    Vec3d c1 = atOrigin.col(1).xyz();
    Vec3d c2 = atOrigin.col(2).xyz();

    // Preserve handedness (+1 for proper isometries, -1 for Moebius/Klein mirror portals).
    const double det3 = c0.dot(c1.cross(c2));
    const double chirality = (det3 < 0.0) ? -1.0 : 1.0;

    c0 = c0.normalized();
    c1 = (c1 - c0 * c1.dot(c0)).normalized();
    c2 = c0.cross(c1) * chirality;

    Mat4d rot4 = Mat4d::identity();
    rot4.setCol(0, {c0.x, c0.y, c0.z, 0.0});
    rot4.setCol(1, {c1.x, c1.y, c1.z, 0.0});
    rot4.setCol(2, {c2.x, c2.y, c2.z, 0.0});
    rot4.setCol(3, {0.0, 0.0, 0.0, 1.0});

    return purePointTranslation(K, p, +1.0) * rot4;
}

Mat4d curvedPerspective(double K, double fovYRadians, double aspect, double nearDist, double farDist) {
    const double f = 1.0 / std::tan(0.5 * fovYRadians);
    const double qNear = cosK(K, nearDist) / sinK(K, nearDist);
    const double qFar = cosK(K, farDist) / sinK(K, farDist);
    const double denom = qNear - qFar;

    Mat4d P{};
    P(0, 0) = f / aspect;
    P(1, 1) = f;
    P(2, 2) = -(qNear + qFar) / denom;
    P(2, 3) = -2.0 / denom;
    P(3, 2) = -1.0;
    P(3, 3) = 0.0;
    return P;
}

Mat4d applyObliqueNearPlane(const Mat4d& proj, const Vec4d& clipPlaneView) {
    // Lengyel (2005): works identically on any homogeneous perspective matrix P_K
    // with row_0=(p00,0,0,0), row_1=(0,p11,0,0), row_3=(0,0,-1,0).
    const double p00 = proj(0, 0);
    const double p11 = proj(1, 1);
    const double p22 = proj(2, 2);
    const double p23 = proj(2, 3);

    const auto sgn = [](double a) { return (a > 0.0) ? 1.0 : ((a < 0.0) ? -1.0 : 0.0); };

    // Transform clip-space corner q_clip = (sgn(c_clip.x), sgn(c_clip.y), 1, 1) into view space.
    const double sgnX = sgn(clipPlaneView.x / p00);
    const double sgnY = sgn(clipPlaneView.y / p11);
    const Vec4d qView{
        sgnX / p00,
        sgnY / p11,
        -1.0,
        (1.0 + p22) / p23,
    };

    const double scale = 2.0 / clipPlaneView.dotEuclidean(qView);
    Mat4d out = proj;
    // New row 2 = scale * clipPlaneView - row_3, where row_3 = (0, 0, -1, 0).
    out(2, 0) = scale * clipPlaneView.x;
    out(2, 1) = scale * clipPlaneView.y;
    out(2, 2) = scale * clipPlaneView.z + 1.0;
    out(2, 3) = scale * clipPlaneView.w;
    return out;
}

double retinalScaleRatio(double K, double grabDist, double newDist) {
    const double denom = sinK(K, grabDist);
    if (std::abs(denom) <= 1e-9) {
        return 1.0;
    }
    return std::abs(sinK(K, newDist) / denom);
}

} // namespace axiom::math
