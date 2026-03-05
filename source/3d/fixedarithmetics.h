#ifndef FIXEDARITHMETICS_H
#define FIXEDARITHMETICS_H
#include <assert.h>
#include "../misc/f99types.h"
#include "../misc/utils.h"
#include "../misc/vscodequirks.h"

#define FIXED_SHIFT 4
#define FIXED_ONE (1 << FIXED_SHIFT)        // 1.0 in fixed-point = 16
#define FIXED_HALF (1 << (FIXED_SHIFT - 1)) // 0.5 in fixed-point = 8
#define FIXED_QUARTER (1 << (FIXED_SHIFT - 2)) // 0.25 in fixed-point = 4

// Convert 28.4 fixed-point to integer pixel coordinate (truncating).
static inline short fixed28_4_to_int(fixed28_4_t x) { return (short)x.parts.integer; }

// Integer absolute value helpers.
// Keep these here so subsystems don't re-define their own labs/abs variants.
static inline long iabs_long(long v) { return (v < 0) ? -v : v; }
static inline short iabs_short(short v) { return (v < 0) ? -v : v; }

// Signed integer division with rounding-to-nearest.
// Precondition: den > 0.
static inline long divRoundNearest(long num, long den) {
    if (num >= 0) {
        return (num + (den >> 1)) / den;
    }
    return (num - (den >> 1)) / den;
}

// Manhattan distance (L1 norm) for Q12.4 components.
//
// Returns a Q28.4 fixed-point value whose raw representation is the sum of
// absolute raw Q12.4 components. This avoids overflow that would occur if the
// sum were computed in 16-bit.
static inline fixed28_4_t manhattanAbsRaw12_4_to_28_4(fixed12_4_t dx,
                                                     fixed12_4_t dy,
                                                     fixed12_4_t dz) {
    long ax = (long)dx.raw16();
    long ay = (long)dy.raw16();
    long az = (long)dz.raw16();
    if (ax < 0)
        ax = -ax;
    if (ay < 0)
        ay = -ay;
    if (az < 0)
        az = -az;
    return fixed28_4_t(ax + ay + az);
}

// Scales a raw Q28.4 vector down (power-of-two) so each component fits in a
// signed 16-bit Q12.4 raw range.
//
// This is primarily used for far-visible landmarks (e.g. mountains) so their
// direction remains stable even when their true view-space delta is too large
// to fit in Q12.4.
void scaleIntoFixed12_4(long rawX, long rawY, long rawZ, fixed12_4_t &outX,
                        fixed12_4_t &outY, fixed12_4_t &outZ, uchar &outShift);

// Q16.16 Fixed Point Helpers
// This format is used primarily for rasterization iterators where high sub-pixel precision is needed
// over a wide range.


// Angle type.
//
// We decouple angles from linear units.
// We use 16-bit binary angles (BRADS).
// - ANGLE_TURN = 65536 (conceptual, wraps to 0) = 360 degrees
// - 0x0000 = 0 degrees
// - 0x4000 = 90 degrees
// - 0x8000 = 180 degrees
//
// This allows smooth rotation regardless of the spatial coordinate system
// precision.

#define ANGLE_TURN 0x10000L // For calculations requiring full turn value
#define ANGLE_HALF_TURN 0x8000
#define ANGLE_QUARTER_TURN 0x4000

#define ANGLE_90 ANGLE_QUARTER_TURN
#define ANGLE_180 ANGLE_HALF_TURN
#define ANGLE_270 (ANGLE_HALF_TURN + ANGLE_QUARTER_TURN)

// Convert degrees to angle_t (BRADS).
// 360 degrees == 65536 BRADS (wraps to 0).
// Uses integer math with rounding to nearest.
static inline angle_t bradsFromDegrees(short degrees) {
    long d = (long)degrees;
    d %= 360L;
    if (d < 0)
        d += 360L;
    // Use rounding-to-nearest: +0.5 deg equivalent in BRADS.
    return (angle_t)((d * ANGLE_TURN + 180L) / 360L);
}

#define DEG_TO_ANGLE(deg) (bradsFromDegrees((deg)))

static inline fixed12_4_t INT_TO_FIXED(short x) {
    // Build via union parts rather than shifting.
    return fixed12_4_t(x, 0);
}

