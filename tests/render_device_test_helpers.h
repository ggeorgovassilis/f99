#ifndef RENDER_DEVICE_TEST_HELPERS_H
#define RENDER_DEVICE_TEST_HELPERS_H

#include "../source/misc/f99types.h"

class EGARamDevice;

// Test-only helpers for reading/verifying the rendered framebuffer.
// Kept as free functions so the Device concept stays minimal.

void rd_clear(EGARamDevice &dev, uchar color);

uchar rd_getPixel(const EGARamDevice &dev, ushort x, ushort y);

unsigned long rd_computeFrameHash(const EGARamDevice &dev);

unsigned int rd_computeRectHash(const EGARamDevice &dev, ushort x, ushort y,
                                ushort w, ushort h);

#endif
