#include "engine/math/LinearAlgebra.h"

#include <utility>

namespace axiom::math {

Mat4d translation(const Vec3d& t) {
    Mat4d res = Mat4d::identity();
    res(0, 3) = t.x;
    res(1, 3) = t.y;
    res(2, 3) = t.z;
    return res;
}

Mat4d scaleMatrix(double sx, double sy, double sz) {
    Mat4d res = Mat4d::identity();
    res(0, 0) = sx;
    res(1, 1) = sy;
    res(2, 2) = sz;
    return res;
}

Mat4d rotationX(double radians) {
    const double c = std::cos(radians);
    const double s = std::sin(radians);
    Mat4d res = Mat4d::identity();
    res(1, 1) = c;
    res(2, 1) = s;
    res(1, 2) = -s;
    res(2, 2) = c;
    return res;
}

Mat4d rotationY(double radians) {
    const double c = std::cos(radians);
    const double s = std::sin(radians);
    Mat4d res = Mat4d::identity();
    res(0, 0) = c;
    res(2, 0) = -s;
    res(0, 2) = s;
    res(2, 2) = c;
    return res;
}

Mat4d rotationZ(double radians) {
    const double c = std::cos(radians);
    const double s = std::sin(radians);
    Mat4d res = Mat4d::identity();
    res(0, 0) = c;
    res(1, 0) = s;
    res(0, 1) = -s;
    res(1, 1) = c;
    return res;
}

Mat4d rotationAxisAngle(const Vec3d& axis, double radians) {
    const Vec3d u = axis.normalized();
    if (u.lengthSq() < 0.5) {
        return Mat4d::identity();
    }
    const double c = std::cos(radians);
    const double s = std::sin(radians);
    const double omc = 1.0 - c;

    Mat4d res = Mat4d::identity();
    res(0, 0) = c + u.x * u.x * omc;
    res(1, 0) = u.y * u.x * omc + u.z * s;
    res(2, 0) = u.z * u.x * omc - u.y * s;

    res(0, 1) = u.x * u.y * omc - u.z * s;
    res(1, 1) = c + u.y * u.y * omc;
    res(2, 1) = u.z * u.y * omc + u.x * s;

    res(0, 2) = u.x * u.z * omc + u.y * s;
    res(1, 2) = u.y * u.z * omc - u.x * s;
    res(2, 2) = c + u.z * u.z * omc;
    return res;
}

Mat4d fromBasisAndOrigin(const Vec3d& right, const Vec3d& up, const Vec3d& forwardPlusZ, const Vec3d& origin) {
    Mat4d res = Mat4d::identity();
    res.setCol(0, {right.x, right.y, right.z, 0.0});
    res.setCol(1, {up.x, up.y, up.z, 0.0});
    res.setCol(2, {forwardPlusZ.x, forwardPlusZ.y, forwardPlusZ.z, 0.0});
    res.setCol(3, {origin.x, origin.y, origin.z, 1.0});
    return res;
}

Mat4d makePoseFrame(double K, const Vec3d& pos, const Mat4d& rot4) {
    const double r = pos.length();
    if (r <= 1e-15) {
        return rot4;
    }
    return geodesicTranslate(K, pos / r, r) * rot4;
}

Mat4d invert4x4(const Mat4d& mat, bool* outInvertible) {
    double aug[4][8]{};
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            aug[r][c] = mat(r, c);
        }
        aug[r][4 + r] = 1.0;
    }

    for (int col = 0; col < 4; ++col) {
        int pivotRow = col;
        double maxAbs = std::abs(aug[col][col]);
        for (int r = col + 1; r < 4; ++r) {
            const double val = std::abs(aug[r][col]);
            if (val > maxAbs) {
                maxAbs = val;
                pivotRow = r;
            }
        }
        if (maxAbs <= 1e-15) {
            if (outInvertible) {
                *outInvertible = false;
            }
            return Mat4d::identity();
        }
        if (pivotRow != col) {
            for (int k = 0; k < 8; ++k) {
                std::swap(aug[col][k], aug[pivotRow][k]);
            }
        }
        const double invPivot = 1.0 / aug[col][col];
        for (int k = 0; k < 8; ++k) {
            aug[col][k] *= invPivot;
        }
        for (int r = 0; r < 4; ++r) {
            if (r == col) {
                continue;
            }
            const double factor = aug[r][col];
            if (std::abs(factor) > 0.0) {
                for (int k = 0; k < 8; ++k) {
                    aug[r][k] -= factor * aug[col][k];
                }
            }
        }
    }

    if (outInvertible) {
        *outInvertible = true;
    }
    Mat4d inv{};
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            inv(r, c) = aug[r][4 + c];
        }
    }
    return inv;
}

Mat4d computePortalSrcToDst(const Mat4d& srcFrame, const Mat4d& dstFrame, double scaleRatio, int chiralityFlip) {
    const double s = (std::abs(scaleRatio) > 1e-9) ? scaleRatio : 1.0;
    const double sigma = (chiralityFlip < 0) ? -1.0 : 1.0;
    const Mat4d glue = scaleMatrix(-sigma * s, s, -s);
    return dstFrame * glue * invert4x4(srcFrame);
}

Mat4d computePortalDstToSrc(const Mat4d& srcFrame, const Mat4d& dstFrame, double scaleRatio, int chiralityFlip) {
    const double s = (std::abs(scaleRatio) > 1e-9) ? scaleRatio : 1.0;
    const double invS = 1.0 / s;
    const double sigma = (chiralityFlip < 0) ? -1.0 : 1.0;
    const Mat4d glueInv = scaleMatrix(-sigma * invS, invS, -invS);
    return srcFrame * glueInv * invert4x4(dstFrame);
}

} // namespace axiom::math
