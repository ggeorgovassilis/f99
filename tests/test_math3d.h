#ifndef TEST_MATH3D_H
#define TEST_MATH3D_H

#include "test_framework.h"
#include "../source/3d/math3d.h"

void test_fixed_arithmetic() {
    printf("Running fixed arithmetic tests...\n");
    volatile short fixed_one_raw = FIXED_ONE;
    volatile short fixed_half_raw = FIXED_HALF;
    fixed12_4_t fixed_one((short)fixed_one_raw);
    fixed12_4_t fixed_half((short)fixed_half_raw);
    
    // Test fixedMul
    // 1.0 * 1.0 = 1.0
    TEST_ASSERT_EQUAL(FIXED_ONE, fixedMul(fixed_one, fixed_one));
    
    // 2.0 * 3.0 = 6.0
    TEST_ASSERT_EQUAL(INT_TO_FIXED(6), fixedMul(INT_TO_FIXED(2), INT_TO_FIXED(3)));
    
    // 0.5 * 0.5 = 0.25 (16 / 4 = 4)
    TEST_ASSERT_EQUAL(FIXED_ONE / 4, fixedMul(fixed_half, fixed_half));
    
    // -2.0 * 3.0 = -6.0
    TEST_ASSERT_EQUAL(INT_TO_FIXED(-6), fixedMul(INT_TO_FIXED(-2), INT_TO_FIXED(3)));
    
    // -2.0 * -3.0 = 6.0
    TEST_ASSERT_EQUAL(INT_TO_FIXED(6), fixedMul(INT_TO_FIXED(-2), INT_TO_FIXED(-3)));
    
    // 0 * anything = 0
    TEST_ASSERT_EQUAL(0, fixedMul(0, INT_TO_FIXED(100)));
    TEST_ASSERT_EQUAL(0, fixedMul(INT_TO_FIXED(100), 0));
    
    // Precision limit check
    // In Q12.4, resolution is 1/16 (0.0625).
    // Smallest positive unit is 1.
    // 1 * 1 = 1 (unshifted) -> >> 4 -> 0.
    fixed12_4_t unit = 1;
    TEST_ASSERT_EQUAL(0, fixedMul(unit, unit)); 

    // Test fixedDiv
    // 1.0 / 1.0 = 1.0
    TEST_ASSERT_EQUAL(FIXED_ONE, fixedDiv(FIXED_ONE, FIXED_ONE));
    
    // 6.0 / 2.0 = 3.0
    TEST_ASSERT_EQUAL(INT_TO_FIXED(3), fixedDiv(INT_TO_FIXED(6), INT_TO_FIXED(2)));
    
    // 1.0 / 2.0 = 0.5
    TEST_ASSERT_EQUAL(FIXED_HALF, fixedDiv(FIXED_ONE, INT_TO_FIXED(2)));
    
    // -6.0 / 2.0 = -3.0
    TEST_ASSERT_EQUAL(INT_TO_FIXED(-3), fixedDiv(INT_TO_FIXED(-6), INT_TO_FIXED(2)));
    
    // 1.0 / 0.5 = 2.0
    TEST_ASSERT_EQUAL(INT_TO_FIXED(2), fixedDiv(FIXED_ONE, FIXED_HALF));
}

