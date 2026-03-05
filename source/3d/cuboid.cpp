#include "cuboid.h"
#include "rendercontext.h"
#include "../debug/debug.h"
#include "../graphics/graphics.h"
#include "fixedarithmetics.h"
#include <assert.h>
#include "../misc/vscodequirks.h"
#include "../misc/utils.h"
#include "math3d.h"

bool Cuboid::computeWeakPerspectiveBasis(const RenderContext &ctx,
                                         const Matrix3x3HP &viewRotation,
                                         const Vector3 &viewSpaceOffset,
                                         Object3D::WeakPerspectiveBasis &out) const {
    fixed16_16_t scaleX = 0;
    fixed16_16_t scaleY = 0;
    if (!computeWeakPerspectiveCenterAndScales(ctx, viewSpaceOffset,
                                               out.center,
                                               scaleX, scaleY)) {
        return false;
    }

    rotateAxisAlignedHalfAxesToView(m_halfWidth, m_halfHeight, m_halfDepth,
                                    viewRotation,
                                    out.vx_vs, out.vy_vs, out.vz_vs);

    projectViewAxesWeak(scaleX, scaleY,
                        out.vx_vs, out.vy_vs, out.vz_vs,
                        out.vx2x, out.vx2y,
                        out.vy2x, out.vy2y,
                        out.vz2x, out.vz2y);
    return true;
}

Cuboid::Cuboid(ushort width, ushort height, ushort depth, uchar colorFront,
               uchar colorSide, uchar colorTop) {

    const short halfWidth = (short)(width / 2);
    const short halfHeight = (short)(height / 2);
    const short halfDepth = (short)(depth / 2);

    m_colorFront = colorFront;
    m_colorSide = colorSide;
    m_colorTop = colorTop;

    m_halfWidth = halfWidth;
    m_halfHeight = halfHeight;
    m_halfDepth = halfDepth;

    {
		const ushort rInt = (ushort)(iabs_short(m_halfWidth) + iabs_short(m_halfHeight) + iabs_short(m_halfDepth));
		fixed12_4_t rFixed = INT_TO_FIXED((int)rInt);
        rFixed.setRaw16(clamps(rFixed.raw16(), (short)-32760, (short)32760));
        setBoundingRadius(rFixed);
    }

    this->type = OBJ_GENERIC;
    // // Q12.4 fixed-point distance. Keep large enough so Scene::sanitize()
    // does
    // // not clamp visibility unexpectedly.
    // this->visibilityDistance = INT_TO_FIXED(500);

    m_vertices[0] = Vector3s(-halfWidth, -halfHeight, -halfDepth);
    m_vertices[1] = Vector3s(halfWidth, -halfHeight, -halfDepth);
    m_vertices[2] = Vector3s(halfWidth, halfHeight, -halfDepth);
    m_vertices[3] = Vector3s(-halfWidth, halfHeight, -halfDepth);
    m_vertices[4] = Vector3s(-halfWidth, -halfHeight, halfDepth);
    m_vertices[5] = Vector3s(halfWidth, -halfHeight, halfDepth);
    m_vertices[6] = Vector3s(halfWidth, halfHeight, halfDepth);
    m_vertices[7] = Vector3s(-halfWidth, halfHeight, halfDepth);
}

