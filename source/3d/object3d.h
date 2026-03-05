#ifndef OBJECT3D_H
#define OBJECT3D_H

#include "vector.h"
#include "math3d.h"

struct ScreenPoint {
    short x; // actual pixel integers, not fixed-point
    short y;
};

struct RenderContext;

// Object Type Flags (Bitmap)
typedef uchar ObjectType;
const uchar OBJ_GENERIC = 0x00;
const uchar OBJ_LANDMARK = 0x01;
const uchar OBJ_VESSEL = 0x02;
const uchar OBJ_ENEMY = 0x04;
const uchar OBJ_RADAR_VISIBLE = 0x08;
const uchar OBJ_FOUNDATION = 0x10;
const uchar OBJ_GROUND = 0x20;
// Object should remain visible at very long range (special-case culling).
const uchar OBJ_FAR_VISIBLE = 0x40;

class Object3D {
public:
    ObjectType type; // Bitmap of flags
    Vector3L position;
    fixed12_4_t visibilityDistance; // maximum visibility distance for the object
    Vector3s cullNormal;            // normal for object-level culling (0,0,0 means none)

    Object3D();
    virtual ~Object3D() {}

    void setType(uchar flags) { type = flags; }
    void addType(uchar flag) { type |= flag; }
    void removeType(uchar flag) { type &= ~flag; }
    bool hasType(uchar flag) const { return (type & flag) != 0; }

    // Returns an approximate object-space bounding radius (Q12.4). Used for
    // conservative culling/visibility defaults.
    fixed12_4_t getBoundingRadius() const { return m_boundingRadius; }

    // Renders the object using the provided context and view parameters.
    // The viewSpaceOffset is the position of the object relative to the camera (View Space).
    // The viewRotation is the camera's view rotation matrix.
    // observerDistance is the distance between observer and object in view units (Q28.4).
    virtual void render(const RenderContext& ctx, const Matrix3x3HP& viewRotation, const Vector3& viewSpaceOffset, fixed28_4_t observerDistance) const;

protected:
    void setBoundingRadius(fixed12_4_t radius) { m_boundingRadius = radius; }

    // Helpers for common projection and rasterization tasks.

    // Common weak-perspective precomputations for axis-aligned objects.
    // This is intentionally shared across multiple renderers (Cuboid,
    // GroundSurface, etc.) so the math stays consistent.
    struct WeakPerspectiveBasis {
        ScreenPoint center;

        // View-space half-axis vectors (Q12.4).
        Vector3 vx_vs;
        Vector3 vy_vs;
        Vector3 vz_vs;

        // Screen-space half-axis vectors (pixels).
        short vx2x, vx2y;
        short vy2x, vy2y;
        short vz2x, vz2y;
    };
    
    // Computes weak perspective scale factors (Q16.16) for an object at the given view-space Z.
    // Returns false if the object is behind the near plane or scale computation fails.
    static bool computeWeakPerspectiveScale(const RenderContext& ctx, fixed12_4_t z, fixed16_16_t& outScaleX, fixed16_16_t& outScaleY);

    // Computes weak perspective scales and the projected screen center for an object.
    static bool computeWeakPerspectiveCenterAndScales(const RenderContext& ctx,
                                                      const Vector3& viewSpaceOffset,
                                                      ScreenPoint& outCenter,
                                                      fixed16_16_t& outScaleX,
                                                      fixed16_16_t& outScaleY);

    // Rotates axis-aligned object-space half-extents into view-space half-axis vectors.
    // This matches rotateVector scaling (int * Q2.14 -> Q12.4 using >> 10).
    static void rotateAxisAlignedHalfAxesToView(short hx, short hy, short hz,
                                                const Matrix3x3HP& viewRotation,
                                                Vector3& outVx_vs,
                                                Vector3& outVy_vs,
                                                Vector3& outVz_vs);