// Convert fixed point to int (truncating)
static inline short FIXED_TO_INT(fixed12_4_t x) {
	return x.parts.integer;
}

// assembly implementation of (short)(((long)a * b) >> FIXED_SHIFT);
// Operates on raw Q12.4 16-bit values.
extern inline short _fixedMul_asm(short a, short b);
#pragma aux _fixedMul_asm =                                                    \
    "imul dx"        /* DX:AX = A * B */                                       \
    "mov cl, 4"      /* Prepare generic shift count */                         \
    "shr ax, cl"     /* AX = AX >> 4 (unsigned shift of lower word) */         \
    "ror dx, cl"     /* Rotate DX right by 4, putting bottom nibble at top */  \
    "and dx, 0F000h" /* Mask out lower bits, keeping only the overflowed       \
                        nibble */                                              \
    "or  ax, dx"     /* Combine to form result */                              \
    parm[ax][dx] value[ax] modify exact [ax cl dx];

// Optimized assembly version for 8086
// Note: Hardcoded for FIXED_SHIFT = 4
static inline fixed12_4_t fixedMul(fixed12_4_t a, fixed12_4_t b) {
	return fixed12_4_t(_fixedMul_asm(a.raw16(), b.raw16()));
}

// assembly implementation of (short)(((long)a * b) >> 14);
// this is much faster than watcom's code.
extern inline short _fixedMul14_asm(short a, short b);
#pragma aux _fixedMul14_asm = \
    "imul dx"        /* DX:AX = A * B */             \
    "shl dx, 1"      /* DX <<= 1 */                  \
    "shl dx, 1"                                      \
    "rol ax, 1"      /* AX top bits to bottom */     \
    "rol ax, 1"                                      \
    "and ax, 3"      /* Keep bottom 2 bits */        \
    "or  ax, dx"     /* Combine */                   \
    parm[ax][dx] value[ax] modify exact [ax dx];

// Multiplication for Q12.4 x Q2.14 -> Q12.4
// Or Q2.14 x Q2.14 -> Q2.14
static inline short fixedMul14(short a, short b) {
    return _fixedMul14_asm(a, b);
}

// assembly implementation of (short)(((long)a * b) >> 10);
// This is used for int * Q2.14 -> Q12.4 conversions (see Object3D::rotateVector
// scaling and Cuboid/GroundSurface weak-perspective basis computation).
//
// IMPORTANT: This avoids Watcom's 32-bit multiply helper (__I4M) on 8086.
// We compute the full 32-bit IMUL result (DX:AX) then arithmetic-shift right
// by 10 using SAR/RCR pairs (unrolled).
extern inline short _fixedMul10_asm(short a, short b);
#pragma aux _fixedMul10_asm = \
    "imul dx"        /* DX:AX = A * B */ \
    "sar dx, 1"      /* >> 1 */          \
    "rcr ax, 1"                          \
    "sar dx, 1"      /* >> 2 */          \
    "rcr ax, 1"                          \
    "mov al, ah"     /* AL = AH (shift 8)*/ \
    "mov ah, dl"     /* AH = DL (shift 8)*/ \
    parm[ax][dx] value[ax] modify exact [ax dx];

// Convenience wrapper for int * Q2.14 -> Q12.4 (shift right by 10).
static inline fixed12_4_t fixedMul10(short i, fixed2_14_t m) {
    return fixed12_4_t(_fixedMul10_asm(i, (short)m));
}


// Absolute value of a fixed-point number
static inline fixed12_4_t fixedAbs(fixed12_4_t a) {
    short r = a.raw16();
    return (r < 0) ? fixed12_4_t((short)-r) : a;
}

// Fixed-point sin/cos using lookup table
fixed12_4_t fixedSin(angle_t angle);
fixed12_4_t fixedCos(angle_t angle);

// High precision sin/cos (Q2.14)
fixed2_14_t fixedSinHigh(angle_t angle);
fixed2_14_t fixedCosHigh(angle_t angle);

