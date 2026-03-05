#ifndef GRAPHICS_T_H
#define GRAPHICS_T_H

#include "../3d/fixedarithmetics.h"
#include "../misc/f99types.h"
#include "raster_primitives.h"
#include "graphics_defs.h"
#include <assert.h>
#include "../debug/debug.h"

// debugSpanAssertFail whereId values:
// 1 = fillTrapezoid, 2 = fillToRightEdge, 3 = fillToLeftEdge

// High-level graphics API implemented in terms of a low-level Device.
//
// This is a template on purpose:
// - The inner scan conversion loops call Device methods directly.
// - The compiler can inline through Device for the hot paths.
//
// Device must satisfy the contract documented in device_concept.h.

template <class Device> class GraphicsT {
  public:
    explicit GraphicsT(Device &device)
        : m_dev(device){
    }

    // Low-level passthroughs (frame + paging).
    void beginFrame() { m_dev.beginFrame(); }
    void endFrame() { m_dev.endFrame(); }
    void submitPage() { m_dev.submitPage(); }

    void setDrawPage(uchar page) { m_dev.setDrawPage(page); }
    uchar getDrawPage() const { return m_dev.getDrawPage(); }

    inline ushort getWidth() const { return m_dev.getWidth(); }
    inline ushort getHeight() const { return m_dev.getHeight(); }

    // Low-level span primitives.
    inline void setColor(uchar color) {
        m_dev.setColor(color);
    }
    inline void setLine(ushort y) {
        assert(y < getHeight());
        m_dev.setLine(y);
    }
    inline void incLine() {
        m_dev.incLine();
    }
    inline void drawSpanSolid(ushort xFrom, ushort xTo) {
        assert(xFrom <= xTo);
        assert(xTo < getWidth());
        m_dev.drawSpanSolid(xFrom, xTo);
    }

    inline void blitTinyGlyph3x5FromPage(uchar srcPage, ushort srcX,
                                         ushort srcY, short dstX,
                                         short dstY, uchar color) {
        m_dev.blitTinyGlyph3x5FromPage(srcPage, srcX, srcY, dstX, dstY,
                                       color);
    }
    // High-level primitives.

    // Inclusive trapezoid fill.
    void fillTrapezoid(ushort xLeftTop, ushort xRightTop,
                              ushort xLeftBottom, ushort xRightBottom,
                              ushort yTop, ushort yBottom) {
        assert(yTop <= yBottom);
        assert(yBottom < getHeight());
        assert(xLeftTop <= xRightTop);
        assert(xLeftBottom <= xRightBottom);
        assert(xRightTop < getWidth());
        assert(xRightBottom < getWidth());
        setLine(yTop);

        if (yTop == yBottom) {
            assert(xLeftTop == xLeftBottom);
            assert(xRightTop == xRightBottom);
            assert(xLeftTop <= xRightTop);
            drawSpanSolid(xLeftTop, xRightTop);
            return;
        }

        const int height = (int)yBottom - (int)yTop;
        assert(height > 0);

        const long dxLeft =
            (long)fixed16_16_t((short)((int)xLeftBottom - (int)xLeftTop), 0) /
            height;
        const long dxRight =
            (long)fixed16_16_t((short)((int)xRightBottom - (int)xRightTop), 0) /
            height;

        fixed16_16_t curXLeft((short)xLeftTop, 0);
        fixed16_16_t curXRight((short)xRightTop, 0);

        for (ushort y = 0; y <= height; ++y) {
            const int xl = curXLeft.parts.integer;
            const int xr = curXRight.parts.integer;
            drawSpanSolid((ushort)xl, (ushort)xr);
            curXLeft.raw += dxLeft;
            curXRight.raw += dxRight;
            incLine();
        }
    }

    // Inclusive fill rectangle, assumes X edges are byte-aligned.
    void fillSolidRect_aligned(ushort xLeft, ushort xRight, ushort yTop,
                                      ushort yBottom) {
        assert(yTop <= yBottom);
        assert(xLeft <= xRight);
        assert((xLeft & 7) == 0);
        assert((xRight & 7) == 7);
        assert(yBottom < getHeight());
        assert(xRight < getWidth());

        // Device-level fast path. This avoids recomputing byte masks and
        // start/end bytes for every scanline.
        m_dev.fillSolidRect_aligned(xLeft, xRight, yTop, yBottom);
    }

    // Fills a convex parallelogram in screen space. clipH is the drawable
    // height (e.g. world-view height); y >= clipH is not drawn.
    void fillParallelogramFromEdges(short anchorX, short anchorY,
                                           short edgeAX, short edgeAY,
                                           short edgeBX, short edgeBY,
                                           uchar color, ushort clipH) {
        RasterPrimitives::fillParallelogramFromEdges(
            *this, anchorX, anchorY, edgeAX, edgeAY, edgeBX, edgeBY, color,
            getWidth(), clipH);
    }

    // Fills a solid triangle in screen space using the trusted fast path.
    //
    // Contract (must be guaranteed by caller):
    // - 0 <= x0,x1,x2 < getWidth()
    // - 0 <= y0,y1,y2
    // - triangle is non-degenerate (signed area != 0)
    //
    // No coordinate clipping is performed in this path.
    void inline fillTriangle(short x0, short y0, short x1, short y1, short x2,
                             short y2, uchar color) {
        RasterPrimitives::fillTriangle(*this, x0, y0, x1, y1, x2, y2, color);
    }

  private:

    Device &m_dev;

};

#endif
