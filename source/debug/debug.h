#ifndef DEBUG_H
#define DEBUG_H

/**
 * Debug module for Flight 99
 * Provides logging functionality via a text log file.
 * and timing utilities for performance measurement.
 */

/**
 * Logs a formatted message to F99.LOG (append).
 * Opens the file on first use, writes the formatted message, and flushes.
 * Uses printf-style format specifiers.
 *
 * @param format The format string (printf-style)
 * @param ... Variable arguments matching the format specifiers
 */
void logf(const char *format, ...);

/**
 * Closes the debug log file if it is open.
 */
void closeDebugLog();

/**
 * Starts the debug timer.
 * Call this before the code section you want to measure.
 *
 * @return The start time to pass to timer_end()
 */
unsigned long timer_start(void);

/**
 * Stops the debug timer and returns elapsed time.
 * Call this after the code section you want to measure.
 *
 * @param start_time The value returned by timer_start()
 * @return Elapsed time in milliseconds since timer_start() was called
 */
unsigned long timer_end(unsigned long start_time);

/**
 * Logs the average frames-per-second to the log file every ~4 seconds.
 * Call this once per frame.
 */
void logFps();

// Debug-only helper for diagnosing span/raster contract violations without
// putting heavy logging code into template headers (code size matters on DOS).
// whereId values are internal; see debug.cpp for mapping.
#ifdef DEBUG_LOGS
void debugSpanAssertFail(int whereId, int xl, int xr, int screenW);
#else
static inline void debugSpanAssertFail(int, int, int, int) {}
#endif

#ifdef DEBUG_LOGS
/**
 * Handles a failed assertion.
 * Logs the error and exits the program.
 *
 * @param file The source file where the assertion failed
 * @param line The line number where the assertion failed
 * @param condition The condition that failed
 * @param message Additional message
 */
void assert_handler(const char* file, int line, const char* condition, const char* message);

#define ASSERT(cond, msg) \
    if (!(cond)) { \
        assert_handler(__FILE__, __LINE__, #cond, msg); \
    }
#else
#define ASSERT(cond, msg) ((void)0)
#endif

#endif /* DEBUG_H */
