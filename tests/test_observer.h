#ifndef TEST_OBSERVER_H
#define TEST_OBSERVER_H

#include "test_framework.h"
#include "../source/3d/observer.h"

void test_observer_initialization() {
    Observer obs;
    TEST_ASSERT_EQUAL(0, obs.getPosition().x);
    TEST_ASSERT_EQUAL(0, obs.getPosition().y);
    TEST_ASSERT_EQUAL(0, obs.getPosition().z);

    Vector3L pos(10, 20, 30);
    // Use valid angle constants for testing.
    // Note: INT_TO_FIXED(1) would be a full turn (0 in 16-bit angle_t), which confuses expectation checks
    Observer obs2;
    obs2.setPosition(pos);
    obs2.setYaw(ANGLE_90);
    obs2.setPitch(ANGLE_180);
    TEST_ASSERT_EQUAL(INT_TO_FIXED28_4(10), obs2.getPosition().x);
    TEST_ASSERT_EQUAL(INT_TO_FIXED28_4(20), obs2.getPosition().y);
    TEST_ASSERT_EQUAL(INT_TO_FIXED28_4(30), obs2.getPosition().z);
    TEST_ASSERT_EQUAL(ANGLE_90, obs2.getYaw());
    TEST_ASSERT_EQUAL(ANGLE_180, obs2.getPitch());
    
    printf("Observer Initialization passed\n");
}

void test_observer_view_matrix_identity() {
    Observer obs; // 0,0,0 pos, 0 yaw, 0 pitch
    const Matrix3x3HP mat = obs.getViewMatrixHP();
    const long ONE14 = 16384L; // 1.0 in Q2.14

    // Should be identity
    TEST_ASSERT_CLOSE(ONE14, mat.m[0][0], 2);
    TEST_ASSERT_EQUAL(0, mat.m[0][1]);
    TEST_ASSERT_EQUAL(0, mat.m[0][2]);
    
    TEST_ASSERT_EQUAL(0, mat.m[1][0]);
    TEST_ASSERT_CLOSE(ONE14, mat.m[1][1], 2);
    TEST_ASSERT_EQUAL(0, mat.m[1][2]);

    TEST_ASSERT_EQUAL(0, mat.m[2][0]);
    TEST_ASSERT_EQUAL(0, mat.m[2][1]);
    TEST_ASSERT_CLOSE(ONE14, mat.m[2][2], 2);

    printf("Observer View Matrix (Identity) passed\n");
}

void test_observer_view_matrix_yaw_90() {
    // Yaw 90 degrees (ANGLE_90)
    Observer obs;
    obs.setYaw(ANGLE_90);
    const Matrix3x3HP mat = obs.getViewMatrixHP();
    const long ONE14 = 16384L; // 1.0 in Q2.14

    // Ry(90) = [ 0  0 -1  0 ]
    //          [ 0  1  0  0 ]
    //          [ 1  0  0  0 ]
    //          [ 0  0  0  1 ]
    
    // Cos(90) = 0, Sin(90) = 1
    
    TEST_ASSERT_CLOSE(0, mat.m[0][0], 128);
    TEST_ASSERT_CLOSE(-ONE14, mat.m[0][2], 128);
    
    TEST_ASSERT_CLOSE(ONE14, mat.m[2][0], 128);
    TEST_ASSERT_CLOSE(0, mat.m[2][2], 128);

    printf("Observer View Matrix (Yaw 90) passed\n");
}

void test_observer_view_matrix_pitch_90() {
    // Pitch 90 degrees (ANGLE_90)
    Observer obs;
    obs.setPitch(ANGLE_90);
    const Matrix3x3HP mat = obs.getViewMatrixHP();
    const long ONE14 = 16384L; // 1.0 in Q2.14

    // Rx(90) = [ 1  0   0   0 ]
    //          [ 0  0   1   0 ]
    //          [ 0 -1   0   0 ]
    //          [ 0  0   0   1 ]

    TEST_ASSERT_CLOSE(0, mat.m[1][1], 128);
    TEST_ASSERT_CLOSE(ONE14, mat.m[1][2], 128);
    
    TEST_ASSERT_CLOSE(-ONE14, mat.m[2][1], 128);
    TEST_ASSERT_CLOSE(0, mat.m[2][2], 128);

    printf("Observer View Matrix (Pitch 90) passed\n");
}

void test_observer_view_matrix_roll_not_reversed_by_yaw_180() {
    // Regression test:
    // When yaw turns 180 degrees, roll input should not flip direction.
    // For a small positive roll, the world up vector in view space (row 1)
    // should have a negative X component regardless of yaw.

    const angle_t roll11 = (angle_t)((11L * ANGLE_TURN) / 360L);

    Observer obsYaw0;
    obsYaw0.setRoll(roll11);
    const Matrix3x3HP m0 = obsYaw0.getViewMatrixHP();
    TEST_ASSERT(m0.m[1][0] < 0);
    TEST_ASSERT(m0.m[1][1] > 0);

    Observer obsYaw180;
    obsYaw180.setYaw(ANGLE_180);
    obsYaw180.setRoll(roll11);
    const Matrix3x3HP m180 = obsYaw180.getViewMatrixHP();
    TEST_ASSERT(m180.m[1][0] < 0);
    TEST_ASSERT(m180.m[1][1] > 0);

    printf("Observer View Matrix (Roll invariant under yaw 180) passed\n");
}

void run_observer_tests() {
    printf("Running observer tests...\n");
    test_observer_initialization();
    test_observer_view_matrix_identity();
    test_observer_view_matrix_yaw_90();
    test_observer_view_matrix_pitch_90();
    test_observer_view_matrix_roll_not_reversed_by_yaw_180();
}

#endif
