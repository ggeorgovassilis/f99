#ifndef RECTANGLE_H
#define RECTANGLE_H

#include "f99types.h"

// Rectangle in screen-space pixels.
// Convention: (x, y) is the top-left corner; (width, height) are extents in
// pixels. A rectangle covers the half-open area:
//   X in [x, x + width)
//   Y in [y, y + height)
struct Rectangle {
    ushort x;
    ushort y;
    ushort width;
    ushort height;
};

#endif
