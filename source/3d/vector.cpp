#include "vector.h"
#include "fixedarithmetics.h"

Vector3::Vector3() : x(0), y(0), z(0) {}

// Constructors
Vector3::Vector3(short x, short y, short z) 
    : x(INT_TO_FIXED(x)), y(INT_TO_FIXED(y)), z(INT_TO_FIXED(z)) {}

Vector3L::Vector3L() : x(0), y(0), z(0) {}

Vector3L::Vector3L(short x_, short y_, short z_)
        : x((long)x_, (uchar)0),
            y((long)y_, (uchar)0),
            z((long)z_, (uchar)0) {}

Vector3L::Vector3L(fixed28_4_t x_, fixed28_4_t y_, fixed28_4_t z_)
    : x(x_), y(y_), z(z_) {}

Vector3L::Vector3L(const Vector3 &v)
    : x((long)v.x), y((long)v.y), z((long)v.z) {}

Vector3s::Vector3s() : x(0), y(0), z(0) {}

Vector3s::Vector3s(short x, short y, short z) 
    : x(x), y(y), z(z) {}
