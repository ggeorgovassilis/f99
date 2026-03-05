#include "math3d.h"


/**
 * @brief Builds the high-precision (Q2.14) view rotation matrix for the given observer orientation.
 * @param yaw The yaw angle of the observer.
 * @param pitch The pitch angle of the observer.
 * @param roll The roll angle of the observer.
 * @param out The resulting 3x3 high-precision rotation matrix.
 */
void buildViewMatrixHP(angle_t yaw, angle_t pitch, angle_t roll,
                       Matrix3x3HP &out) {
    // High precision trig (Q2.14).
    const fixed2_14_t cx = fixedCosHigh(pitch);
    const fixed2_14_t sx = fixedSinHigh(pitch);
    const fixed2_14_t cy = fixedCosHigh(yaw);
    const fixed2_14_t sy = fixedSinHigh(yaw);
    const fixed2_14_t cr = fixedCosHigh(roll);
    const fixed2_14_t sr = fixedSinHigh(roll);

    // Calculate base matrix elements (Ry(-yaw) * Rx(-pitch)).
    const fixed2_14_t m00 = cy;
    const fixed2_14_t m01 = fixedMul14(sy, sx);
    const fixed2_14_t m02 = fixedMul14(-sy, cx);

    const fixed2_14_t m10 = 0;
    const fixed2_14_t m11 = cx;
    const fixed2_14_t m12 = sx;
    const fixed2_14_t m20 = sy;
    const fixed2_14_t m21 = fixedMul14(-cy, sx);
    const fixed2_14_t m22 = fixedMul14(cy, cx);

    // Apply roll about the camera's local forward axis.
    // Row 0
    out.m[0][0] = fixedMul14(m00, cr) - fixedMul14(m01, sr);
    out.m[0][1] = fixedMul14(m00, sr) + fixedMul14(m01, cr);
    out.m[0][2] = m02;

    // Row 1
    out.m[1][0] = fixedMul14(m10, cr) - fixedMul14(m11, sr);
    out.m[1][1] = fixedMul14(m10, sr) + fixedMul14(m11, cr);
    out.m[1][2] = m12;

    // Row 2
    out.m[2][0] = fixedMul14(m20, cr) - fixedMul14(m21, sr);
    out.m[2][1] = fixedMul14(m20, sr) + fixedMul14(m21, cr);
    out.m[2][2] = m22;
}

/**
 * @brief Computes the cross product of two 3D vectors using 64-bit integers to prevent overflow.
 * @param ax,ay,az Components of the first vector.
 * @param bx,by,bz Components of the second vector.
 * @return The resulting normal vector as a Normal3i64 struct.
 */
Normal3i64 cross3i(long ax, long ay, long az, long bx, long by, long bz) {
    Normal3i64 n;
    const long long aX = (long long)ax;
    const long long aY = (long long)ay;
    const long long aZ = (long long)az;
    const long long bX = (long long)bx;
    const long long bY = (long long)by;
    const long long bZ = (long long)bz;
    n.x = aY * bZ - aZ * bY;
    n.y = aZ * bX - aX * bZ;
    n.z = aX * bY - aY * bX;
    return n;
}

/**
 * @brief Computes the dot product of a 64-bit normal vector and a 32-bit 3D vector.
 * @param n The normal vector.
 * @param x,y,z Components of the 3D vector.
 * @return The dot product as a 64-bit integer.
 */
long long dot3i(const Normal3i64 &n, long x, long y, long z) {
    return n.x * (long long)x + n.y * (long long)y + n.z * (long long)z;
}

long signedArea2(short ax, short ay, short bx, short by, short cx, short cy) {
    const long abx = (long)bx - (long)ax;
    const long aby = (long)by - (long)ay;
    const long acx = (long)cx - (long)ax;
    const long acy = (long)cy - (long)ay;
    return abx * acy - aby * acx;
}