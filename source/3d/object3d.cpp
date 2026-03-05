#include "object3d.h"
#include "../graphics/graphics.h"
#include "rendercontext.h"
#include "fixedarithmetics.h"
#include "../misc/utils.h"
#include <assert.h>
#include "../misc/vscodequirks.h"

Object3D::Object3D()
    : type(OBJ_GENERIC), position(), visibilityDistance(0), cullNormal(),
      m_boundingRadius(0) {}

void Object3D::render(const RenderContext & /*ctx*/,
                      const Matrix3x3HP & /*viewRotation*/,
                      const Vector3 & /*viewSpaceOffset*/,
                      fixed28_4_t /*observerDistance*/) const {
    // Base Object3D does not render (logic moved to Cuboid and TestMesh)
}

bool Object3D::computeWeakPerspectiveScale(const RenderContext &ctx,
                                           fixed12_4_t z,
                                           fixed16_16_t &outScaleX,
                                           fixed16_16_t &outScaleY) {
    // Weak perspective uses one shared depth.
    // Clamp to zNear so we don't blow up projection scale when the center gets
    // very close.
    fixed12_4_t zForScale = z;
    if (zForScale < ctx.zNear) {
        zForScale = ctx.zNear;
    }

    // IMPORTANT: div32_16 uses 8086 IDIV and will raise interrupt 0 if the
    // quotient does not fit in 16-bit. Since we compute:
    //   scale ~= (focalPx << 16) / zForScale
    // we must ensure zForScale is not too small. A safe (cheap) bound is
    // roughly zForScale >= 2*focalMax + 1.
    {
        const short focal = ctx.focal;
        const fixed12_4_t zMinScale =
            fixed12_4_t((focal << 1) + 1);
        if (zForScale < zMinScale) {
            zForScale = zMinScale;
        }
    }

    // Weak perspective: use one shared depth for the whole object.
    // Precompute focal / zc once per axis to avoid repeated divisions.
    // Keep in Q16.16 so later multiplications stay 32-bit.
    {
        const fixed16_16_t num = fixed16_16_t(ctx.focal, 0);
        outScaleX = (fixed16_16_t)div32_16(num.raw32(), zForScale);
        outScaleY = outScaleX;
    }
    return true;
}

bool Object3D::computeWeakPerspectiveCenterAndScales(
    const RenderContext &ctx, const Vector3 &viewSpaceOffset,
    ScreenPoint &outCenter, fixed16_16_t &outScaleX, fixed16_16_t &outScaleY) {
    if (!computeWeakPerspectiveScale(ctx, viewSpaceOffset.z, outScaleX,
                                     outScaleY)) {
        return false;
    }
    outCenter = projectPointWeak(ctx, outScaleX, outScaleY, viewSpaceOffset.x,
                                 viewSpaceOffset.y);
    return true;
}

void Object3D::rotateAxisAlignedHalfAxesToView(short hx, short hy, short hz,
                                               const Matrix3x3HP &viewRotation,
                                               Vector3 &outVx_vs,
                                               Vector3 &outVy_vs,
                                               Vector3 &outVz_vs) {
    // Match Object3D::rotateVector scaling (int * Q2.14 -> Q12.4): >> 10.
    outVx_vs.x = fixedMul10(hx, viewRotation.m[0][0]);
    outVx_vs.y = fixedMul10(hx, viewRotation.m[0][1]);
    outVx_vs.z = fixedMul10(hx, viewRotation.m[0][2]);

    outVy_vs.x = fixedMul10(hy, viewRotation.m[1][0]);
    outVy_vs.y = fixedMul10(hy, viewRotation.m[1][1]);
    outVy_vs.z = fixedMul10(hy, viewRotation.m[1][2]);

    outVz_vs.x = fixedMul10(hz, viewRotation.m[2][0]);
    outVz_vs.y = fixedMul10(hz, viewRotation.m[2][1]);
    outVz_vs.z = fixedMul10(hz, viewRotation.m[2][2]);
}

void Object3D::rotateGroundHalfAxesToView(short hx, short hz,
                                          const RenderContext &ctx,
                                          Vector3 &outVx_vs,
                                          Vector3 &outVz_vs) {
    // GroundSurface spans X and Z; rotate using the cached matrix rows.
    // Match rotateVector scaling (int * Q2.14 -> Q12.4): >> 10.
    outVx_vs.x = fixedMul10(hx, ctx.groundRot00);
    outVx_vs.y = fixedMul10(hx, ctx.groundRot01);
    outVx_vs.z = fixedMul10(hx, ctx.groundRot02);

    outVz_vs.x = fixedMul10(hz, ctx.groundRot20);
    outVz_vs.y = fixedMul10(hz, ctx.groundRot21);
    outVz_vs.z = fixedMul10(hz, ctx.groundRot22);
}

