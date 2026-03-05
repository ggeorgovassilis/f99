#ifndef MATH3D_H
#define MATH3D_H

#include <string.h>
#include "vector.h"
#include "fixedarithmetics.h"

struct Matrix4x4 {
    fixed12_4_t m[4][4];

    Matrix4x4() {
        for (int r = 0; r < 4; ++r) {
            for (int c = 0; c < 4; ++c) {
                m[r][c].setRaw16(0);
            }
        }
    }

    static Matrix4x4 identity() {
        Matrix4x4 mat;
        mat.m[0][0] = FIXED_ONE;
        mat.m[1][1] = FIXED_ONE;
        mat.m[2][2] = FIXED_ONE;
        mat.m[3][3] = FIXED_ONE;
        return mat;
    }

};

// High Precision Rotation Matrix (using fixed2_14_t)
struct Matrix3x3HP {
    fixed2_14_t m[3][3];

    Matrix3x3HP() {
        for (int r = 0; r < 3; ++r) {
            for (int c = 0; c < 3; ++c) {
                m[r][c].setRaw16(0);
            }
        }
    }

    static Matrix3x3HP identity() {
        Matrix3x3HP mat;
        mat.m[0][0] = 16384; // 1.0 in Q2.14
        mat.m[1][1] = 16384;
        mat.m[2][2] = 16384;
        return mat;
    }
};

/**
 * @brief Builds the high-precision (Q2.14) view rotation matrix for the given observer orientation.
 * 
 * Conventions match Observer:
 * - yaw   + => turn left
 * - pitch + => nose up / look up
 * - roll  + => bank right
 * Matrix storage is m[row][col] and math uses row-vectors.
 * 
 * @param yaw The yaw angle of the observer.
 * @param pitch The pitch angle of the observer.
 * @param roll The roll angle of the observer.
 * @param out The resulting 3x3 high-precision rotation matrix.
 */
void buildViewMatrixHP(angle_t yaw, angle_t pitch, angle_t roll,
                       Matrix3x3HP &out);

// Robust integer geometry helpers.
//
// These use 64-bit intermediates to avoid overflow when working with very large
// view-space coordinates (e.g., extreme ranges). Keep them off hot paths.
struct Normal3i64 {
    long long x;
    long long y;
    long long z;
};

/**
 * @brief Computes the cross product of two 3D vectors using 64-bit integers to prevent overflow.
 * @param ax,ay,az Components of the first vector.
 * @param bx,by,bz Components of the second vector.
 * @return The resulting normal vector as a Normal3i64 struct.
 */
Normal3i64 cross3i(long ax, long ay, long az, long bx, long by, long bz);

/**
 * @brief Computes the dot product of a 64-bit normal vector and a 32-bit 3D vector.
 * @param n The normal vector.
 * @param x,y,z Components of the 3D vector.
 * @return The dot product as a 64-bit integer.
 */
long long dot3i(const Normal3i64 &n, long x, long y, long z);

// 2D signed area * 2 (winding/orientation test). Positive => counter-clockwise.
long signedArea2(short ax, short ay, short bx, short by, short cx, short cy);

static inline int approxLen2D(short dx, short dy) {
    return (iabs_short(dx) + iabs_short(dy))/2;
}

#endif