void test_fixed_utils() {
    printf("Running fixed utils tests...\n");
    
    // fixedAbs
    TEST_ASSERT_EQUAL(FIXED_ONE, fixedAbs(FIXED_ONE));
    TEST_ASSERT_EQUAL(FIXED_ONE, fixedAbs(-FIXED_ONE));
    TEST_ASSERT_EQUAL(0, fixedAbs(0));

    // manhattanAbsRaw12_4_to_28_4
    {
        fixed28_4_t m = manhattanAbsRaw12_4_to_28_4(INT_TO_FIXED(3),
                                                    INT_TO_FIXED(-4), 0);
        TEST_ASSERT_EQUAL((long)INT_TO_FIXED(7), (long)m.raw32());
    }
    {
        // Ensure we accumulate in 32-bit: 2000+2000+2000 = 6000 (raw 96000).
        fixed28_4_t m =
            manhattanAbsRaw12_4_to_28_4(INT_TO_FIXED(2000), INT_TO_FIXED(2000),
                                        INT_TO_FIXED(2000));
        TEST_ASSERT_EQUAL(3L * (long)INT_TO_FIXED(2000), (long)m.raw32());
    }
    
    // Manhattan (L1) distance in raw Q12.4, accumulated into Q28.4.
    {
        fixed28_4_t m = manhattanAbsRaw12_4_to_28_4(INT_TO_FIXED(3),
                                                    INT_TO_FIXED(4), 0);
        TEST_ASSERT_EQUAL((long)INT_TO_FIXED(7), (long)m.raw32());
    }
    {
        fixed28_4_t m = manhattanAbsRaw12_4_to_28_4(INT_TO_FIXED(10), 0, 0);
        TEST_ASSERT_EQUAL((long)INT_TO_FIXED(10), (long)m.raw32());
    }
    {
        fixed28_4_t m = manhattanAbsRaw12_4_to_28_4(INT_TO_FIXED(10),
                                                    INT_TO_FIXED(10), 0);
        TEST_ASSERT_EQUAL((long)INT_TO_FIXED(20), (long)m.raw32());
    }
    {
        fixed28_4_t m = manhattanAbsRaw12_4_to_28_4(INT_TO_FIXED(10),
                                                    INT_TO_FIXED(10),
                                                    INT_TO_FIXED(10));
        TEST_ASSERT_EQUAL((long)INT_TO_FIXED(30), (long)m.raw32());
    }
}

static void test_fixed_limits_and_clamp() {
    printf("Running fixed limits/clamp tests...\n");

    // Q12.4 max representable integer part is 2047.
    const fixed12_4_t maxFixed = INT_TO_FIXED(2047);
    TEST_ASSERT_EQUAL(32752, maxFixed);
    TEST_ASSERT_EQUAL(maxFixed, fixedMul(maxFixed, FIXED_ONE));

    const fixed12_4_t minFixed = INT_TO_FIXED(-2047);
    TEST_ASSERT_EQUAL(-32752, minFixed);
    TEST_ASSERT_EQUAL(minFixed, fixedMul(minFixed, FIXED_ONE));

    // Clamp behavior for out-of-range values.
	TEST_ASSERT_EQUAL(fixed12_4_t((short)32767), clampFixed12_4(50000L));
	TEST_ASSERT_EQUAL(fixed12_4_t((short)-32768), clampFixed12_4(-50000L));
    TEST_ASSERT_EQUAL(INT_TO_FIXED(123), clampFixed12_4(INT_TO_FIXED(123)));
}

static void test_scale_into_fixed12_4() {
    printf("Running scaleIntoFixed12_4 tests...\n");

    fixed12_4_t ox, oy, oz;
    uchar shift = 0;

    // 1) In-range values => shift 0, exact raw passthrough.
    scaleIntoFixed12_4(12345L, -2222L, 0L, ox, oy, oz, shift);
    TEST_ASSERT_EQUAL(0, shift);
    TEST_ASSERT_EQUAL((short)12345, (short)ox);
    TEST_ASSERT_EQUAL((short)-2222, (short)oy);
    TEST_ASSERT_EQUAL((short)0, (short)oz);

    // 2) Simple scaling by 1 bit.
    scaleIntoFixed12_4(40000L, 0L, 0L, ox, oy, oz, shift);
    TEST_ASSERT_EQUAL(1, shift);
    TEST_ASSERT_EQUAL((short)20000, (short)ox);

    // 3) Scaling based on max component; preserve sign.
    // maxAbs=70000 => shift 2 (70000>>2 = 17500)
    scaleIntoFixed12_4(40000L, -70000L, 0L, ox, oy, oz, shift);
    TEST_ASSERT_EQUAL(2, shift);
    TEST_ASSERT_EQUAL((short)10000, (short)ox);
    TEST_ASSERT_EQUAL((short)-17500, (short)oy);

    // 4) Large edge values should select shift=16 and fit into Q12.4 raw.
    // 2147483647 >> 16 = 32767
    scaleIntoFixed12_4(2147483647L, 0L, 0L, ox, oy, oz, shift);
    TEST_ASSERT_EQUAL(16, shift);
    TEST_ASSERT_EQUAL((short)32767, (short)ox);

    // -2147483647 >> 16 = -32768 (arithmetic shift on our toolchain)
    scaleIntoFixed12_4(-2147483647L, 0L, 0L, ox, oy, oz, shift);
    TEST_ASSERT_EQUAL(16, shift);
    TEST_ASSERT_EQUAL((short)-32768, (short)ox);
}

