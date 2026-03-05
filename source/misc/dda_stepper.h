#ifndef DDA_STEPPER_H
#define DDA_STEPPER_H

#include <assert.h>
#include "../misc/f99types.h"
#include "../misc/vscodequirks.h"

// DDA (Digital Differential Analyzer) edge stepper using 16.16 fixed-point.
//
// Replaces the Bresenham stepper for polygon scan-conversion.  Each scanline
// step is a single 32-bit addition (ADD low + ADC high on the 8086) with
// no branches, error terms, or sign-mask hacks.
//
// Setup: one signed 32/16 division to compute the per-scanline step.
// Per-step: x.raw += step.raw          (2 instructions on 8086)
// Integer x: x.intPart()               (just read the high word — free)
//
// Rounding strategy: truncation toward negative infinity (floor).
// DDA is inherently approximate, so pixel-perfect results are not required.

struct DDAStep16 {
    fixed16_16_t x;    // current x position (16.16 fixed-point)
    fixed16_16_t step; // per-scanline increment (16.16 fixed-point)

    // Initialise from integer x and slope dx/dy (dy must be > 0).
    inline void init(short x0, short dx, short dy) {
        assert(dy > 0);
        x.setParts(x0, 0);
        step.setRaw32(((long)dx << 16) / (long)dy);
    }

    // Advance one scanline.
    inline void stepOnce() {
        x += step;
    }

    // Advance n scanlines. Intended for setup/clipping paths.
    inline void advance(int n) {
        if (n <= 0)
            return;
        x.setRaw32(x.raw32() + step.raw32() * (long)n);
    }

    // Initialise from long numerator/denominator slope (den > 0).
    inline void initFromLong(short x0, long slopeNum, long slopeDen);

    // Return the integer x coordinate (floor).
    inline short xInt() const { return x.intPart(); }
};

// Initialise a DDA edge stepper.
// x0: starting integer x coordinate.
// dx: total x displacement (signed).
// dy: total y displacement (must be > 0).
static inline void initDDA16(DDAStep16 &s, short x0, short dx, short dy) {
    s.init(x0, dx, dy);
}

// Advance one scanline.
static inline void stepOnceDDA16(DDAStep16 &s) {
    s.stepOnce();
}

// Advance n scanlines.  Intended for setup/clipping paths (cold).
static inline void advanceDDA16(DDAStep16 &s, int n) {
    s.advance(n);
}

// Compute num/den as a 16.16 fixed-point value, safely handling large
// numerators that would overflow a naive (num << 16) / den.
// Precondition: den > 0.
static inline fixed16_16_t divToFixed16_16(long num, long den) {
    assert(den > 0);
    long q = num / den;
    long r = num - q * den;
    // Reduce |r| and den equally to keep (|r| << 16) within 32-bit range.
    long absR = (r >= 0) ? r : -r;
    long d = den;
    while (absR > 0x7FFFL) {
        absR >>= 1;
        d >>= 1;
    }
    if (d == 0)
        d = 1;
    long frac = (absR << 16) / d;
    if (r < 0)
        frac = -frac;
    fixed16_16_t result;
    result.setRaw32((q << 16) + frac);
    return result;
}

// Initialise a DDA stepper from long numerator/denominator.
// Use when the slope comes from 32-bit line-equation coefficients
// (e.g. horizon) where (num << 16) would overflow.
// x0: starting integer x. slopeNum: signed long numerator. slopeDen: long > 0.
static inline void initDDA16FromLong(DDAStep16 &s, short x0,
                                     long slopeNum, long slopeDen) {
    s.initFromLong(x0, slopeNum, slopeDen);
}

inline void DDAStep16::initFromLong(short x0, long slopeNum, long slopeDen) {
    assert(slopeDen > 0);
    x.setParts(x0, 0);
    step = divToFixed16_16(slopeNum, slopeDen);
}

#endif // DDA_STEPPER_H
