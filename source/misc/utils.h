#ifndef F99_UTILS_H
#define F99_UTILS_H
#include <string.h>

// Swap helpers.
// - Header-only and intended to inline in hot code.
// - C++98-friendly; avoids <algorithm>.

template <class T>
static inline void swapValues(T &a, T &b) {
    T tmp = a;
    a = b;
    b = tmp;
}

// Conditional swap: swaps only when a > b.
template <class T>
static inline void cswap(T &a, T &b) {
    if (a > b)
        swapValues(a, b);
}

// Conditional swap with an external key (useful for swapping indices based on
// comparing associated values).
template <class Key, class T>
static inline void cswapByKey(const Key &keyA, const Key &keyB, T &a, T &b) {
    if (keyA > keyB)
        swapValues(a, b);
}

static inline int clampi(int v, int lo, int hi) {
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

static inline short clamps(short v, short lo, short hi) {
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

static inline short clampi_long(long v, short lo, short hi) {
    if (v < (long)lo)
        return lo;
    if (v > (long)hi)
        return hi;
    return (int)v;
}

static inline long clampl_long(long v, short lo, short hi) {
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

static inline short clampShort(long x) {
    if (x < -16000)
        return -16000;
    if (x > 16000)
        return 16000;
    return (short)x;
}


#endif
