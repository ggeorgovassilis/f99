#ifndef TEST_UTILS_H
#define TEST_UTILS_H

#include "test_framework.h"
#include "../source/misc/utils.h"

void run_utils_tests() {
    printf("Running utils tests...\n");

    int c = 2, d = 1;
    cswap(c, d);
    TEST_ASSERT_EQUAL(1, c);
    TEST_ASSERT_EQUAL(2, d);

    int e = 1, f = 2;
    cswap(e, f);
    TEST_ASSERT_EQUAL(1, e);
    TEST_ASSERT_EQUAL(2, f);

    // clamp helpers
    TEST_ASSERT_EQUAL(5, clampi(5, 0, 10));
    TEST_ASSERT_EQUAL(0, clampi(-1, 0, 10));
    TEST_ASSERT_EQUAL(10, clampi(11, 0, 10));

    TEST_ASSERT_EQUAL((short)5, clamps((short)5, (short)0, (short)10));
    TEST_ASSERT_EQUAL((short)0, clamps((short)-1, (short)0, (short)10));
    TEST_ASSERT_EQUAL((short)10, clamps((short)11, (short)0, (short)10));

    TEST_ASSERT_EQUAL((short)7, clampi_long(7L, (short)0, (short)10));
    TEST_ASSERT_EQUAL((short)0, clampi_long(-123L, (short)0, (short)10));
    TEST_ASSERT_EQUAL((short)10, clampi_long(99999L, (short)0, (short)10));

    TEST_ASSERT_EQUAL(7L, clampl_long(7L, (short)0, (short)10));
    TEST_ASSERT_EQUAL(0L, clampl_long(-123L, (short)0, (short)10));
    TEST_ASSERT_EQUAL(10L, clampl_long(99999L, (short)0, (short)10));

    // template swap helpers
    {
        int x = 3;
        int y = 9;
        swapValues(x, y);
        TEST_ASSERT_EQUAL(9, x);
        TEST_ASSERT_EQUAL(3, y);
    }
    {
        int x = 9;
        int y = 3;
        cswap(x, y);
        TEST_ASSERT_EQUAL(3, x);
        TEST_ASSERT_EQUAL(9, y);
    }
    {
        int a0 = 111;
        int b0 = 222;
        cswapByKey(5, 2, a0, b0);
        TEST_ASSERT_EQUAL(222, a0);
        TEST_ASSERT_EQUAL(111, b0);
    }
}
#endif
