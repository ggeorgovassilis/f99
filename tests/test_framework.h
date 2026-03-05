#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

#include <stdio.h>
#include <stdlib.h>

#ifdef __VSCODE__

// IntelliSense parses unit tests with the workspace configuration defines.
// The real test build defines F99_TESTS via the build system, but the editor
// typically does not. Define it here so headers like graphics.h select the
// EGARamDevice-backed RenderGfx type while browsing tests.
#ifndef F99_TESTS
#define F99_TESTS 1
#endif

#undef va_start
#define va_start(p1, p2) ((void)0);

#undef va_end
#define va_end(p1) ((void)0);

#undef delay
#define delay(p1) ((void)0);

#endif

#define ANSI_COLOR_RED     "\x1b[31m"
#define ANSI_COLOR_GREEN   "\x1b[32m"
#define ANSI_COLOR_RESET   "\x1b[0m"

extern long tests_passed;
extern long tests_failed;

void print_test_summary();

#define TEST_ASSERT(condition) \
    do { \
        if (!(condition)) { \
            printf(ANSI_COLOR_RED "FAIL: %s:%d: %s" ANSI_COLOR_RESET "\n", __FILE__, __LINE__, #condition); \
            fflush(stdout); \
            tests_failed++; \
        } else { \
            tests_passed++; \
        } \
    } while (0)

#define TEST_ASSERT_EQUAL(expected, actual) \
    do { \
        if ((expected) != (actual)) { \
            printf(ANSI_COLOR_RED "FAIL: %s:%d: Expected %ld, got %ld" ANSI_COLOR_RESET "\n", __FILE__, __LINE__, (long)(expected), (long)(actual)); \
            tests_failed++; \
        } else { \
            tests_passed++; \
        } \
    } while (0)

#define TEST_ASSERT_NOT_EQUAL(expected, actual) \
    do { \
        if ((expected) == (actual)) { \
            printf(ANSI_COLOR_RED "FAIL: %s:%d: Expected anything but %ld, got %ld" ANSI_COLOR_RESET "\n", __FILE__, __LINE__, (long)(expected), (long)(actual)); \
            tests_failed++; \
        } else { \
            tests_passed++; \
        } \
    } while (0)

#define TEST_ASSERT_CLOSE(expected, actual, tolerance) \
    do { \
        long diff = (expected) - (actual); \
        if (diff < 0) diff = -diff; \
        if (diff > (tolerance)) { \
            printf(ANSI_COLOR_RED "FAIL: %s:%d: Expected %ld, got %ld (diff %ld > %ld)" ANSI_COLOR_RESET "\n", \
                __FILE__, __LINE__, (long)(expected), (long)(actual), diff, (long)(tolerance)); \
            tests_failed++; \
        } else { \
            tests_passed++; \
        } \
    } while (0)

#endif
