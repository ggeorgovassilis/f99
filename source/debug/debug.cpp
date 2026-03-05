#include "debug.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <assert.h>
#include "../misc/watcom_compat.h"
#include "../misc/vscodequirks.h"
#include "statcounters.h"

static FILE *logFile = NULL;

// Static initializer - runs when the module is loaded
static time_t programStartTime = time(NULL);

#define FPS_LOG_INTERVAL_MS 2000
#define LOG_BUFFER_SIZE 256

// Keep the log scratch buffer out of the stack.
// With aggressive inlining/optimizations, stack spills can grow enough on 8086
// that a per-call 256B local buffer becomes risky.
struct LogScratch {
    unsigned int guardA;
    char buffer[LOG_BUFFER_SIZE];
    unsigned int guardB;
};

static LogScratch g_logScratch;

static void vlogf_internal(int doFlush, const char *format, va_list args) {

    if (logFile == NULL) {
        logFile = fopen("F99.LOG", "at");
        if (logFile == NULL) {
            // Failed to open log file, print to stdout and continue (don't crash)
            printf("Log failed (F99.LOG open error): %s\n", format);
            return;
        }
    }

    // Calculate timestamp delta
    time_t currentTime = time(NULL);
    long delta = (long)(currentTime - programStartTime);

    g_logScratch.guardA = 0xA55Au;
    g_logScratch.guardB = 0x5AA5u;
    memset(g_logScratch.buffer, 0, LOG_BUFFER_SIZE);

    F99_VSNPRINTF(g_logScratch.buffer, LOG_BUFFER_SIZE, format, args);
    g_logScratch.buffer[LOG_BUFFER_SIZE - 1] = '\0'; // Ensure null termination

#ifdef DEBUG_LOG_GUARDS
    if (g_logScratch.guardA != 0xA55Au || g_logScratch.guardB != 0x5AA5u) {
        // If the formatter overwrote the buffer, bail out loudly.
        // Printing to stderr is best-effort; even if it fails, exit prevents
        // continued execution with corrupted state.
        fprintf(stderr, "LOGF GUARD CORRUPTION: format='%s'\n", format);
        fflush(stderr);
        exit(2);
    }
#endif

    // Log timestamp delta (4 digits, zero-padded) followed by the message
    fprintf(logFile, "[%04ld] %s\r\n", delta, g_logScratch.buffer);
    if (doFlush) {
        fflush(logFile);
    }

}

static void logfNoFlush(const char *format, ...) {
    va_list args;
    va_start(args, format);
    vlogf_internal(0, format, args);
    va_end(args);
}

void closeDebugLog() {
    if (logFile) {
        fclose(logFile);
        logFile = NULL;
    }
}

/**
 * Logs a formatted message to F99.LOG (append).
 * Opens the file once and keeps it open.
 * Uses printf-style format specifiers.
 *
 * @param format The format string (printf-style)
 * @param ... Variable arguments matching the format specifiers
 */
void logf(const char *format, ...) {
    #ifdef DEBUG_LOGS
    va_list args;
    va_start(args, format);
    vlogf_internal(1, format, args);
    va_end(args);
    #else
    (void)format;
    #endif
}

/**
 * Starts the debug timer.
 * Call this before the code section you want to measure.
 *
 * @return The start time to pass to timer_end()
 */
unsigned long timer_start(void) { return (unsigned long)clock(); }

/**
 * Stops the debug timer and returns elapsed time.
 * Call this after the code section you want to measure.
 *
 * @param start_time The value returned by timer_start()
 * @return Elapsed time in milliseconds since timer_start() was called
 */
unsigned long timer_end(unsigned long start_time) {
    clock_t end_time = clock();
    clock_t elapsed = end_time - (clock_t)start_time;

    /* Convert to milliseconds: (elapsed * 1000) / CLOCKS_PER_SEC */
    return (unsigned long)((elapsed * 1000UL) / CLOCKS_PER_SEC);
}

/**
 * Logs the average frames-per-second to the log file every ~4 seconds.
 * Call this once per frame.
 */
void logFps() {
    static unsigned long lastTimestamp = 0;
    static unsigned long frameCount = 0;
    static unsigned long minFps100 = 0;
    static unsigned long maxFps100 = 0;
    static int haveFps = 0;
    frameCount++;
    if (lastTimestamp == 0) {
        lastTimestamp = timer_start();
        return;
    }
    unsigned long interval = timer_end(lastTimestamp);
    if (interval >= FPS_LOG_INTERVAL_MS) {
        // Avoid floating point: compute FPS * 100 (two decimals).
        // fps100 = (frameCount / (interval_ms / 1000)) * 100
        //       = frameCount * 100000 / interval_ms
        unsigned long fps100 = 0;
        if (interval > 0) {
            fps100 = (unsigned long)(((unsigned long long)frameCount * 100000ULL) /
                                     (unsigned long long)interval);
        }

        if (!haveFps) {
            minFps100 = fps100;
            maxFps100 = fps100;
            haveFps = 1;
        } else {
            if (fps100 < minFps100)
                minFps100 = fps100;
            if (fps100 > maxFps100)
                maxFps100 = fps100;
        }

        logfNoFlush("FPS: %lu.%02lu (min: %lu.%02lu, max: %lu.%02lu)",
                    fps100 / 100UL, fps100 % 100UL, minFps100 / 100UL,
                    minFps100 % 100UL, maxFps100 / 100UL, maxFps100 % 100UL);

        char statsLine[160];
        g_stats.cullStats(statsLine, (unsigned int)sizeof(statsLine));
        logfNoFlush("%s", statsLine);
        g_stats.spatialGridStats(statsLine, (unsigned int)sizeof(statsLine));
        logfNoFlush("%s", statsLine);
        g_stats.resetAll();

        // Flush once per FPS report to avoid stalling on multiple DOS flushes.
        if (logFile) {
            fflush(logFile);
        }

        // IMPORTANT: Take the new timestamp *after* logging.
        // Otherwise, the next interval includes the time spent in logf/fflush
        // but starts with frameCount reset, which makes FPS appear to drop
        // over time even if the renderer workload is constant.
        lastTimestamp = timer_start();
        frameCount = 0;
    }
}

#ifdef DEBUG_LOGS
void assert_handler(const char *file, int line, const char *condition,
                    const char *message) {
    logf("ASSERTION FAILED: %s\nFile: %s, Line: %d\nMessage: %s\n", condition,
         file, line, message);
    // Also print to stderr/stdout just in case
    fprintf(stderr, "ASSERTION FAILED: %s\nFile: %s, Line: %d\nMessage: %s\n",
            condition, file, line, message);
    exit(1);
}

#endif
