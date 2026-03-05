#include "render_device_test_helpers.h"

#include "ega_ram_device.h"

#include <assert.h>
#include <string.h>

void rd_clear(EGARamDevice &dev, uchar color) {
    assert(dev.m_pages != NULL);
    if (!dev.m_pages) {
        return;
    }

    const uchar c = (uchar)(color & 0x0F);
    for (uchar p = 0; p < 3; ++p) {
        for (ushort y = 0; y < dev.m_height; ++y) {
            memset(dev.m_pages[p][y], c, dev.m_width);
        }
    }
}

uchar rd_getPixel(const EGARamDevice &dev, ushort x, ushort y) {
    assert(dev.m_lines != NULL);
    assert(y < dev.m_height);
    assert(x < dev.m_width);

    if (!dev.m_lines || y >= dev.m_height || x >= dev.m_width) {
        return 0;
    }

    return (uchar)(dev.m_lines[y][x] & 0x0F);
}

unsigned long rd_computeFrameHash(const EGARamDevice &dev) {
    // DJB2
    unsigned long hash = 5381;
    assert(dev.m_lines != NULL);

    if (!dev.m_lines) {
        return 0;
    }

    for (ushort y = 0; y < dev.m_height; ++y) {
        const uchar *linePtr = dev.m_lines[y];
        for (ushort x = 0; x < dev.m_width; ++x) {
            hash = ((hash << 5) + hash) + linePtr[x];
        }
    }
    return hash;
}

unsigned int rd_computeRectHash(const EGARamDevice &dev, ushort x, ushort y,
                               ushort w, ushort h) {
    assert(dev.m_lines != NULL);
    assert(x < dev.m_width);
    assert(y < dev.m_height);
    assert((int)x + (int)w <= (int)dev.m_width);
    assert((int)y + (int)h <= (int)dev.m_height);

    if (!dev.m_lines || x >= dev.m_width || y >= dev.m_height ||
        (int)x + (int)w > (int)dev.m_width || (int)y + (int)h > (int)dev.m_height) {
        return 0;
    }

    // FNV-1a (16-bit-ish) as previously used by VirtualBufferDevice.
    unsigned int hash = 0x9DC5;

    for (ushort yy = y; yy < (ushort)(y + h); ++yy) {
        const uchar *linePtr = dev.m_lines[yy];
        for (ushort xx = x; xx < (ushort)(x + w); ++xx) {
            hash ^= linePtr[xx];
            hash *= 0x0193;
        }
    }

    return hash;
}