static void test_geometry_utils() {
    printf("Running geometry utils tests...\n");

    // signedArea2: (0,0)->(1,0)->(0,1) is CCW => positive area.
    TEST_ASSERT_EQUAL(1, signedArea2(0, 0, 1, 0, 0, 1));
    // Swap b/c => CW => negative area.
    TEST_ASSERT_EQUAL(-1, signedArea2(0, 0, 0, 1, 1, 0));
    // Collinear => 0.
    TEST_ASSERT_EQUAL(0, signedArea2(0, 0, 2, 2, 4, 4));

}

static void test_build_view_matrix_hp() {
    printf("Running buildViewMatrixHP tests...\n");

    Matrix3x3HP mat;

    // Test identity (yaw=0, pitch=0, roll=0)
    buildViewMatrixHP(0, 0, 0, mat);
    TEST_ASSERT_EQUAL(16384, (short)mat.m[0][0]); // 1.0
    TEST_ASSERT_EQUAL(0, (short)mat.m[0][1]);
    TEST_ASSERT_EQUAL(0, (short)mat.m[0][2]);
    TEST_ASSERT_EQUAL(0, (short)mat.m[1][0]);
    TEST_ASSERT_EQUAL(16384, (short)mat.m[1][1]);
    TEST_ASSERT_EQUAL(0, (short)mat.m[1][2]);
    TEST_ASSERT_EQUAL(0, (short)mat.m[2][0]);
    TEST_ASSERT_EQUAL(0, (short)mat.m[2][1]);
    TEST_ASSERT_EQUAL(16384, (short)mat.m[2][2]);

    // Test pitch 90 degrees (nose up)
    buildViewMatrixHP(0, ANGLE_90, 0, mat);
    TEST_ASSERT_EQUAL(16384, (short)mat.m[0][0]); // X remains X
    TEST_ASSERT_EQUAL(0, (short)mat.m[0][1]);
    TEST_ASSERT_EQUAL(0, (short)mat.m[0][2]);
    TEST_ASSERT_EQUAL(0, (short)mat.m[1][0]);
    TEST_ASSERT_EQUAL(0, (short)mat.m[1][1]);
    TEST_ASSERT_EQUAL(16384, (short)mat.m[1][2]); // Y -> Z
    TEST_ASSERT_EQUAL(0, (short)mat.m[2][0]);
    TEST_ASSERT_EQUAL(-16384, (short)mat.m[2][1]); // Z -> -Y
    TEST_ASSERT_EQUAL(0, (short)mat.m[2][2]);
}

