#include "fixedarithmetics.h"

#include <assert.h>
#include "../misc/vscodequirks.h"

// Sin lookup table for 0-90 degrees (257 entries for indices 0-256)
// Values are in 12.4 fixed-point (max value 16)
// The table itself is indexed 0..256 for 0..90 degrees (quarter-wave).
// At runtime, we map 16-bit BRADS (0..65535 = 0..360 degrees) to a 10-bit
// index space (0..1023) using the top 10 bits.
//
// Each value was computed as: (fixed_t)(sin(i * PI / 512) * 16)
// where i is the table index (0-256), representing angle = i * 90 / 256 degrees
//
// Note: Cannot use a macro with sin() because Watcom evaluates it at runtime
// during static initialization, which hangs in DOS.
//
static const fixed12_4_t sinTable[257] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 
    1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 
    4, 4, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 6, 
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7, 
    7, 7, 7, 7, 7, 7, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 
    8, 8, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 10, 
    10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 11, 11, 11, 11, 
    11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 11, 12, 12, 12, 12, 12, 
    12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 13, 13, 13, 13, 13, 
    13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 13, 14, 14, 
    14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 14, 
    14, 14, 14, 14, 14, 14, 14, 14, 15, 15, 15, 15, 15, 15, 15, 15, 
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 16, 16 
};

// Angle is in "turns" where ANGLE_TURN = 360 degrees.
// Returns sin in fixed-point 12.4 format.
fixed12_4_t fixedSin(angle_t angle) {
    // Normalize angle to 0-1023 (0-360 degrees mapped to 10-bit range)
    short idx = (short)((angle >> 6) & 1023);  // Use top 10 bits of BRADS (0..1023)
    
    short local = idx & 255;
    if (idx & 256) {
        local = 256 - local;
    }
    
    fixed12_4_t val = sinTable[local];
    
    if (idx & 512) {
        val = -val;
    }
    
    return val;
}

fixed12_4_t fixedCos(angle_t angle) {
    return fixedSin(angle + ANGLE_90);  // cos(x) = sin(x + 90 degrees)
}
// Q2.14 Sine Table (generated)
static const fixed2_14_t sinTableHigh[257] = {
    0, 101, 201, 302, 402, 503, 603, 704, 804, 904, 1005, 1105, 1205, 1306, 1406, 
    1506, 1606, 1706, 1806, 1906, 2006, 2105, 2205, 2305, 2404, 2503, 2603, 2702, 2801, 
    2900, 2999, 3098, 3196, 3295, 3393, 3492, 3590, 3688, 3786, 3883, 3981, 4078, 4176, 
    4273, 4370, 4467, 4563, 4660, 4756, 4852, 4948, 5044, 5139, 5235, 5330, 5425, 5520, 
    5614, 5708, 5803, 5897, 5990, 6084, 6177, 6270, 6363, 6455, 6547, 6639, 6731, 6823, 
    6914, 7005, 7096, 7186, 7276, 7366, 7456, 7545, 7635, 7723, 7812, 7900, 7988, 8076, 
    8163, 8250, 8337, 8423, 8509, 8595, 8680, 8765, 8850, 8935, 9019, 9102, 9186, 9269, 
    9352, 9434, 9516, 9598, 9679, 9760, 9841, 9921, 10001, 10080, 10159, 10238, 10316, 
    10394, 10471, 10549, 10625, 10702, 10778, 10853, 10928, 11003, 11077, 11151, 11224, 
    11297, 11370, 11442, 11514, 11585, 11656, 11727, 11797, 11866, 11935, 12004, 12072, 
    12140, 12207, 12274, 12340, 12406, 12472, 12537, 12601, 12665, 12729, 12792, 12854, 
    12916, 12978, 13039, 13100, 13160, 13219, 13279, 13337, 13395, 13453, 13510, 13567, 
    13623, 13678, 13733, 13788, 13842, 13896, 13949, 14001, 14053, 14104, 14155, 14206, 
    14256, 14305, 14354, 14402, 14449, 14497, 14543, 14589, 14635, 14680, 14724, 14768, 
    14811, 14854, 14896, 14937, 14978, 15019, 15059, 15098, 15137, 15175, 15213, 15250, 
    15286, 15322, 15357, 15392, 15426, 15460, 15493, 15525, 15557, 15588, 15619, 15649, 
    15679, 15707, 15736, 15763, 15791, 15817, 15843, 15868, 15893, 15917, 15941, 15964, 
    15986, 16008, 16029, 16049, 16069, 16088, 16107, 16125, 16143, 16160, 16176, 16192, 
    16207, 16221, 16235, 16248, 16261, 16273, 16284, 16295, 16305, 16315, 16324, 16332, 
    16340, 16347, 16353, 16359, 16364, 16369, 16373, 16376, 16379, 16381, 16383, 16384, 
    16384
};

// Helper for interpolated sine lookup
static inline fixed2_14_t getSinEntryHigh(int idx) {
    idx &= 1023;
    short local = idx & 255;
    if (idx & 256) {
        local = 256 - local;
    }
    
    fixed2_14_t val = sinTableHigh[local];
    
    if (idx & 512) {
        val = -val;
    }
    
    return val;
}

fixed2_14_t fixedSinHigh(angle_t angle) {
    // Top 10 bits correspond to table index (0..1023)
    short idx = (short)((angle >> 6) & 1023);
    
    // Bottom 6 bits correspond to interpolation factor (0..63)
    short frac = (short)(angle & 63);

    fixed2_14_t v1 = getSinEntryHigh(idx);
    
    // Optimization: if frac is 0, we don't need to interpolate
    if (frac == 0) return v1;

    fixed2_14_t v2 = getSinEntryHigh(idx + 1);

    // Linear interpolation: v1 + (v2 - v1) * frac / 64
    // (v2 - v1) fits in short. * frac fits in long (or int on 32-bit but on 16-bit need long)
    // On 8086 long is slow?
    // v2 - v1 is max ~100. 100 * 64 = 6400. This fits in 16-bit signed integer (short).
    // So we can use integer math.
    
    short diff = (short)(v2 - v1);
    return fixed2_14_t((short)(v1.raw16() + (short)((diff * frac) >> 6)));
}

fixed2_14_t fixedCosHigh(angle_t angle) {
    return fixedSinHigh(angle + ANGLE_90);
}

static inline long max3_long(long a, long b, long c) {
    long m = (a > b) ? a : b;
    return (m > c) ? m : c;
}

void scaleIntoFixed12_4(long rawX, long rawY, long rawZ, fixed12_4_t &outX,
                        fixed12_4_t &outY, fixed12_4_t &outZ, uchar &outShift) {
    long ax = iabs_long(rawX);
    long ay = iabs_long(rawY);
    long az = iabs_long(rawZ);
    long maxAbs = max3_long(ax, ay, az);

    short shift = 0;
    while (maxAbs > 32767L && shift < 16) {
        maxAbs >>= 1;
        ++shift;
    }

    outShift = (uchar)shift;

    if (shift > 0) {
        rawX >>= shift;
        rawY >>= shift;
        rawZ >>= shift;
    }

    if (rawX < -32768L)
        rawX = -32768L;
    else if (rawX > 32767L)
        rawX = 32767L;
    if (rawY < -32768L)
        rawY = -32768L;
    else if (rawY > 32767L)
        rawY = 32767L;
    if (rawZ < -32768L)
        rawZ = -32768L;
    else if (rawZ > 32767L)
        rawZ = 32767L;

    outX.setRaw16((short)rawX);
    outY.setRaw16((short)rawY);
    outZ.setRaw16((short)rawZ);
}
