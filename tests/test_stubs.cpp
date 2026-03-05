#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>

#include "test_framework.h"
// Stubs for debug.h functions

void logf(const char *format, ...) {
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
}

unsigned long timer_start(void) {
    return 0;
}

unsigned long timer_end(unsigned long start_time) {
    (void)start_time;
    return 0;
}

void logFps() {
}

void assert_handler(const char* file, int line, const char* condition, const char* message) {
    printf("ASSERTION FAILED: %s:%d: %s - %s\n", file, line, condition, message);
    exit(1);
}
