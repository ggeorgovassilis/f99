#ifndef RASTER_PRIMITIVES_H
#define RASTER_PRIMITIVES_H

#include "../3d/fixedarithmetics.h"
#include "../misc/utils.h"
#include "../misc/dda_stepper.h"
#include <assert.h>
#include "../misc/vscodequirks.h"
#include "../misc/asserts.h"

// Header-only scan conversion primitives.
//
// Design goals:
// - Keep rasterization logic common and unit-testable.
// - Bind the rasterizer to a concrete driver at compile time (templates), so
//   hot loops can inline and avoid per-scanline virtual dispatch.
//
// The device type must provide:
//   void setColor(uchar color);
//   void setLine(ushort y);
//   void incLine();
//   void drawSpanSolid(ushort xFrom, ushort xTo);

namespace RasterPrimitives {

struct Point2s {
    short x;
    short y;
};

// DDA edge walker — 16.16 fixed-point accumulator.
// Per-step: x.raw += step.raw  (single 32-bit add; ADD + ADC on 8086).
typedef DDAStep16 EdgeWalker;

// Initialise a DDA walker for one side of a parallelogram.
// The side has (optionally) two segments separated at the "near" vertex:
//   top → near  using (dxToNear   / dyToNear)
//   near → bot  using (dxFromNear / dyFromNear)
// When nearSegmentHeight == 0 the top segment is absent.
static inline void initEdgeWalkerDDA(const Point2s *v, int topIndex,
                                     int nearIndex, int yStart, int yTop,
                                     int yNear, int nearSegmentHeight,
                                     short dxToNear, short dyToNear,
                                     short dxFromNear, short dyFromNear,
                                     EdgeWalker &out) {
    ASSERT_NOT_NULL(v);
    ASSERT_INDEX(topIndex, 4);
    ASSERT_INDEX(nearIndex, 4);
    if (nearSegmentHeight > 0) {
        if (yStart >= yNear) {
            out.init(v[nearIndex].x, dxFromNear, dyFromNear);
            out.advance(yStart - yNear);
        } else {
            out.init(v[topIndex].x, dxToNear, dyToNear);
            if (yStart > yTop)
                out.advance(yStart - yTop);
        }
    } else {
        out.init(v[nearIndex].x, dxFromNear, dyFromNear);
        if (yStart > yTop)
            out.advance(yStart - yTop);
    }
}

struct SegmentedEdge {
    EdgeWalker walker;
    EdgeWalker nextWalker;
    int ySwitch;
    bool switchPending;
};

static inline void initSegmentedEdgeSingle(SegmentedEdge &edge,
                                           const EdgeWalker &walker) {
    edge.walker = walker;
    edge.ySwitch = 0;
    edge.switchPending = false;
}

static inline void initSegmentedEdgeSwitch(SegmentedEdge &edge,
                                           const EdgeWalker &currentWalker,
                                           const EdgeWalker &nextWalker,
                                           int ySwitch) {
    edge.walker = currentWalker;
    edge.nextWalker = nextWalker;
    edge.ySwitch = ySwitch;
    edge.switchPending = true;
}

static inline void applySegmentSwitch(SegmentedEdge &edge, int y) {
    if (edge.switchPending && y == edge.ySwitch) {
        edge.walker = edge.nextWalker;
        edge.switchPending = false;
    }
}

template <class Device>
static inline void drawSpanClippedSolid(Device &w, int xl, int xr,
                                        int screenW) {
    assert(screenW>0);
    cswap(xl, xr);

    if (xr < 0 || xl >= screenW)
        return;
    if (xl < 0)
        xl = 0;
    if (xr >= screenW)
        xr = screenW - 1;

    if (xl <= xr) {
        w.drawSpanSolid((ushort)xl, (ushort)xr);
    }
}

template <class Device>
static inline void drawScanlinesOrderedSolid(Device &w,
                                             EdgeWalker &leftEdge,
                                             EdgeWalker &rightEdge,
                                             int yStart, int yEnd) {
    for (int y = yStart; y < yEnd; ++y) {
        const ushort xl = (ushort)leftEdge.xInt();
        const ushort xr = (ushort)rightEdge.xInt();
        // DDA floor-rounding may cause a sub-pixel crossover near edge
        // convergence; skip the scanline rather than drawing a bad span.
        if (xl <= xr)
            w.drawSpanSolid(xl, xr);

        leftEdge.stepOnce();
        rightEdge.stepOnce();
        w.incLine();
    }
}

template <class Device>
static inline void drawScanlinesSegmentedClippedOrderedSolid(
    Device &w, SegmentedEdge &leftEdge, SegmentedEdge &rightEdge,
    int yStart, int yEnd, int screenW) {
    for (int y = yStart; y < yEnd; ++y) {
        applySegmentSwitch(leftEdge, y);
        applySegmentSwitch(rightEdge, y);
        drawSpanClippedSolid(w, leftEdge.walker.xInt(), rightEdge.walker.xInt(),
                             screenW);
        leftEdge.walker.stepOnce();
        rightEdge.walker.stepOnce();
        w.incLine();
    }
}

// Filled triangle (solid) in screen space, trusted fast path.
//
// Contract (must be guaranteed by caller):
// - All vertices are inside the drawable viewport:
//   0 <= xi and 0 <= yi.
// - Triangle is non-degenerate (signed area != 0).
//
// This function does no coordinate clipping. Y is treated as top-inclusive,
// bottom-exclusive (scanlines yTop..yBot-1 after Y sort).
template <class Device>
static void fillTriangle(Device &w, short x0, short y0, short x1,
                                short y1, short x2, short y2, uchar color) {
    assert(x0 >= 0);
    assert(x1 >= 0);
    assert(x2 >= 0);
    assert(y0 >= 0);
    assert(y1 >= 0);
    assert(y2 >= 0);

    Point2s v[3];
    v[0].x = x0;
    v[0].y = y0;
    v[1].x = x1;
    v[1].y = y1;
    v[2].x = x2;
    v[2].y = y2;

    // Sort vertices by ascending Y (stable).
    int i0 = 0, i1 = 1, i2 = 2;
    cswapByKey(v[i0].y, v[i1].y, i0, i1);
    cswapByKey(v[i1].y, v[i2].y, i1, i2);
    cswapByKey(v[i0].y, v[i1].y, i0, i1);

    const int yTop = v[i0].y;
    const int yMid = v[i1].y;
    const int yBot = v[i2].y;

    // Degenerate guard in release builds.
    if (yBot <= yTop)
        return;

    const int yStart = yTop;
    const int yEnd = yBot;

    const int dy02 = yBot - yTop;
    assert(dy02>0);
    const int dy01 = yMid - yTop;
    const int dy12 = yBot - yMid;

    // Decide which side the middle vertex is on.
    bool midIsLeft = true;
    {
        EdgeWalker tmp;
        tmp.init(v[i0].x, (short)(v[i2].x - v[i0].x), (short)dy02);
        if (yMid > yTop)
            tmp.advance(yMid - yTop);
        midIsLeft = (v[i1].x < tmp.xInt());
    }

    // Long edge: i0 → i2.
    EdgeWalker xLong;
    xLong.init(v[i0].x, (short)(v[i2].x - v[i0].x), (short)dy02);

    // Short edge: upper part i0→i1; flat-top uses i1→i2 directly.
    EdgeWalker xShort;
    if (dy01 > 0) {
        xShort.init(v[i0].x, (short)(v[i1].x - v[i0].x), (short)dy01);
    } else {
        // Flat-top (top == mid): start at mid vertex.
        if (dy12 > 0)
            xShort.init(v[i1].x, (short)(v[i2].x - v[i1].x), (short)dy12);
        else
            xShort.init(v[i1].x, 0, 1);
    }

    w.setColor(color);
    w.setLine((ushort)yStart);

    if (midIsLeft)
        drawScanlinesOrderedSolid(w, xShort, xLong, yStart, yMid);
    else
        drawScanlinesOrderedSolid(w, xLong, xShort, yStart, yMid);

    // Lower half: reinitialise short edge for mid→bot segment.
    // Left/right assignment is re-checked because DDA rounding can
    // cause the short edge to switch sides at the midpoint.
    bool lowerShortIsLeft = midIsLeft;
    if (dy01 > 0 && dy12 > 0) {
        xShort.init(v[i1].x, (short)(v[i2].x - v[i1].x), (short)dy12);
        lowerShortIsLeft = (xShort.xInt() <= xLong.xInt());
    }

    if (lowerShortIsLeft)
        drawScanlinesOrderedSolid(w, xShort, xLong, yMid, yEnd);
    else
        drawScanlinesOrderedSolid(w, xLong, xShort, yMid, yEnd);
}

struct ParallelogramSetup {
    Point2s v[4];
    int topIndex;
    int leftIndex;
    int rightIndex;
    int bottomIndex;
    int yTop;
    int yLeft;
    int yRight;
    int yBottomExclusive;
    int yStart;
    int yEnd;
};

bool prepareParallelogramSetup(short anchorX, short anchorY, short edgeAX,
                               short edgeAY, short edgeBX, short edgeBY,
                               ushort screenW, ushort screenH,
                               ParallelogramSetup &out);

// fillParallelogramPrepared: all segment dx/dy are derived from the vertex
// coordinates in `s`; no separate edge vectors are needed.
template <class Device>
static void fillParallelogramPrepared(Device &w, const ParallelogramSetup &s,
                                      uchar color, ushort screenW) {
    const int leftTopSegH = s.yLeft - s.yTop;
    const int rightTopSegH = s.yRight - s.yTop;

    // Actual (dx, dy) from topIndex to each near vertex.  dy is always >= 0
    // because topIndex has the minimum y of all vertices.
    const short leftDxTop = (short)(s.v[s.leftIndex].x - s.v[s.topIndex].x);
    const short leftDyTop = (short)leftTopSegH;
    const short rightDxTop = (short)(s.v[s.rightIndex].x - s.v[s.topIndex].x);
    const short rightDyTop = (short)rightTopSegH;

    // After the near vertex each side uses the OPPOSITE top-segment slope.
    const short leftAfterDX = rightDxTop;
    const short leftAfterDY = rightDyTop;
    const short rightAfterDX = leftDxTop;
    const short rightAfterDY = leftDyTop;

    EdgeWalker leftWalker, rightWalker;
    initEdgeWalkerDDA(s.v, s.topIndex, s.leftIndex, s.yStart, s.yTop, s.yLeft,
                      leftTopSegH, leftDxTop, leftDyTop, leftAfterDX,
                      leftAfterDY, leftWalker);
    initEdgeWalkerDDA(s.v, s.topIndex, s.rightIndex, s.yStart, s.yTop,
                      s.yRight, rightTopSegH, rightDxTop, rightDyTop,
                      rightAfterDX, rightAfterDY, rightWalker);

    const bool swapped = leftWalker.xInt() > rightWalker.xInt();

    const int leftYNear = swapped ? s.yRight : s.yLeft;
    const int rightYNear = swapped ? s.yLeft : s.yRight;
    const bool leftHasSwitch = (swapped ? rightTopSegH : leftTopSegH) > 0;
    const bool rightHasSwitch = (swapped ? leftTopSegH : rightTopSegH) > 0;

    // Pre-build "after" walkers for the near-vertex transitions.
    // Guard: after-dy == 0 means the opposite edge is horizontal; the
    // near-vertex equality leftYNear == yEnd guarantees the switch is never
    // reached, so skip the (invalid) Bresenham initialisation.
    const short lAfterDX = swapped ? rightAfterDX : leftAfterDX;
    const short lAfterDY = swapped ? rightAfterDY : leftAfterDY;
    const short rAfterDX = swapped ? leftAfterDX : rightAfterDX;
    const short rAfterDY = swapped ? leftAfterDY : rightAfterDY;
    const int lNearIdx = swapped ? s.rightIndex : s.leftIndex;
    const int rNearIdx = swapped ? s.leftIndex : s.rightIndex;

    EdgeWalker leftAfter, rightAfter;
    bool leftSwitchPending = leftHasSwitch && lAfterDY > 0 && s.yStart < leftYNear;
    bool rightSwitchPending =
        rightHasSwitch && rAfterDY > 0 && s.yStart < rightYNear;
    if (leftSwitchPending)
        leftAfter.init(s.v[lNearIdx].x, lAfterDX, lAfterDY);
    if (rightSwitchPending)
        rightAfter.init(s.v[rNearIdx].x, rAfterDX, rAfterDY);

    SegmentedEdge leftEdge;
    SegmentedEdge rightEdge;
    EdgeWalker &lWalker = swapped ? rightWalker : leftWalker;
    EdgeWalker &rWalker = swapped ? leftWalker  : rightWalker;
    if (leftSwitchPending)
        initSegmentedEdgeSwitch(leftEdge, lWalker, leftAfter, leftYNear);
    else
        initSegmentedEdgeSingle(leftEdge, lWalker);
    if (rightSwitchPending)
        initSegmentedEdgeSwitch(rightEdge, rWalker, rightAfter, rightYNear);
    else
        initSegmentedEdgeSingle(rightEdge, rWalker);

    const int screenWInt = (int)screenW;
    w.setColor(color);
    w.setLine((ushort)s.yStart);

    drawScanlinesSegmentedClippedOrderedSolid(w, leftEdge, rightEdge,
                                              s.yStart, s.yEnd, screenWInt);
}

// Fills a convex parallelogram in screen space.
// Corner convention:
//   v0 = anchor
//   v1 = anchor + edgeA
//   v2 = anchor + edgeA + edgeB
//   v3 = anchor + edgeB
//
// screenW is the full screen width in pixels.
// screenH is the effective clip height in pixels (e.g. world-view height);
// spans with y >= screenH are not drawn.
template <class Device>
static void fillParallelogramFromEdges(Device &w, short anchorX,
                                              short anchorY, short edgeAX,
                                              short edgeAY, short edgeBX,
                                              short edgeBY, uchar color,
                                              ushort screenW, ushort screenH) {
    ParallelogramSetup s;
    if (!prepareParallelogramSetup(anchorX, anchorY, edgeAX, edgeAY, edgeBX,
                                   edgeBY, screenW, screenH, s)) {
        return;
    }
    fillParallelogramPrepared(w, s, color, screenW);
}

} // namespace RasterPrimitives

#endif