void Cuboid::renderAsSingleFace(const RenderContext &ctx,
                                const Object3D::WeakPerspectiveBasis &basis,
                                const Matrix3x3HP &viewRotation) const {
    const uchar globalFaceMask = ctx.globalFaceMask;
    // Choose which cuboid axis face is most facing the camera.
    // Use the magnitude of the camera look direction components in world space.
    // Note: bottom face (+Y look) is intentionally not rendered.
    const short d0 = viewRotation.m[0][2];
    const short d1 = viewRotation.m[1][2];
    const short d2 = viewRotation.m[2][2];

    const int ax = iabs_short(d0);
    const int ay = (d1 < 0) ? iabs_short(d1) : 0; // top only
    const int az = iabs_short(d2);

    enum FacingAxis { AXIS_Z = 0, AXIS_X = 1, AXIS_Y = 2 };
    FacingAxis axis = AXIS_Z;
    if (ax > az && ax >= ay) {
        axis = AXIS_X;
    } else if (ay > az && ay > ax) {
        axis = AXIS_Y;
    }

    // Pick face color and the chosen face's center.
    uchar color = m_colorFront;
    short centerX = basis.center.x;
    short centerY = basis.center.y;

    // Projected half-edge vectors for the chosen face rectangle.
    // These give us a stable size that scales with WeakPerspectiveBasis.
    short faceA2x = 0, faceA2y = 0;
    short faceB2x = 0, faceB2y = 0;

    if (axis == AXIS_Z) {
        // Front/back Z face. Center is offset by +/- vz.
        if (globalFaceMask & RenderContext::FACE_FRONT) {
            centerX = (short)(centerX - basis.vz2x);
            centerY = (short)(centerY - basis.vz2y);
        } else {
            centerX = (short)(centerX + basis.vz2x);
            centerY = (short)(centerY + basis.vz2y);
        }
        color = m_colorFront;
        faceA2x = basis.vx2x;
        faceA2y = basis.vx2y;
        faceB2x = basis.vy2x;
        faceB2y = basis.vy2y;
    } else if (axis == AXIS_X) {
        // Left/right X face. Center is offset by +/- vx.
        if (globalFaceMask & RenderContext::FACE_LEFT) {
            centerX = (short)(centerX - basis.vx2x);
            centerY = (short)(centerY - basis.vx2y);
        } else {
            centerX = (short)(centerX + basis.vx2x);
            centerY = (short)(centerY + basis.vx2y);
        }
        color = m_colorSide;
        faceA2x = basis.vy2x;
        faceA2y = basis.vy2y;
        faceB2x = basis.vz2x;
        faceB2y = basis.vz2y;
    } else {
        // Top (+Y) face only. Center is offset by +vy.
        centerX = (short)(centerX + basis.vy2x);
        centerY = (short)(centerY + basis.vy2y);
        color = m_colorTop;
        faceA2x = basis.vx2x;
        faceA2y = basis.vx2y;
        faceB2x = basis.vz2x;
        faceB2y = basis.vz2y;
    }

    // Compute a square size from the face rectangle size.
    // Use edge lengths rather than an axis-aligned bounding box so the
    // impostor shrinks appropriately under roll.
    const short eAx = (short)(faceA2x * 2);
    const short eAy = (short)(faceA2y * 2);
    const short eBx = (short)(faceB2x * 2);
    const short eBy = (short)(faceB2y * 2);
    const int lenA = approxLen2D(eAx, eAy);
    const int lenB = approxLen2D(eBx, eBy);
    int side = (lenA > lenB) ? lenA : lenB;
    if (side < 1)
        side = 1;

    // Choose a ground-horizontal direction aligned with the horizon.
    // This must match Horizon's use of the view matrix so the impostor square
    // stays parallel to the ground line under roll.
    //
    // Horizon uses the ground-plane normal in "view" coordinates as the 2nd
    // row of the view matrix:
    //   n = (nx, ny, nz) = view.m[1][0..2]
    // The horizon line in screen-centered coords u=x-halfW, v=halfH-y is:
    //   (nx*fy)*u + (ny*fx)*v + ... = 0
    // A direction along the line in screen (x,y) is therefore:
    //   (dx, dy) ~ (ny*fx, nx*fy)
    const short nx = viewRotation.m[1][0];
    const short ny = viewRotation.m[1][1];

    short gx = (short)(((long)ny * (long)ctx.focal) >> 14);
    short gy = (short)(((long)nx * (long)ctx.focal) >> 14);

    int gLen = approxLen2D(gx, gy);
    if (gLen < 1) {
        gx = 1;
        gy = 0;
        gLen = 1;
    }

    // Full edge vector for the square bottom edge.
    // edgeH = groundDir * side.
    const short edgeHX = div32_16((long)gx * (long)side + (gLen >> 1), gLen);
    const short edgeHY = div32_16((long)gy * (long)side + (gLen >> 1), gLen);
    // Vertical edge is screen-perpendicular to keep a true square.
    const short edgeVX = (short)-edgeHY;
    const short edgeVY = edgeHX;

    // Anchor the square so it is centered on the chosen face center.
    const long sumX = (long)edgeHX + (long)edgeVX;
    const long sumY = (long)edgeHY + (long)edgeVY;
    const ScreenPoint anchor = {(short)(centerX - (sumX >> 1)),
                                (short)(centerY - (sumY >> 1))};

    short minX = 0, minY = 0, maxX = 0, maxY = 0;
    if (!computeParallelogramAabbAndReject(ctx,
                                          anchor.x, anchor.y,
                                          edgeHX, edgeHY,
                                          edgeVX, edgeVY,
                                          minX, minY, maxX, maxY)) {
        return;
    }

    // Track a single dirty rect for the impostor square itself.
    // This is tighter (and more correct under roll) than the generic cuboid
    // trihedral bounds, while still avoiding per-face dirty rectangles.
    // Conservative pad: scan conversion/clamping can touch a neighbor pixel.
    addDirtyRect(ctx, minX - 1, minY - 1, maxX + 1, maxY + 1);

    fillParallelogramSolidWithSpanFallbackNoDirty(ctx,
                                                  anchor.x, anchor.y,
                                                  edgeHX, edgeHY,
                                                  edgeVX, edgeVY,
                                                  color,
                                                  minX, minY, maxX, maxY);
}

