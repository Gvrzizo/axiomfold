#include "engine/math/CayleyKlein.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {

using namespace axiom::math;

int g_failures = 0;

void checkNear(const char* name, double actual, double expected, double tol = 1e-9) {
    if (!std::isfinite(actual) || std::abs(actual - expected) > tol) {
        std::fprintf(stderr, "[FAIL] %s: actual=%.12g expected=%.12g (tol=%.2e)\n",
                     name, actual, expected, tol);
        ++g_failures;
    }
}

void checkTrue(const char* name, bool cond) {
    if (!cond) {
        std::fprintf(stderr, "[FAIL] %s\n", name);
        ++g_failures;
    }
}

void testSmoothCurvatureContinuity() {
    // Verify c_K^2(d) + K * s_K^2(d) == 1 across negative, tiny, zero, and positive K.
    const double ks[] = {-1.5, -1.0, -1e-4, -1e-9, 0.0, 1e-9, 1e-4, 1.0, 1.5};
    const double ds[] = {0.0, 1e-6, 0.25, 1.2, 2.7};
    for (double K : ks) {
        for (double d : ds) {
            const double ck = cosK(K, d);
            const double sk = sinK(K, d);
            checkNear("Pythagorean identity c_K^2 + K*s_K^2 == 1", ck * ck + K * sk * sk, 1.0, 1e-11);

            const Vec4d p = liftPoint(K, {0.3 * d, -0.4 * d, 0.5 * d});
            checkNear("liftPoint lies on M_K", innerProductMK(K, p, p), 1.0, 1e-11);
        }
    }
}

void testIsometryPreservationAndInverse() {
    const double ks[] = {-1.0, 0.0, +1.0};
    const Vec3d dir = Vec3d{1.0, -2.0, 0.5}.normalized();
    for (double K : ks) {
        const Mat4d T = geodesicTranslate(K, dir, 1.35);
        const Mat4d Tinv = geodesicTranslate(K, dir, -1.35);
        const Mat4d prod = T * Tinv;
        for (int r = 0; r < 4; ++r) {
            for (int c = 0; c < 4; ++c) {
                checkNear("T * T^-1 == I", prod(r, c), (r == c) ? 1.0 : 0.0, 1e-11);
            }
        }

        // Verify <T*a, T*b>_{M_K} == <a, b>_{M_K}
        const Vec4d a = liftPoint(K, {0.2, 0.5, -0.3});
        const Vec4d b = liftPoint(K, {-0.4, 0.1, 0.6});
        checkNear("Metric invariance <Ta, Tb>_{M_K}",
                  innerProductMK(K, T * a, T * b),
                  innerProductMK(K, a, b),
                  1e-11);
    }
}

void testOrthonormalizeProperAndMirror() {
    const double ks[] = {-1.0, 0.0, +1.0};
    for (double K : ks) {
        Mat4d F = geodesicTranslate(K, {0.6, 0.0, -0.8}, 1.1);
        // Flip X axis to simulate a Moebius orientation-reversing portal (det = -1).
        Mat4d mirror = Mat4d::identity();
        mirror(0, 0) = -1.0;
        Mat4d drifted = F * mirror;
        // Inject numerical drift.
        drifted(0, 0) += 0.015;
        drifted(1, 2) -= 0.020;
        drifted(3, 3) *= 1.012;

        const Mat4d clean = orthonormalizeFrame(K, drifted);
        const Vec4d p = clean.col(3);
        checkNear("Orthonormalized origin column on M_K", innerProductMK(K, p, p), 1.0, 1e-12);

        // Verify F^T * M_K * F == M_K on tangent columns: <c_i, c_j>_{M_K} == K * delta_ij, <c_i, p>_{M_K} == 0.
        for (int i = 0; i < 3; ++i) {
            checkNear("Tangent-position orthogonality", innerProductMK(K, clean.col(i), p), 0.0, 1e-12);
            for (int j = 0; j < 3; ++j) {
                checkNear("Tangent-tangent metric",
                          innerProductMK(K, clean.col(i), clean.col(j)),
                          (i == j) ? K : 0.0,
                          1e-12);
            }
        }
        // Pull back to origin and verify mirror chirality (-1) was preserved!
        const Vec3d c0 = clean.col(0).xyz();
        const Vec3d c1 = clean.col(1).xyz();
        const Vec3d c2 = clean.col(2).xyz();
        checkTrue("Mirror chirality preserved", c0.dot(c1.cross(c2)) < 0.0);
    }
}