    // GroundSurface specialization using RenderContext cached rows (0 and 2).
    static void rotateGroundHalfAxesToView(short hx, short hz,
                                           const RenderContext& ctx,
                                           Vector3& outVx_vs,
                                           Vector3& outVz_vs);

    // Projects view-space half-axis vectors into screen-space pixel deltas.
    // Note: screen Y grows downward, so projected Y deltas are negated.
    static void projectViewAxesWeak(fixed16_16_t scaleX, fixed16_16_t scaleY,
                                    const Vector3& vx_vs,
                                    const Vector3& vy_vs,
                                    const Vector3& vz_vs,
                                    short& outVx2x, short& outVx2y,
                                    short& outVy2x, short& outVy2y,
                                    short& outVz2x, short& outVz2y);

    // XZ-only specialization for ground patches (Y axis is always zero).
    // Saves two 32-bit multiplies per call compared to projectViewAxesWeak.
    static void projectViewAxesWeakXZ(fixed16_16_t scale,
                                      const Vector3& vx_vs,
                                      const Vector3& vz_vs,
                                      short& outVx2x, short& outVx2y,
                                      short& outVz2x, short& outVz2y);

    // Projects a point using precomputed weak perspective scales.
    static ScreenPoint projectPointWeak(const RenderContext& ctx, fixed16_16_t scaleX, fixed16_16_t scaleY, fixed12_4_t x, fixed12_4_t y);

    // Adds a dirty rectangle to the context, handling viewport clamping safe for 16-bit screens.
    static void addDirtyRect(const RenderContext& ctx, short minX, short minY, short maxX, short maxY);

    // Computes a conservative axis-aligned bounding box for a projected
    // parallelogram in screen space.
    // The parallelogram is defined by an anchor point plus two edge vectors.
    // Corners are: A, A+E0, A+E1, A+E0+E1.
    static inline void computeParallelogramAabb(short anchorX, short anchorY,
                                                short edge0X, short edge0Y,
                                                short edge1X, short edge1Y,
                                                short &minX, short &minY,
                                                short &maxX, short &maxY) {
        short minDX = 0;
        short maxDX = 0;
        if (edge0X < 0)
            minDX += edge0X;
        else
            maxDX += edge0X;
        if (edge1X < 0)
            minDX += edge1X;
        else
            maxDX += edge1X;

        short minDY = 0;
        short maxDY = 0;
        if (edge0Y < 0)
            minDY += edge0Y;
        else
            maxDY += edge0Y;
        if (edge1Y < 0)
            minDY += edge1Y;
        else
            maxDY += edge1Y;

        minX = anchorX + minDX;
        maxX = anchorX + maxDX;
        minY = anchorY + minDY;
        maxY = anchorY + maxDY;
    }

    // Draws a single horizontal solid span with safe viewport clipping and
    // dirty tracking.
    static void drawClippedSpanSolid(const RenderContext &ctx, short y,
                                     short minX, short maxX, uchar color);

    // Computes a conservative screen-space AABB for a parallelogram and
    // performs a cheap viewport reject.
    // Returns true if the AABB intersects the viewport.
    static bool computeParallelogramAabbAndReject(
        const RenderContext &ctx,
        short anchorX, short anchorY,
        short edgeAX, short edgeAY,
        short edgeBX, short edgeBY,
        short &outMinX, short &outMinY,
        short &outMaxX, short &outMaxY);

    // Fills a solid parallelogram defined by anchor + two edge vectors.
    // Does NOT add dirty rectangles; caller owns dirty strategy.
    // Uses AABB results (typically from computeParallelogramAabbAndReject) to
    // handle the single-scanline degenerate fallback.
    static void fillParallelogramSolidWithSpanFallbackNoDirty(
        const RenderContext &ctx,
        short anchorX, short anchorY,
        short edgeAX, short edgeAY,
        short edgeBX, short edgeBY,
        uchar color,
        short minX, short minY, short maxX, short maxY);

private:
    fixed12_4_t m_boundingRadius;
};

#endif