// Unsigned x Signed 16x16 -> high word (the "DX trick" with sign correction).
//
// Returns the high 16 bits of the signed product (a * b) where a is unsigned.
// After unsigned MUL, if b was negative, the unsigned interpretation added
// a * 65536 extra, so we subtract a from DX to correct.
// This avoids Watcom's __I4M 32-bit multiply helper entirely.
extern inline short _mulHiUS16(ushort a, short b);
#pragma aux _mulHiUS16 = \
    "mov  cx, ax"    /* CX = a (save)                   */ \
    "mov  bx, dx"    /* BX = b (save sign)              */ \
    "mul  dx"        /* DX:AX = a * (unsigned)b         */ \
    "add  bx, bx"   /* CF = sign bit of b              */ \
    "sbb  bx, bx"   /* BX = 0 if b>=0, -1 if b<0       */ \
    "and  bx, cx"   /* BX = a if b<0, else 0            */ \
    "sub  dx, bx"   /* correct DX for signed result     */ \
    "mov  ax, dx"   /* return high word                 */ \
    parm[ax][dx] value[ax] modify exact [ax bx cx dx];

// Signed 16x16 -> low word only. IMUL discards DX; we keep AX.
extern inline short _imulLo16(short a, short b);
#pragma aux _imulLo16 = \
    "imul dx" \
    parm[ax][dx] value[ax] modify exact [ax dx];

// Signed division of 32-bit (DX:AX) by 16-bit. Returns 16-bit quotient (AX).
// WARNING: Faults on overflow (if quotient > 32767 or < -32768)
// On 8086, IDIV takes ~150-170 clocks.
// Using standard C / operator for long/short often promotes to long/long which invokes library helper.
extern inline short div32_16(long dividend, short divisor);
#pragma aux div32_16 = \
    "idiv bx" \
    parm [dx ax] [bx] value [ax] modify exact [ax dx];

// Divide two fixed-point numbers.
// Precondition: b != 0.
static inline fixed12_4_t fixedDiv(fixed12_4_t a, fixed12_4_t b) {
	assert(b.raw16() != 0);
    return div32_16((long)a.raw16() << FIXED_SHIFT, b.raw16());
//	return fixed12_4_t((short)(((long)a.raw16() << FIXED_SHIFT) / (long)b.raw16()));
}

// Clamp a signed long to the representable range of Q12.4 stored in a 16-bit
// fixed12_4_t. This prevents overflow/wrap when intermediate view-space values
// exceed the short range.
static inline fixed12_4_t clampFixed12_4(long v) {
    if (v < -32768L)
        return fixed12_4_t((short)0x8000);
    if (v > 32767L)
        return fixed12_4_t((short)32767);
    return fixed12_4_t((short)v);
}

// Project a Q12.4 view-space coordinate to screen pixels using Q16.16 scale.
// Used in weak-perspective projection: pixel = (scale * v) >> 16.
// The scale factor is typically (focalLength << 16) / depth.
//
// Optimized: decomposes the 32x16 multiply into two 16x16 multiplies to
// avoid Watcom's __I4M 32-bit multiply library helper on 8086.
//
//   (scale * v) >> 16
//   = ((scaleHi * 65536 + scaleLo) * v) >> 16
//   = scaleHi * v  +  (scaleLo * v) >> 16
//
// scaleHi * v: only the low word matters (IMUL, keep AX).
// (scaleLo * v) >> 16: the "DX trick" — after MUL the high word is already
//   in DX, with sign correction for negative v.
static inline short projectScaledToPixels(fixed16_16_t scale, fixed12_4_t v) {
    const short fracHi = _mulHiUS16(scale.parts.frac, v.raw16());
    const short intLo  = _imulLo16(scale.parts.integer, v.raw16());
    return clampShort((long)intLo + (long)fracHi);
}

static inline fixed28_4_t INT_TO_FIXED28_4(short x) {
    return fixed28_4_t((long)x, (uchar)0);
}

static inline bool fixed12_4_try_from_fixed28_4(fixed28_4_t v,
                                               fixed12_4_t &out) {
    // fixed12_4_t stores the raw Q12.4 value in a signed 16-bit short.
    // fixed28_4_t stores the raw Q28.4 value in a signed 32-bit long.
    // Both use the same 4 fractional bits, so conversion is a range check + cast.
    if (v.raw32() < -32768L || v.raw32() > 32767L) {
        return false;
    }
	out.setRaw16((short)v.raw32());
    return true;
}


#endif
