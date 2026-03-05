#include "ega_ram_device.h"

#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "../source/misc/vscodequirks.h"

EGARamDevice::EGARamDevice(ushort w, ushort h)
        : m_width(w), m_height(h), m_lines(0), m_pages(0), m_currentColor(0),
            m_currentLine(0), m_drawPage(0) {
    m_pages = (uchar ***)malloc(sizeof(uchar **) * 3);
    assert(m_pages != NULL);

    // Page 0 backing store.
    m_pages[0] = (uchar **)malloc(sizeof(uchar *) * m_height);
    assert(m_pages[0] != NULL);
    for (ushort y = 0; y < m_height; ++y) {
        m_pages[0][y] = (uchar *)malloc(m_width);
        assert(m_pages[0][y] != NULL);
        memset(m_pages[0][y], 0, m_width);
    }

    // Page 1 shares page 0 backing store (legacy test behavior).
    m_pages[1] = (uchar **)malloc(sizeof(uchar *) * m_height);
    assert(m_pages[1] != NULL);
    for (ushort y = 0; y < m_height; ++y) {
        m_pages[1][y] = m_pages[0][y];
    }

    // Page 2 has its own backing store for tinyfont cache.
    m_pages[2] = (uchar **)malloc(sizeof(uchar *) * m_height);
    assert(m_pages[2] != NULL);
    for (ushort y = 0; y < m_height; ++y) {
        m_pages[2][y] = (uchar *)malloc(m_width);
        assert(m_pages[2][y] != NULL);
        memset(m_pages[2][y], 0, m_width);
    }

    m_lines = m_pages[0];
}

EGARamDevice::~EGARamDevice() {
    if (m_pages) {
        if (m_pages[0]) {
            for (ushort y = 0; y < m_height; ++y) {
                if (m_pages[0][y]) {
                    free(m_pages[0][y]);
                }
            }
            free(m_pages[0]);
        }

        if (m_pages[1]) {
            free(m_pages[1]);
        }

        if (m_pages[2]) {
            for (ushort y = 0; y < m_height; ++y) {
                if (m_pages[2][y]) {
                    free(m_pages[2][y]);
                }
            }
            free(m_pages[2]);
        }

        free(m_pages);
        m_pages = 0;
    }
    m_lines = 0;
}

void EGARamDevice::beginFrame() {}
void EGARamDevice::endFrame() {}

void EGARamDevice::submitPage() {
    m_drawPage = (uchar)((m_drawPage == 0) ? 1 : 0);
    m_lines = m_pages[m_drawPage];
}

void EGARamDevice::setDrawPage(uchar page) {
    if (page == 2) {
        m_drawPage = 2;
    } else {
        m_drawPage = (uchar)(page & 1);
    }
    m_lines = m_pages[m_drawPage];
}

uchar EGARamDevice::getDrawPage() const { return m_drawPage; }

ushort EGARamDevice::getWidth() const { return m_width; }
ushort EGARamDevice::getHeight() const { return m_height; }

void EGARamDevice::setColor(uchar color) { m_currentColor = (uchar)(color & 0x0F); }

void EGARamDevice::setLine(ushort y) {
    assert(m_lines != NULL);
    assert(y < m_height);
    m_currentLine = y;
}

void EGARamDevice::incLine() {
    assert(m_lines != NULL);
    // Allow one past the end for convenience in loops, but not more.
    assert(m_currentLine< m_height);
    ++m_currentLine;
}

void EGARamDevice::drawSpanSolid(ushort xFrom, ushort xTo) {
    assert(m_lines != NULL);
    assert(m_currentLine < m_height);
    assert(xFrom <= xTo);
    assert(xTo < m_width);

    uchar *linePtr = m_lines[m_currentLine];
    // Inclusive fill.
    memset(linePtr + xFrom, m_currentColor, (size_t)(xTo - xFrom + 1));
}


void EGARamDevice::fillSolidRect_aligned(ushort xLeft, ushort xRight,
                                        ushort yTop, ushort yBottom) {
    assert(m_lines != NULL);
    assert(xLeft <= xRight);
    assert(yTop <= yBottom);
    assert((xLeft & 7) == 0);
    assert((xRight & 7) == 7);
    assert(xRight < m_width);
    assert(yBottom < m_height);

    const ushort width = (ushort)(xRight - xLeft + 1);
    for (ushort y = yTop; y <= yBottom; ++y) {
        memset(m_lines[y] + xLeft, m_currentColor, (size_t)width);
    }
}

void EGARamDevice::blitTinyGlyph3x5FromPage(uchar srcPage, ushort srcX,
                                            ushort srcY, short dstX,
                                            short dstY, uchar color) {
    assert(srcPage <= 2);
    assert(dstX >= 0);
    assert(dstY >= 0);
    assert(dstX <= (short)(m_width - 3));
    assert(dstY <= (short)(m_height - 5));
    assert(srcX <= (ushort)(m_width - 3));
    assert(srcY <= (ushort)(m_height - 5));

    if (srcPage > 2 || dstX < 0 || dstY < 0 || dstX > (short)(m_width - 3) ||
        dstY > (short)(m_height - 5) || srcX > (ushort)(m_width - 3) ||
        srcY > (ushort)(m_height - 5)) {
        return;
    }

    uchar **srcLines = m_pages[srcPage];
    const uchar outColor = (uchar)(color & 0x0F);

    for (ushort r = 0; r < 5; ++r) {
        const uchar *src = srcLines[srcY + r];
        uchar *dst = m_lines[(ushort)dstY + r];

        for (ushort c = 0; c < 3; ++c) {
            const uchar px = (uchar)(src[srcX + c] & 0x0F);
            if (px != EGA_BLACK) {
                dst[(ushort)dstX + c] = outColor;
            }
        }
    }
}