void Cuboid::renderAsTrihedral(const RenderContext &ctx,
                               const Object3D::WeakPerspectiveBasis &basis) const {
    const uchar globalFaceMask = ctx.globalFaceMask;


    // Full edge vectors (2× the half-axes).
    const short ex2x = (short)(basis.vx2x * 2);
    const short ex2y = (short)(basis.vx2y * 2);
    const short ey2x = (short)(basis.vy2x * 2);
    const short ey2y = (short)(basis.vy2y * 2);
    const short ez2x = (short)(basis.vz2x * 2);
    const short ez2y = (short)(basis.vz2y * 2);

    addDirtyForTrihedral(ctx, basis);

    const ScreenPoint anchor000 = {
        (short)(basis.center.x - basis.vx2x - basis.vy2x - basis.vz2x),
        (short)(basis.center.y - basis.vx2y - basis.vy2y - basis.vz2y)};

    const ushort clipH = (ushort)(ctx.halfH * 2);

    // Z-axis face: front(-Z) or back(+Z)
    if (globalFaceMask & RenderContext::FACE_FRONT) { // Front -Z
        ctx.gfx.fillParallelogramFromEdges(
            anchor000.x, anchor000.y, ex2x, ex2y, ey2x, ey2y, m_colorFront,
            clipH);
    } else if (globalFaceMask & RenderContext::FACE_BACK) { // Back +Z
        ctx.gfx.fillParallelogramFromEdges(
            (short)(anchor000.x + ez2x), (short)(anchor000.y + ez2y), ex2x,
            ex2y, ey2x, ey2y, m_colorFront, clipH);
    }

    // X-axis face: left(-X) or right(+X)
    if (globalFaceMask & RenderContext::FACE_LEFT) { // Left -X
        ctx.gfx.fillParallelogramFromEdges(
            anchor000.x, anchor000.y, ey2x, ey2y, ez2x, ez2y, m_colorSide,
            clipH);
    } else if (globalFaceMask & RenderContext::FACE_RIGHT) { // Right +X
        ctx.gfx.fillParallelogramFromEdges(
            (short)(anchor000.x + ex2x), (short)(anchor000.y + ex2y), ey2x,
            ey2y, ez2x, ez2y, m_colorSide, clipH);
    }

    // Y-axis face: top(+Y) only.
    if (globalFaceMask & RenderContext::FACE_TOP) {
        ctx.gfx.fillParallelogramFromEdges(
            (short)(anchor000.x + ey2x), (short)(anchor000.y + ey2y), ex2x,
            ex2y, ez2x, ez2y, m_colorTop, clipH);
    }
}

void Cuboid::render(const RenderContext &ctx, const Matrix3x3HP &viewRotation,
                    const Vector3 &viewSpaceOffset,
                    fixed28_4_t observerDistance) const {
    Object3D::WeakPerspectiveBasis basis;
    if (!computeWeakPerspectiveBasis(ctx, viewRotation, viewSpaceOffset,
                                     basis)) {
        return;
    }

    // LOD: choose between single Z-face and trihedral using only the ratio
    // visibilityDistance / observerDistance.
    //
    // Equivalent to checking whether (visibilityDistance / observerDistance)
    // is below a tuned threshold, but implemented as a cross-multiply to
    // avoid division.
    const long obs = (long)observerDistance;
    const long vis = (long)this->visibilityDistance;
    const long lhs = obs + (obs << 1);
    const long rhs = (vis << 2) + vis;
    if (lhs > rhs) {
        renderAsSingleFace(ctx, basis, viewRotation);
        return;
    }
    renderAsTrihedral(ctx, basis);
}

void Cuboid::addDirtyForTrihedral(const RenderContext &ctx,
                                  const Object3D::WeakPerspectiveBasis &b) const {
    // Estimate half-extents by summing magnitudes of the three half-axes.
    long hx = (long)iabs_short(b.vx2x) + iabs_short(b.vy2x) + iabs_short(b.vz2x);
    long hy = (long)iabs_short(b.vx2y) + iabs_short(b.vy2y) + iabs_short(b.vz2y);

    hx = clampl_long(hx, 0, 16000);
    hy = clampl_long(hy, 0, 16000);

    // Conservative pad: scan conversion and clamping can touch a neighbor pixel.
    hx += 1;
    hy += 1;

    int minX = (int)b.center.x - (int)hx;
    int maxX = (int)b.center.x + (int)hx;
    int minY = (int)b.center.y - (int)hy;
    int maxY = (int)b.center.y + (int)hy;

    addDirtyRect(ctx, minX, minY, maxX, maxY);
}
    // Equivalent to checking whether (visibilityDistance / observerDistance)
