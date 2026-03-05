#include <stdio.h>
#include <stdlib.h>
#include "test_framework.h"
#include "test_group_a.h"
#include "test_group_b.h"
#include "test_group_c.h"
#include <io.h>

long tests_passed = 0;
long tests_failed = 0;

static void cleanup() { fflush(stdout); }

void print_test_summary() {
    printf("\nTest Summary:\n");
    printf("Passed: %ld\n", tests_passed);
    printf("Failed: %ld\n", tests_failed);
    if (tests_failed > 0) {
        printf(ANSI_COLOR_RED "SOME TESTS FAILED" ANSI_COLOR_RESET "\n");
    } else {
        printf(ANSI_COLOR_GREEN "ALL TESTS PASSED" ANSI_COLOR_RESET "\n");
    }
    fflush(stdout);
}

int main() {
    dup2(fileno(stdout), fileno(stderr));

    atexit(cleanup);
    printf("Starting F99 Tests\n");
    fflush(stdout);
    run_test_group_a();
    run_test_group_b();
    run_test_group_c();
    print_test_summary();
    fflush(stdout);
    fflush(stderr);

    return tests_failed > 0 ? 1 : 0;
}