static void test_cross3i() {
    printf("Running cross3i tests...\n");

    // i x j = k
    Normal3i64 result = cross3i(1, 0, 0, 0, 1, 0);
    TEST_ASSERT_EQUAL(0, result.x);
    TEST_ASSERT_EQUAL(0, result.y);
    TEST_ASSERT_EQUAL(1, result.z);

    // j x k = i
    result = cross3i(0, 1, 0, 0, 0, 1);
    TEST_ASSERT_EQUAL(1, result.x);
    TEST_ASSERT_EQUAL(0, result.y);
    TEST_ASSERT_EQUAL(0, result.z);

    // k x i = j
    result = cross3i(0, 0, 1, 1, 0, 0);
    TEST_ASSERT_EQUAL(0, result.x);
    TEST_ASSERT_EQUAL(1, result.y);
    TEST_ASSERT_EQUAL(0, result.z);

    // Test with larger values
    result = cross3i(1000, 2000, 3000, 4000, 5000, 6000);
    // x = 2000*6000 - 3000*5000 = 12000000 - 15000000 = -3000000
    TEST_ASSERT_EQUAL(-3000000LL, result.x);
    // y = 3000*4000 - 1000*6000 = 12000000 - 6000000 = 6000000
    TEST_ASSERT_EQUAL(6000000LL, result.y);
    // z = 1000*5000 - 2000*4000 = 5000000 - 8000000 = -3000000
    TEST_ASSERT_EQUAL(-3000000LL, result.z);

    // Test anti-commutativity: a x b = - (b x a)
    Normal3i64 ab = cross3i(1, 2, 3, 4, 5, 6);
    Normal3i64 ba = cross3i(4, 5, 6, 1, 2, 3);
    TEST_ASSERT_EQUAL(-ba.x, ab.x);
    TEST_ASSERT_EQUAL(-ba.y, ab.y);
    TEST_ASSERT_EQUAL(-ba.z, ab.z);
}

static void test_dot3i() {
    printf("Running dot3i tests...\n");

    Normal3i64 n = {1, 2, 3};

    // Basic dot product
    long long result = dot3i(n, 4, 5, 6);
    TEST_ASSERT_EQUAL(32LL, result); // 1*4 + 2*5 + 3*6 = 32

    // Dot with zero
    result = dot3i(n, 0, 0, 0);
    TEST_ASSERT_EQUAL(0LL, result);

    // Dot with unit vectors
    result = dot3i(n, 1, 0, 0);
    TEST_ASSERT_EQUAL(1LL, result);
    result = dot3i(n, 0, 1, 0);
    TEST_ASSERT_EQUAL(2LL, result);
    result = dot3i(n, 0, 0, 1);
    TEST_ASSERT_EQUAL(3LL, result);

    // Negative values
    Normal3i64 n2 = {-1, -2, -3};
    result = dot3i(n2, 4, 5, 6);
    TEST_ASSERT_EQUAL(-32LL, result);

    // Large values
    Normal3i64 n3 = {100000, 200000, 300000};
    result = dot3i(n3, 1000, 2000, 3000);
    TEST_ASSERT_EQUAL(1400000000LL, result); // 100000*1000 + 200000*2000 + 300000*3000
}

static void test_iabs_short() {
    printf("Running iabs_short tests...\n");

    TEST_ASSERT_EQUAL(0, iabs_short(0));
    TEST_ASSERT_EQUAL(1, iabs_short(1));
    TEST_ASSERT_EQUAL(1, iabs_short(-1));
    TEST_ASSERT_EQUAL(100, iabs_short(100));
    TEST_ASSERT_EQUAL(100, iabs_short(-100));
    TEST_ASSERT_EQUAL(32767, iabs_short(32767));
    TEST_ASSERT_EQUAL(32767, iabs_short(-32767));
}

static void test_approx_len2d() {
    printf("Running approxLen2D tests...\n");

    TEST_ASSERT_EQUAL(0, approxLen2D(0, 0));
    TEST_ASSERT_EQUAL(1, approxLen2D(1, 1)); // (1+1)/2 = 1
    TEST_ASSERT_EQUAL(2, approxLen2D(2, 2)); // (2+2)/2 = 2
    TEST_ASSERT_EQUAL(3, approxLen2D(3, 4)); // (3+4)/2 = 3
    TEST_ASSERT_EQUAL(5, approxLen2D(10, 0)); // (10+0)/2 = 5
    TEST_ASSERT_EQUAL(5, approxLen2D(0, 10)); // (0+10)/2 = 5
    TEST_ASSERT_EQUAL(7, approxLen2D(7, 7)); // (7+7)/2 = 7
    TEST_ASSERT_EQUAL(3, approxLen2D(-3, 4)); // (3+4)/2 = 3
    TEST_ASSERT_EQUAL(3, approxLen2D(3, -4)); // (3+4)/2 = 3
    TEST_ASSERT_EQUAL(6, approxLen2D(-6, -6)); // (6+6)/2 = 6
}

