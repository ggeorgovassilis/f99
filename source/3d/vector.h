#ifndef VECTOR_H
#define VECTOR_H

#include "fixedarithmetics.h"

struct Vector3 {
    fixed12_4_t x, y, z;
    Vector3();
    Vector3(short x, short y, short z);
};

// High-range world-space vector (Q28.4). Same 4-bit fractional precision as
// Vector3, but much larger range.
struct Vector3L {
    fixed28_4_t x, y, z;
    Vector3L();
    Vector3L(short x, short y, short z);
    Vector3L(fixed28_4_t x, fixed28_4_t y, fixed28_4_t z);
    Vector3L(const Vector3 &v);
};


struct Vector3s {
    short x, y, z;
    Vector3s();
    Vector3s(short x, short y, short z);
};
#endif
