#include "groundsurface.h"
#include "rendercontext.h"

#include "fixedarithmetics.h"
#include "math3d.h"
#include <assert.h>
#include "../misc/utils.h"
#include "../misc/vscodequirks.h"

GroundSurface::GroundSurface(ushort width, ushort depth, uchar color)
    : m_halfWidth((short)(width / 2)), m_halfDepth((short)(depth / 2)),
      m_color(color) {

    type = (uchar)(type | OBJ_GROUND);

    {
        const ushort hw = iabs_short(m_halfWidth);
        const ushort hd = iabs_short(m_halfDepth);
        ushort minDim = hw;
        ushort maxDim = hd;
        cswap(minDim, maxDim); // ensure minDim <= maxDim
        // Conservative approximation: max + min/2. This is safe and faster than
        // sqrt.
        const ushort rInt = maxDim + (minDim >> 1);

        fixed12_4_t rFixed = INT_TO_FIXED((short)rInt);
        rFixed.setRaw16(clamps(rFixed.raw16(), (short)-32760, (short)32760));
        setBoundingRadius(rFixed);
    }

    // Default to the typical far plane used by the game (see f99.cpp).
    // Keeping this non-zero is important because Engine3D::isWithinVisibilityDistance()
    // culls objects with visibilityDistance <= distance.
    visibilityDistance = INT_TO_FIXED(2000);

    // Cull when the observer is below the ground plane.
    cullNormal = Vector3s(0, 1, 0);
}

void GroundSurface::render(const RenderContext &ctx,
                           const Matrix3x3HP &/*viewRotation*/,
                           const Vector3 &viewSpaceOffset,
                           fixed28_4_t observerDistance) const {
    assert(ctx.halfW > 0);
    assert(ctx.halfH > 0);
    assert(ctx.gfx.getWidth() > 0);
    assert(ctx.gfx.getHeight() > 0);
    assert(ctx.zNear > 0);
    assert(ctx.focal != 0);

    // Shared weak-perspective basis computation for axis-aligned geometry.
    // Ground spans X and Z; use RenderContext cached rows for rotation.
    fixed16_16_t scaleX = 0;
    fixed16_16_t scaleY = 0;
    ScreenPoint center;
    if (!computeWeakPerspectiveCenterAndScales(ctx, viewSpaceOffset,
                                               center, scaleX, scaleY)) {
        return;
    }

    // LOD: at large distances the parallelogram projects to only a few pixels.
    // Render a cheap axis-aligned rectangle instead of the full rotated
    // parallelogram.  Cross-multiply avoids division (same pattern as Cuboid).
    {
        const long obs = (long)observerDistance;
        const long vis = (long)this->visibilityDistance;
        const long lhs = obs + (obs << 1);
        const long rhs = (vis << 2) + vis;
        if (lhs > rhs) {
            renderLowLOD(ctx, center, scaleX);
            return;
        }
    }

    Vector3 vx_vs;
    Vector3 vz_vs;
    rotateGroundHalfAxesToView(m_halfWidth, m_halfDepth, ctx, vx_vs, vz_vs);

    // Only X and Z axes are used for the ground patch (Y is always zero).
    // Use XZ specialization to skip two dead 32-bit multiplies.
    short vx2x, vx2y;
    short vz2x, vz2y;
    projectViewAxesWeakXZ(scaleX,
                          vx_vs, vz_vs,
                          vx2x, vx2y,
                          vz2x, vz2y);

    const short anchorX = center.x - vx2x - vz2x;
    const short anchorY = center.y - vx2y - vz2y;

    const short edgeAX = vx2x * 2;
    const short edgeAY = vx2y * 2;
    const short edgeBX = vz2x * 2;
    const short edgeBY = vz2y * 2;

    short minX = 0, minY = 0, maxX = 0, maxY = 0;
    if (!computeParallelogramAabbAndReject(ctx,
                                          anchorX, anchorY,
                                          edgeAX, edgeAY,
                                          edgeBX, edgeBY,
                                          minX, minY, maxX, maxY)) {
        return;
    }

    // Conservative pad: scan conversion/clamping can touch a neighbor pixel.
    addDirtyRect(ctx, minX - 1, minY - 1, maxX + 1, maxY + 1);

    // Degenerate case: if projection quantizes the patch to a single scanline,
    // draw a single clipped span so it doesn't pop away.
    if (minY == maxY) {
        drawClippedSpanSolid(ctx, minY, minX, maxX, m_color);
        return;
    }

    fillParallelogramSolidWithSpanFallbackNoDirty(ctx,
                                                  anchorX, anchorY,
                                                  edgeAX, edgeAY,
                                                  edgeBX, edgeBY,
                                                  m_color,
                                                  minX, minY, maxX, maxY);
}

void GroundSurface::renderLowLOD(const RenderContext &ctx,
                                      const ScreenPoint &center,
                                      fixed16_16_t scale) const {
    // Use the larger object dimension as a conservative screen half-width.
    const short maxHalf = (m_halfWidth > m_halfDepth) ? m_halfWidth
                                                      : m_halfDepth;
    const short halfScreenW = iabs_short(
        projectScaledToPixels(scale, INT_TO_FIXED(maxHalf)));

    // Elongated rectangle: thin height (quarter of width, at least 1 pixel).
    short halfScreenH = halfScreenW >> 2;
    if (halfScreenH < 1)
        halfScreenH = 1;

    short minX = center.x - halfScreenW;
    short maxX = center.x + halfScreenW;
    short minY = center.y - halfScreenH;
    short maxY = center.y + halfScreenH;

    const short screenW = ctx.halfW * 2;
    const short screenH = ctx.halfH * 2;

    // Viewport reject.
    if (maxX < 0 || minX >= screenW || maxY < 0 || minY >= screenH)
        return;

    // Clamp to viewport.
    if (minX < 0) minX = 0;
    if (minY < 0) minY = 0;
    if (maxX >= screenW) maxX = screenW - 1;
    if (maxY >= screenH) maxY = screenH - 1;

    if (minX > maxX || minY > maxY)
        return;

    addDirtyRect(ctx, minX, minY, maxX, maxY);

    ctx.gfx.setColor(m_color);
    ctx.gfx.setLine((ushort)minY);
    for (short y = minY; y <= maxY; ++y) {
        ctx.gfx.drawSpanSolid((ushort)minX, (ushort)maxX);
        ctx.gfx.incLine();
    }
}