void testPerspectiveAndMonotoneDepth() {
    const double fov = 60.0 * 3.14159265358979323846 / 180.0;
    const double aspect = 1024.0 / 768.0;
    const double nearD = 0.1;
    const double farD = 2.5;

    // 1. At K = 0, curvedPerspective must match textbook OpenGL glFrustum perspective matrix.
    const Mat4d P0 = curvedPerspective(0.0, fov, aspect, nearD, farD);
    checkNear("Euclidean P(2,2)", P0(2, 2), -(farD + nearD) / (farD - nearD), 1e-11);
    checkNear("Euclidean P(2,3)", P0(2, 3), -(2.0 * farD * nearD) / (farD - nearD), 1e-11);

    // 2. Across K in {-1, 0, +1}, NDC depth along optical axis (-Z) maps near->-1, far->+1 monotonically.
    for (double K : {-1.0, 0.0, +1.0}) {
        const Mat4d P = curvedPerspective(K, fov, aspect, nearD, farD);
        auto evalZndc = [&](double dist) {
            const Vec4d ptView{0.0, 0.0, -sinK(K, dist), cosK(K, dist)};
            const Vec4d clip = P * ptView;
            return clip.z / clip.w;
        };
        checkNear("Near plane z_ndc == -1", evalZndc(nearD), -1.0, 1e-10);
        checkNear("Far plane z_ndc == +1", evalZndc(farD), +1.0, 1e-10);
        double prevZ = -1.0;
        for (double d = nearD + 0.2; d < farD; d += 0.3) {
            const double curZ = evalZndc(d);
            checkTrue("Strictly increasing z_ndc along geodesic ray", curZ > prevZ);
            prevZ = curZ;
        }
    }
}

void testObliquePortalNearPlane() {
    // Portal plane at z = -1.0 in Euclidean view space, normal facing camera-away (-Z):
    // Visible region behind portal satisfies -z - 1*w >= 0 => clipPlaneView = (0, 0, -1, -1).
    const Mat4d P = curvedPerspective(0.0, 1.0, 4.0 / 3.0, 0.1, 20.0);
    const Mat4d Pob = applyObliqueNearPlane(P, {0.0, 0.0, -1.0, -1.0});

    const Vec4d onPortal = Pob * Vec4d{0.3, -0.2, -1.0, 1.0};
    checkNear("Point on portal plane maps to z_ndc == -1", onPortal.z / onPortal.w, -1.0, 1e-11);

    const Vec4d inFrontOfPortal = Pob * Vec4d{0.0, 0.0, -0.5, 1.0};
    checkTrue("Point between camera and portal is clipped (z_ndc < -1)",
              inFrontOfPortal.z / inFrontOfPortal.w < -1.0);

    const Vec4d behindPortal = Pob * Vec4d{0.0, 0.0, -3.0, 1.0};
    checkTrue("Point behind portal lies inside [-1, +1]",
              behindPortal.z / behindPortal.w > -1.0 && behindPortal.z / behindPortal.w <= 1.0);
}

void testCurvatureCoupledRetinalScaling() {
    // Euclidean: 1m -> 4m scales 4x linearly.
    checkNear("Euclidean Superliminal 4x", retinalScaleRatio(0.0, 1.0, 4.0), 4.0, 1e-11);
    // Hyperbolic (K=-1): 1m -> 4m scales sinh(4)/sinh(1) > 23x exponentially!
    checkTrue("Hyperbolic exponential amplification > 23x",
              retinalScaleRatio(-1.0, 1.0, 4.0) > 23.0);
    // Hyperspherical (K=+1): past equator (pi/2 ~ 1.57), pushing from d=1.2 to d=2.9 SHRINKS object!
    checkTrue("Hyperspherical antipodal shrinking paradox",
              retinalScaleRatio(+1.0, 1.2, 2.9) < 0.35);
}

} // namespace

int main() {
    testSmoothCurvatureContinuity();
    testIsometryPreservationAndInverse();
    testOrthonormalizeProperAndMirror();
    testPerspectiveAndMonotoneDepth();
    testObliquePortalNearPlane();
    testCurvatureCoupledRetinalScaling();

    if (g_failures != 0) {
        std::fprintf(stderr, "Cayley-Klein test suite failed with %d error(s).\n", g_failures);
        return EXIT_FAILURE;
    }
    std::printf("[PASS] All Cayley-Klein non-Euclidean invariants verified.\n");
    return EXIT_SUCCESS;
}
