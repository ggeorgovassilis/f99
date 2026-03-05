#ifndef EGA_RAM_DEVICE_H
#define EGA_RAM_DEVICE_H

#include "../source/misc/f99types.h"
#include "../source/graphics/ega.h" // For EGA color constants used by tests

// Test-only framebuffer verification helpers (implemented as free functions).
// Declared here so EGARamDevice can friend them without exposing buffer APIs.
class EGARamDevice;
void rd_clear(EGARamDevice &dev, uchar color);
uchar rd_getPixel(const EGARamDevice &dev, ushort x, ushort y);
unsigned long rd_computeFrameHash(const EGARamDevice &dev);
unsigned int rd_computeRectHash(const EGARamDevice &dev, ushort x, ushort y,
                                ushort w, ushort h);

// Test-only EGA-like graphics device that renders into an in-memory buffer.
//
// This satisfies the Device concept documented in source/graphics/device_concept.h,
// but performs *no* port writes or BIOS calls.
//
// Buffer format: 1 byte per pixel containing an EGA color index (0..15).
//
// Dotted spans are implemented in GraphicsT, not in the Device.
class EGARamDevice {
  public:
    EGARamDevice(ushort w = 320, ushort h = 200);
    ~EGARamDevice();

    // Device concept: frame / paging.
    void beginFrame();
    void endFrame();
    void submitPage();
    void setDrawPage(uchar page);
    uchar getDrawPage() const;
    ushort getWidth() const;
    ushort getHeight() const;

    // Device concept: span state + drawing.
    void setColor(uchar color);
    void setLine(ushort y);
    void incLine();
    void drawSpanSolid(ushort xFrom, ushort xTo);

    void blitTinyGlyph3x5FromPage(uchar srcPage, ushort srcX, ushort srcY,
                                  short dstX, short dstY, uchar color);

    // Fast path: solid fill for a byte-aligned rectangle.
    // Coordinates are inclusive, matching GraphicsT::fillSolidRect_aligned.
    void fillSolidRect_aligned(ushort xLeft, ushort xRight, ushort yTop,
                               ushort yBottom);

  private:
    EGARamDevice(const EGARamDevice &);
    EGARamDevice &operator=(const EGARamDevice &);

    friend void rd_clear(EGARamDevice &dev, uchar color);
    friend uchar rd_getPixel(const EGARamDevice &dev, ushort x, ushort y);
    friend unsigned long rd_computeFrameHash(const EGARamDevice &dev);
    friend unsigned int rd_computeRectHash(const EGARamDevice &dev, ushort x,
                         ushort y, ushort w, ushort h);

    ushort m_width;
    ushort m_height;

    // Current draw-page scanline pointers.
    uchar **m_lines;

    // Three page stores (0,1 for double-buffering + 2 for tiny glyph cache).
    uchar ***m_pages;

    uchar m_currentColor;
    ushort m_currentLine;

    // Logical draw page index for API compatibility.
    uchar m_drawPage;
};

#endif