void run_math3d_tests() {
    printf("Running math3d tests...\n");
    test_fixed_arithmetic();
    test_fixed_utils();
    test_fixed_limits_and_clamp();
    test_scale_into_fixed12_4();
    test_geometry_utils();
    test_build_view_matrix_hp();
    test_cross3i();
    test_dot3i();
    test_iabs_short();
    test_approx_len2d();

    // Test fixedSin
    // 0 degrees
    TEST_ASSERT_EQUAL(0, fixedSin(0));

    // 90 degrees = FIXED_ONE / 4 
    angle_t angle90 = ANGLE_90;
    TEST_ASSERT_CLOSE(FIXED_ONE, fixedSin(angle90), 1);

    // 180 degrees
    angle_t angle180 = ANGLE_180;
    TEST_ASSERT_EQUAL(0, fixedSin(angle180));

    // 270 degrees
    angle_t angle270 = ANGLE_90 * 3;
    TEST_ASSERT_CLOSE(-FIXED_ONE, fixedSin(angle270), 1);

    // 360 degrees (0)
    TEST_ASSERT_EQUAL(0, fixedSin(0)); // 360 is 0 in ushort angle

    // 45 degrees
    // sin(45) = 0.70710678 * 16 = 11.3
    angle_t angle45 = ANGLE_90 / 2;
    TEST_ASSERT_CLOSE(11, fixedSin(angle45), 1);

    // 30 degrees
    // sin(30) = 0.5 = FIXED_HALF (8)
    angle_t angle30 = ANGLE_90 / 3;
    TEST_ASSERT_CLOSE(FIXED_HALF, fixedSin(angle30), 1); 

    // Test Interpolation (fixedSinHigh)
    // Angle 64 corresponds to index 1 in the table
    // sinTableHigh[0] = 0
    // sinTableHigh[1] = 101
    fixed2_14_t val64 = fixedSinHigh(64);
    TEST_ASSERT_EQUAL(101, val64);
    
    // Angle 32 corresponds to halfway.
    // With interpolation: 50
    fixed2_14_t val32 = fixedSinHigh(32);
    TEST_ASSERT_EQUAL(50, val32);
    
    // Angle 96 (64+32). idx 1(101) to idx 2(201).
    // diff = 100. 101 + 50 = 151.
    fixed2_14_t val96 = fixedSinHigh(96);
    TEST_ASSERT_EQUAL(151, val96);

    // Test fixedCos
    // cos(0) = 1
    TEST_ASSERT_CLOSE(FIXED_ONE, fixedCos(0), 1);

    // cos(90) = 0
    TEST_ASSERT_EQUAL(0, fixedCos(angle90));

    // cos(180) = -1
    TEST_ASSERT_CLOSE(-FIXED_ONE, fixedCos(angle180), 1);

    // Test Matrix4x4::identity
    Matrix4x4 mat = Matrix4x4::identity();
    TEST_ASSERT_EQUAL(FIXED_ONE, mat.m[0][0]);
    TEST_ASSERT_EQUAL(0, mat.m[0][1]);
    TEST_ASSERT_EQUAL(FIXED_ONE, mat.m[1][1]);
    TEST_ASSERT_EQUAL(FIXED_ONE, mat.m[2][2]);
    TEST_ASSERT_EQUAL(FIXED_ONE, mat.m[3][3]);

    // Test Conversion Macros/Functions
    // INT_TO_FIXED
    TEST_ASSERT_EQUAL(FIXED_ONE, INT_TO_FIXED(1));
    TEST_ASSERT_EQUAL(0, INT_TO_FIXED(0));
    TEST_ASSERT_EQUAL(-FIXED_ONE, INT_TO_FIXED(-1));
    TEST_ASSERT_EQUAL(FIXED_ONE * 5, INT_TO_FIXED(5));

    
	volatile short f_zero = 0;
	TEST_ASSERT_EQUAL(0, INT_TO_FIXED((int)f_zero));
        
    // FIXED_TO_INT (Fast version requiring lvalue)
    fixed12_4_t val = FIXED_ONE;
    TEST_ASSERT_EQUAL(1, FIXED_TO_INT(val));
    val = -FIXED_ONE;
    TEST_ASSERT_EQUAL(-1, FIXED_TO_INT(val));
    val = INT_TO_FIXED(123);
    TEST_ASSERT_EQUAL(123, FIXED_TO_INT(val));

    // Test fixedMul
    // 1 * 1 = 1
    volatile short fixed_one_mul_raw = FIXED_ONE;
    volatile short fixed_half_mul_raw = FIXED_HALF;
    volatile short fixed_neg_one_mul_raw = (short)-FIXED_ONE;
    fixed12_4_t fixed_one_mul((short)fixed_one_mul_raw);
    fixed12_4_t fixed_half_mul((short)fixed_half_mul_raw);
    fixed12_4_t fixed_neg_one_mul((short)fixed_neg_one_mul_raw);
    TEST_ASSERT_EQUAL(FIXED_ONE, fixedMul(fixed_one_mul, fixed_one_mul));
    // 2 * 0.5 = 1
    TEST_ASSERT_EQUAL(FIXED_ONE, fixedMul(INT_TO_FIXED(2), FIXED_HALF));
    // -1 * 1 = -1
    TEST_ASSERT_EQUAL(-FIXED_ONE, fixedMul(fixed_neg_one_mul, fixed_one_mul));
    // 0.5 * 0.5 = 0.25
    TEST_ASSERT_EQUAL(FIXED_ONE / 4, fixedMul(fixed_half_mul, fixed_half_mul));
    
    // Large multiplication (within Q12.4 range)
    // 30 * 30 = 900. (30 fits in Q12.4 ~ 480). 900 fits in Q12.4 (~14400)
    TEST_ASSERT_EQUAL(INT_TO_FIXED(900), fixedMul(INT_TO_FIXED(30), INT_TO_FIXED(30)));

    // Test fixedDiv
    // 1 / 1 = 1
    TEST_ASSERT_EQUAL(FIXED_ONE, fixedDiv(FIXED_ONE, FIXED_ONE));
    // 1 / 2 = 0.5
    TEST_ASSERT_EQUAL(FIXED_HALF, fixedDiv(FIXED_ONE, INT_TO_FIXED(2)));
    // 10 / 2 = 5
    TEST_ASSERT_EQUAL(INT_TO_FIXED(5), fixedDiv(INT_TO_FIXED(10), INT_TO_FIXED(2)));
    // 1 / 0.5 = 2
    TEST_ASSERT_EQUAL(INT_TO_FIXED(2), fixedDiv(FIXED_ONE, FIXED_HALF));
    
    // Limits of Q12.4 fixed point (short)
    // Max value is ~2047
    fixed12_4_t maxValVal = INT_TO_FIXED(2000);
    TEST_ASSERT_EQUAL(maxValVal, 32000);
    TEST_ASSERT_EQUAL(FIXED_TO_INT(maxValVal), 2000);
    
    // Min value
    fixed12_4_t minValVal = INT_TO_FIXED(-2000);
    TEST_ASSERT_EQUAL(minValVal, -32000); 
    TEST_ASSERT_EQUAL(FIXED_TO_INT(minValVal), -2000);

    // Test intermediate overflow protection
    // 1000 * 1.5 = 1500
    // 1000 fixed = 16000. 1.5 fixed = 24.
    // 16000 * 24 = 384,000 (exceeds 16-bit 32767).
    // Result 1500 fixed = 24000 (fits in 32767).
    TEST_ASSERT_EQUAL(INT_TO_FIXED(1500), fixedMul(INT_TO_FIXED(1000), INT_TO_FIXED(1) + FIXED_HALF));
}

#endif
