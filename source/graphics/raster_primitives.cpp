#include "raster_primitives.h"

namespace RasterPrimitives {

bool prepareParallelogramSetup(short anchorX,
                               short anchorY,
                               short edgeAX,
                               short edgeAY,
                               short edgeBX,
                               short edgeBY,
                               ushort screenW,
                               ushort screenH,
                               ParallelogramSetup &out) {
    assert(screenW>0);
    assert(screenH>0);
    (void)screenW;
    out.v[0].x = anchorX;
    out.v[0].y = anchorY;
    out.v[1].x = (short)(anchorX + edgeAX);
    out.v[1].y = (short)(anchorY + edgeAY);
    out.v[3].x = (short)(anchorX + edgeBX);
    out.v[3].y = (short)(anchorY + edgeBY);
    out.v[2].x = (short)(out.v[1].x + edgeBX);
    out.v[2].y = (short)(out.v[1].y + edgeBY);

    int topIndex = 0;
    if (out.v[1].y < out.v[0].y)
        topIndex = 1;
    if (out.v[2].y < out.v[topIndex].y)
        topIndex = 2;
    if (out.v[3].y < out.v[topIndex].y)
        topIndex = 3;

    out.topIndex = topIndex;
    out.leftIndex = (topIndex + 3) & 3;
    out.rightIndex = (topIndex + 1) & 3;
    out.bottomIndex = (topIndex + 2) & 3;

    out.yTop = out.v[out.topIndex].y;
    out.yLeft = out.v[out.leftIndex].y;
    out.yRight = out.v[out.rightIndex].y;
    out.yBottomExclusive = out.v[out.bottomIndex].y;

    if (out.yBottomExclusive <= out.yTop)
        return false;
    if (out.yBottomExclusive < 0 || out.yTop >= (int)screenH)
        return false;

    int yStart = out.yTop;
    int yEnd = out.yBottomExclusive;
    yStart = clampi(yStart, 0, (int)screenH);
    yEnd = clampi(yEnd, 0, (int)screenH);
    if (yStart >= yEnd)
        return false;

    out.yStart = yStart;
    out.yEnd = yEnd;

    return true;
}

} // namespace RasterPrimitives