void Object3D::projectViewAxesWeak(fixed16_16_t scaleX, fixed16_16_t scaleY,
                                   const Vector3 &vx_vs, const Vector3 &vy_vs,
                                   const Vector3 &vz_vs, short &outVx2x,
                                   short &outVx2y, short &outVy2x,
                                   short &outVy2y, short &outVz2x,
                                   short &outVz2y) {
    // Optimization: projectScaledToPixels is linear, so projection of delta
    // is delta of projection.
    outVx2x = projectScaledToPixels(scaleX, vx_vs.x);
    outVx2y = (short)-projectScaledToPixels(scaleY, vx_vs.y);

    outVy2x = projectScaledToPixels(scaleX, vy_vs.x);
    outVy2y = (short)-projectScaledToPixels(scaleY, vy_vs.y);

    outVz2x = projectScaledToPixels(scaleX, vz_vs.x);
    outVz2y = (short)-projectScaledToPixels(scaleY, vz_vs.y);
}

void Object3D::projectViewAxesWeakXZ(fixed16_16_t scale, const Vector3 &vx_vs,
                                     const Vector3 &vz_vs, short &outVx2x,
                                     short &outVx2y, short &outVz2x,
                                     short &outVz2y) {
    outVx2x = projectScaledToPixels(scale, vx_vs.x);
    outVx2y = (short)-projectScaledToPixels(scale, vx_vs.y);

    outVz2x = projectScaledToPixels(scale, vz_vs.x);
    outVz2y = (short)-projectScaledToPixels(scale, vz_vs.y);
}

ScreenPoint Object3D::projectPointWeak(const RenderContext &ctx,
                                       fixed16_16_t scaleX, fixed16_16_t scaleY,
                                       fixed12_4_t x, fixed12_4_t y) {
    ScreenPoint p;
    const short offX = projectScaledToPixels(scaleX, x);
    const short offY = projectScaledToPixels(scaleY, y);
    p.x = ctx.halfW + offX;
    p.y = ctx.halfH - offY;
    return p;
}

void Object3D::addDirtyRect(const RenderContext &ctx, short minX, short minY,
                            short maxX, short maxY) {
    const short w = ctx.halfW * 2;
    const short h = ctx.halfH * 2;

    // Reject fully off-screen rectangles before clamping.
    // Clamping first would incorrectly turn off-screen bounds into a 1px
    // on-screen rectangle.
    if (maxX < 0 || minX >= w || maxY < 0 || minY >= h) {
        return;
    }

    minX = clampi(minX, 0, w - 1);
    minY = clampi(minY, 0, h - 1);
    maxX = clampi(maxX, 0, w - 1);
    maxY = clampi(maxY, 0, h - 1);

    if (minX <= maxX && minY <= maxY) {
        const ushort ww = (ushort)(maxX - minX + 1);
        const ushort hh = (ushort)(maxY - minY + 1);
        ctx.dirty.add((ushort)minX, (ushort)minY, ww, hh);
    }
}

void Object3D::drawClippedSpanSolid(const RenderContext &ctx, short y,
                                    short minX, short maxX, uchar color) {
    const short w = ctx.halfW * 2;
    const short h = ctx.halfH * 2;
    if (y < 0 || y >= h) {
        return;
    }
    if (maxX < 0 || minX >= w) {
        return;
    }

    minX = clampi(minX, 0, w - 1);
    maxX = clampi(maxX, 0, w - 1);

    if (minX > maxX) {
        return;
    }

    const ushort spanW = (ushort)(maxX - minX + 1);
    ctx.dirty.add((ushort)minX, (ushort)y, spanW, 1);

    ctx.gfx.setColor(color);
    ctx.gfx.setLine((ushort)y);
    ctx.gfx.drawSpanSolid((ushort)minX, (ushort)maxX);
}

bool Object3D::computeParallelogramAabbAndReject(
    const RenderContext &ctx, short anchorX, short anchorY, short edgeAX,
    short edgeAY, short edgeBX, short edgeBY, short &outMinX, short &outMinY,
    short &outMaxX, short &outMaxY) {

    computeParallelogramAabb(anchorX, anchorY, edgeAX, edgeAY, edgeBX, edgeBY,
                             outMinX, outMinY, outMaxX, outMaxY);

    const ushort screenW = ctx.halfW * 2;
    const ushort screenH = ctx.halfH * 2;
    return !(outMaxX < 0 || outMinX >= screenW || outMaxY < 0 ||
             outMinY >= screenH);
}

void Object3D::fillParallelogramSolidWithSpanFallbackNoDirty(
    const RenderContext &ctx, short anchorX, short anchorY, short edgeAX,
    short edgeAY, short edgeBX, short edgeBY, uchar color, short minX,
    short minY, short maxX, short maxY) {

    // Degenerate case: if quantization collapses to a single scanline,
    // fillParallelogramFromEdges rejects it (yBottomExclusive <= yTop).
    // Drawing a single clipped span avoids visible popping.
    if (minY == maxY) {
        drawClippedSpanSolid(ctx, minY, minX, maxX, color);
        return;
    }

    const ushort clipH = (ushort)(ctx.halfH * 2);
    ctx.gfx.fillParallelogramFromEdges(anchorX, anchorY, edgeAX, edgeAY, edgeBX,
                                       edgeBY, color, clipH);
}
