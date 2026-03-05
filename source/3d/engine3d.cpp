#include "engine3d.h"
#include "rendercontext.h"
#include "fixedarithmetics.h"
#include "../debug/debug.h"
#include "../scene/scene.h"
#include "../simulation/flightmodel.h"
#include <stdlib.h>
#include "../misc/utils.h"
#include "../horizon/horizon.h"
#include "../debug/statcounters.h"
#include <assert.h>
#include "../misc/vscodequirks.h"

// Safe range for screen coordinates to prevent 16-bit overflow in rasterizer

// Vertical FOV (rectilinear/pinhole). We compute focal length from:
//   fy = (H/2) / tan(vFOV/2)
// Use fixed-point focal lengths to avoid trig at runtime.
#define FOV_70 93595L

static const long FOV = FOV_70;
static const ushort MAX_INCREMENTAL_HORIZON_CLEAR_REGIONS = 24;
static const ushort INCREMENTAL_HORIZON_CLEAR_FULL_AREA_SHIFT = 1; // 1/2 area

namespace {

static inline long visibilityBaseShiftedRaw32(const Object3D &obj) {
    const fixed12_4_t visibilityDistance = obj.visibilityDistance;
    if (visibilityDistance.raw16() <= 0) {
        return 0;
    }
    return ((long)visibilityDistance.raw16())
           << ENGINE3D_VISIBILITY_DISTANCE_SHIFT;
}

static inline long visibilityEffRaw32(const Object3D &obj) {
    long visEff = visibilityBaseShiftedRaw32(obj);
    if (visEff <= 0) {
        return 0;
    }

    if (obj.hasType(OBJ_FAR_VISIBLE)) {
        // Mountains: keep visible much farther (roughly 10x).
        visEff *= 10L;
    }
    return visEff;
}

static inline bool passesGroundDepthCulling(const Object3D &obj,
                                            fixed12_4_t viewZ,
                                            fixed12_4_t zNearPlane) {
    const long boundingRadius = (long)obj.getBoundingRadius().raw16();
    const long zRaw = (long)viewZ.raw16();

    // Near-plane: cull only when the whole ground patch is behind near plane.
    if (zRaw + boundingRadius < (long)zNearPlane.raw16()) {
        g_stats.incCullDist();
        return false;
    }

    // Fog/visibility distance along view Z with spherical margin.
    const long visEff = visibilityBaseShiftedRaw32(obj);
    if (visEff > 0 && zRaw - boundingRadius > visEff) {
        g_stats.incCullDist();
        return false;
    }

    return true;
}

// Multiply three Q12.4 components by three Q2.14 matrix entries,
// sum the results and clamp to Q12.4.
static inline fixed12_4_t mul3_clamp(short vx, short vy, short vz,
                                     fixed2_14_t m0, fixed2_14_t m1,
                                     fixed2_14_t m2) {
    const short t0 = fixedMul14(vx, (short)m0);
    const short t1 = fixedMul14(vy, (short)m1);
    const short t2 = fixedMul14(vz, (short)m2);
    const long acc = (long)t0 + (long)t1 + (long)t2;
    return clampFixed12_4(acc);
}

// Clamp the sum of three already-multiplied terms.
static inline fixed12_4_t clamp_sum3(short t0, short t1, short t2) {
    const long acc = (long)t0 + (long)t1 + (long)t2;
    return clampFixed12_4(acc);
}

} // namespace

int compareObjects(const void *a, const void *b) {
    const ObjectDistance *objA = (const ObjectDistance *)a;
    const ObjectDistance *objB = (const ObjectDistance *)b;
    int diff = objB->distance - objA->distance;
    if (diff != 0) {
        return diff;
    }
    // Stable sort fallback: Preserve creation order (foundation before
    // buildings)
    return (int)objA->index - (int)objB->index;
}

Engine3D::Engine3D(ushort width, ushort height, ushort cockpitHeightPx_)
    : aspectRatio(FIXED_ONE), focalLength(0), zNearPlane(INT_TO_FIXED(10)),
      zFarPlane(INT_TO_FIXED(32767)), halfWidth(0), halfHeight(0),
      frameCounter(0), screenWidth(0), screenHeight(0),
      cockpitHeightPx(
          computeCockpitHeightPxForScreen(height, cockpitHeightPx_)),
      cockpit(cockpitHeightPx) {
    logf("Engine3D constructor");
    setViewport(width, height); // This will calc focal lengths
}

void Engine3D::updateFocalLengths() {
    // Compute focal length in pixels for a fixed 70° vertical FOV.
    // Round-to-nearest: add 0.5 ulp in Q16.16.
    const long fy = (((long)halfHeight * FOV) + 0x8000L) >> 16;
    focalLength = clampShort(fy);
    // inflating halfWidth/halfHeight for extra precision. Shifts are faster than multiplies.
    halfWidth_over_focalLength_fixed8 = ((long)halfWidth << 8) / focalLength;
    halfHeight_over_focalLength_fixed8 = ((long)halfHeight << 8) / focalLength;
    horizon.setFocalLength(focalLength);
}

ushort Engine3D::defaultCockpitHeightPxForScreen(ushort screenH) {
    // Scale legacy cockpit height (140px at 350px screen) to current screen.
    // Rounded to nearest.
    const unsigned long scaled =
        ((unsigned long)screenH * (unsigned long)DEFAULT_COCKPIT_HEIGHT_PX +
         (unsigned long)(DEFAULT_SCREEN_HEIGHT_PX / 2)) /
        (unsigned long)DEFAULT_SCREEN_HEIGHT_PX;
    ushort h = (ushort)scaled;
    // Keep a reasonable minimum so the separator/panels have room.
    if (h < 40)
        h = 40;
    return h;
}

ushort
Engine3D::computeCockpitHeightPxForScreen(ushort screenH,
                                          ushort desiredCockpitHeightPx) {
    ushort desiredCockpitH = desiredCockpitHeightPx;
    if (desiredCockpitH == 0) {
        desiredCockpitH = defaultCockpitHeightPxForScreen(screenH);
    }

    if (desiredCockpitH > screenH) {
        desiredCockpitH = screenH;
    }

    if (screenH > MIN_WORLD_VIEW_HEIGHT_PX) {
        const ushort maxCockpitH = (ushort)(screenH - MIN_WORLD_VIEW_HEIGHT_PX);
        if (desiredCockpitH > maxCockpitH) {
            desiredCockpitH = maxCockpitH;
        }
    }

    return desiredCockpitH;
}

void Engine3D::setViewport(ushort width, ushort height) {
    screenWidth = width;
    screenHeight = height;
    halfWidth = width >> 1;

    // The 3D world is rendered only into the upper portion of the screen.
    // Reserve space at the bottom for cockpit/UI.
    ushort desiredCockpitH =
        computeCockpitHeightPxForScreen(height, cockpitHeightPx);

    ushort effectiveH = height;
    if (height > MIN_WORLD_VIEW_HEIGHT_PX) {
        // desiredCockpitH is already clamped by
        // computeCockpitHeightPxForScreen().
        effectiveH = (ushort)(height - desiredCockpitH);
    }

    // Persist the clamped value so callers can query/get deterministic
    // behavior.
    cockpitHeightPx = desiredCockpitH;
    cockpit.setHeightPx(cockpitHeightPx);
    halfHeight = effectiveH >> 1;

    updateFocalLengths();

    cockpit.invalidate();
}

void Engine3D::setProjection(fixed12_4_t aspect, fixed12_4_t zNear,
                             fixed12_4_t zFar) {
    // Set perspective projection parameters
    aspectRatio = aspect;
    zNearPlane = zNear;
    zFarPlane = zFar;

    updateFocalLengths();
}

bool Engine3D::isObjectVisible(const Object3D &obj, const Vector3 &relativePos,
                               const Vector3 &viewSpaceOffset) const {

    const fixed12_4_t vz = viewSpaceOffset.z;
    // Object-level culling
    // Object Distance Culling (Fog) - optimization

    // Ground surfaces do their own near-plane clipping and are rendered as a
    // background layer.
    // Frustum culling
    // For a pinhole camera:
    //   screenX = focal * x / z, and visible if |screenX| <= halfWidthPx
    // => |x| <= z * halfWidthPx / focal
    // Same for Y.
    //
    // Protect against misconfiguration; focal lengths should be > 0.
    assert(focalLength != 0);

    const long rVal = (long)obj.getBoundingRadius().raw16();

    // Vertical check in view units: |y| <= z * halfHeightPx / focal + radius
    const long yLimit = ((long)vz.raw16() * halfHeight_over_focalLength_fixed8) >> 8;
    if ((long)viewSpaceOffset.y.raw16() > yLimit + rVal ||
        (long)viewSpaceOffset.y.raw16() < -(yLimit + rVal)) {
        return false;
    }

    // Horizontal check in view units: |x| <= z * halfWidthPx / focal + radius

    const long xLimit = ((long)vz.raw16() * halfWidth_over_focalLength_fixed8) >> 8;
    if ((long)viewSpaceOffset.x.raw16() > xLimit + rVal ||
        (long)viewSpaceOffset.x.raw16() < -(xLimit + rVal)) {
        return false;
    }

    // Object Normal Culling
    if (obj.cullNormal.x != 0 || obj.cullNormal.y != 0 ||
        obj.cullNormal.z != 0) {
        // Dot Product in World Space: relativePos . cullNormal
        // Since rotation preserves dot product (orthogonal matrix), we can skip
        // rotating the normal. relativePos is Q12.4, cullNormal is integer.
        long dot = (long)relativePos.x.raw16() * obj.cullNormal.x +
                   (long)relativePos.y.raw16() * obj.cullNormal.y +
                   (long)relativePos.z.raw16() * obj.cullNormal.z;

        if (dot > 0) {
            g_stats.incCullDot();
            return false;
        }
    }

    return true;
}

bool Engine3D::isWithinVisibilityDistance(const Vector3 &relativePos,
                                          const Object3D &obj,
                                          fixed28_4_t &outObserverDistance) {
    outObserverDistance = manhattanAbsRaw12_4_to_28_4(
        relativePos.x, relativePos.y, relativePos.z);
    const long distanceToObject = outObserverDistance.raw32();

    const long visEff = visibilityBaseShiftedRaw32(obj);
    return (visEff <= 0) ? true : (distanceToObject < visEff);
}

bool Engine3D::processObjectForSorting(const Object3D &obj,
                                       const Matrix3x3HP &viewTransformHP,
                                       const Vector3L &observerPos,
                                       ObjectDistance &outDist) {
    const fixed28_4_t dxL = obj.position.x - observerPos.x;
    const fixed28_4_t dyL = obj.position.y - observerPos.y;
    const fixed28_4_t dzL = obj.position.z - observerPos.z;

    // Object Distance Culling (Fog) - optimization.
    // Use 32-bit raw Q28.4 so far-visible objects can cull at long range
    // without relying on Q12.4 conversion.
    const long absDx = iabs_long(dxL.raw32());
    const long absDy = iabs_long(dyL.raw32());
    const long absDz = iabs_long(dzL.raw32());
    const long distanceToObject = absDx + absDy + absDz;

    const long visEff = visibilityEffRaw32(obj);
    if (visEff > 0 && distanceToObject >= visEff) {
        g_stats.incCullDist();
        return false;
    }

    Vector3 relativePos;
    fixed12_4_t rx, ry, rz;

    uchar objectScaleShift = 0;

    const bool okX = fixed12_4_try_from_fixed28_4(dxL, rx);
    const bool okY = fixed12_4_try_from_fixed28_4(dyL, ry);
    const bool okZ = fixed12_4_try_from_fixed28_4(dzL, rz);

    if (!(okX && okY && okZ)) {
        if (!obj.hasType(OBJ_FAR_VISIBLE)) {
            return false;
        }
        // Too far for Q12.4: scale down to keep direction stable.
        scaleIntoFixed12_4(dxL.raw32(), dyL.raw32(), dzL.raw32(), rx, ry, rz,
                           objectScaleShift);
    }

    relativePos.x = rx;
    relativePos.y = ry;
    relativePos.z = rz;

    // Hoist matrix elements used by explicit rotation to reduce repeated
    // loads from viewTransformHP in the object loop.
    const fixed2_14_t(&m)[3][3] = viewTransformHP.m;

    // Early-out: compute view-space Z first (3 multiplies) and apply Z-only
    // culls. For survivors, compute X/Y directly and reuse Z to avoid a
    // second Z rotation.
    const fixed12_4_t vz =
        mul3_clamp(relativePos.x.raw16(), relativePos.y.raw16(),
                   relativePos.z.raw16(), m[0][2], m[1][2], m[2][2]);

    // Object Distance Culling (Fog) - uses view-space depth.
    if (visEff > 0 && (long)vz.raw16() > visEff) {
        g_stats.incCullDist();
        return false;
    }

    Vector3 viewSpaceOffset;
    viewSpaceOffset.z = vz;
    viewSpaceOffset.x =
        mul3_clamp(relativePos.x.raw16(), relativePos.y.raw16(),
                   relativePos.z.raw16(), m[0][0], m[1][0], m[2][0]);

    viewSpaceOffset.y =
        mul3_clamp(relativePos.x.raw16(), relativePos.y.raw16(),
                   relativePos.z.raw16(), m[0][1], m[1][1], m[2][1]);

    // Near/Far culling using bounding sphere in view space.
    if (!isObjectVisible(obj, relativePos, viewSpaceOffset)) {
        return false;
    }

    // Store raw Q12.4 view-space Z in int; compareObjects sorts by this
    // monotonic depth key (far -> near), not by pixel units.
    outDist.distance = viewSpaceOffset.z;
    outDist.viewSpaceOffset = viewSpaceOffset;
    outDist.observerDistance = fixed28_4_t(distanceToObject);
    outDist.objectScaleShift = objectScaleShift;
    return true;
}

ushort Engine3D::collectAndSortVisibleObjects(const Scene &scene,
                                           const Matrix3x3HP &viewTransformHP,
                                           const Vector3L &observerPos) {
    ushort numSortedObjects = 0;

    const ushort numSceneObjects = scene.getNumGenericObjects();
    for (ushort i = 0; i < numSceneObjects; i++) {
        assert(numSortedObjects < SCENE_MAX_OBJECTS);

        const Object3D &obj = *scene.getGenericObject(i);
        ObjectDistance outDist;
        if (processObjectForSorting(obj, viewTransformHP, observerPos,
                                    outDist)) {
            outDist.index = (ushort)i;
            sortedObjects[numSortedObjects] = outDist;
            numSortedObjects++;
        }
    }

    qsort(sortedObjects, numSortedObjects, sizeof(ObjectDistance),
          compareObjects);
    return numSortedObjects;
}

void Engine3D::processGroundSurface(const Object3D &obj,
                                    const Matrix3x3HP &viewTransformHP,
                                    const Vector3L &observerPos,
                                    RenderContext &ctx, bool haveConstY,
                                    fixed12_4_t ryConst, short yTermXConst,
                                    short yTermYConst) {
    fixed12_4_t rx, ry, rz;
    // avoid "flashing" of far-away ground patches due to overflows
    if (!fixed12_4_try_from_fixed28_4(obj.position.x - observerPos.x, rx) ||
        !fixed12_4_try_from_fixed28_4(obj.position.z - observerPos.z, rz)) {
        return;
    }

    fixed28_4_t observerDistance = 0;
    if (haveConstY && obj.position.y == 0) {
        ry = ryConst;
    } else if (!fixed12_4_try_from_fixed28_4(obj.position.y - observerPos.y,
                                             ry)) {
        return;
    }

    Vector3 relativePos;
    relativePos.x = rx;
    relativePos.y = ry;
    relativePos.z = rz;
    if (!isWithinVisibilityDistance(relativePos, obj, observerDistance)) {
        return;
    }

    // Hoist a reference to the rotation matrix to reduce memory traffic.
    const fixed2_14_t(&m)[3][3] = viewTransformHP.m;

    // Compute view-space Z first so depth culling can reject before X/Y.
    Vector3 viewSpaceOffset;
    viewSpaceOffset.z =
        mul3_clamp((short)rx, (short)ry, (short)rz, m[0][2], m[1][2], m[2][2]);

    // Ground-only depth culling: near/fog sphere tests in view Z.
    if (!passesGroundDepthCulling(obj, viewSpaceOffset.z, zNearPlane)) {
        return;
    }

    // Finish X/Y only for surviving patches.
    short yTermX = yTermXConst;
    short yTermY = yTermYConst;
    if (!(haveConstY && obj.position.y == 0)) {
        yTermX = fixedMul14((short)ry, m[1][0]);
        yTermY = fixedMul14((short)ry, m[1][1]);
    }

    const short xTermX = fixedMul14((short)rx, m[0][0]);
    const short xTermZ = fixedMul14((short)rz, m[2][0]);
    const short yTermXComp = fixedMul14((short)rx, m[0][1]);
    const short yTermZComp = fixedMul14((short)rz, m[2][1]);
    viewSpaceOffset.x = clamp_sum3(xTermX, yTermX, xTermZ);
    viewSpaceOffset.y = clamp_sum3(yTermXComp, yTermY, yTermZComp);

    // Ground patches are clipped in their own renderer and can legitimately
    // extend beyond the viewport, so we intentionally skip center-based
    // frustum culling here.

    obj.render(ctx, viewTransformHP, viewSpaceOffset, observerDistance);
}

void Engine3D::renderGroundSurfaces(const Scene &scene,
                                    const Matrix3x3HP &viewTransformHP,
                                    const Vector3L &observerPos,
                                    RenderContext &ctx) {
    // Ground surfaces are always flat and on the ground (Y=0 in world space).
    // When that holds (and observerY fits in Q12.4), relativePos.y is constant
    // across all such objects: ry = 0 - observerY. Exploit that to avoid a
    // per-object fixed conversion and reduce hot-path work.
    fixed12_4_t ryConst = 0;
    const bool haveConstY =
        fixed12_4_try_from_fixed28_4(-observerPos.y, ryConst);

    // Hoist a reference to the rotation matrix to reduce memory traffic.
    const fixed2_14_t(&m)[3][3] = viewTransformHP.m;

    // Constant-Y contribution already scaled to Q12.4.
    const short yTermXConst =
        haveConstY ? fixedMul14((short)ryConst, m[1][0]) : (short)0;
    const short yTermYConst =
        haveConstY ? fixedMul14((short)ryConst, m[1][1]) : (short)0;

    const ushort numSceneObjects = scene.getNumBackgroundObjects();
    for (ushort i = 0; i < numSceneObjects; ++i) {
        const Object3D &obj = *scene.getBackgroundObject(i);
        assert(obj.hasType(OBJ_GROUND));
        processGroundSurface(obj, viewTransformHP, observerPos, ctx, haveConstY,
                             ryConst, yTermXConst, yTermYConst);
    }
}

void Engine3D::drawHorizonAndClearDirty(RenderGfx &gfx,
                                        const Observer &observer,
                                        DirtyRegions &previousDirty,
                                        bool forceFullClear) {
    const ushort worldH = (ushort)(halfHeight * 2);

    if (!forceFullClear && previousDirty.getCount() == 0) {
        return;
    }

    horizon.prepare(observer, gfx.getWidth(), worldH);

    if (forceFullClear) {
        Rectangle window = {0, 0, gfx.getWidth(), worldH};
        horizon.draw(gfx, window);
        previousDirty.clear();
        return;
    }

    // Clear previous frame's dirty regions by redrawing horizon (background)
    const ushort numRegions = previousDirty.getCount();
    const Rectangle *regions = previousDirty.getRegions();

    // If the previous frame dirtied a large fraction of the viewport (or too
    // many disjoint regions), it can be faster to do one full clear.
    // This is intentionally conservative: it trades a bit more fill bandwidth
    // for much less per-region overhead.
    long dirtyArea = 0;
    const long fullArea = (long)gfx.getWidth() * (long)worldH;
    for (uchar k = 0; k < numRegions; ++k) {
        ushort y1 = (ushort)regions[k].y;
        ushort y2ex = (ushort)(regions[k].y + regions[k].height);
        if (y2ex <= 0 || y1 >= (ushort)worldH) {
            continue;
        }
        y1 = clamps(y1, 0, worldH);
        y2ex = clamps(y2ex, 0, worldH);
        const ushort h = y2ex - y1;
        if (h <= 0)
            continue;
        dirtyArea += (long)regions[k].width * (long)h;
        // Early break if we already crossed the threshold.
        if (dirtyArea > (fullArea >> 1))
            break;
    }
    if (numRegions > MAX_INCREMENTAL_HORIZON_CLEAR_REGIONS ||
        dirtyArea > (fullArea >> INCREMENTAL_HORIZON_CLEAR_FULL_AREA_SHIFT)) {
        Rectangle window = {0, 0, gfx.getWidth(), worldH};
        horizon.draw(gfx, window);
        previousDirty.clear();
        return;
    }

    for (ushort k = 0; k < numRegions; ++k) {
        // Intersect dirty rectangle with the world-view area.
        ushort y1 = regions[k].y;
        ushort y2ex = regions[k].y + regions[k].height;
        if (y2ex <= 0 || y1 >= worldH) {
            continue;
        }
        y1 = clamps(y1, 0, worldH);
        y2ex = clamps(y2ex, 0, worldH);
        if (y1 >= y2ex) {
            continue;
        }

        Rectangle vp;
        vp.x = regions[k].x;
        vp.y = (ushort)y1;
        vp.width = regions[k].width;
        vp.height = (ushort)(y2ex - y1);
        horizon.draw(gfx, vp);
    }
    previousDirty.clear();
}

uchar Engine3D::computeGlobalFaceMask(
    const Matrix3x3HP &viewTransformHP) const {
    uchar globalFaceMask = 0;

    // This optimization works because all such objects share the same
    // world-space orientation. We check the Z-axis of Camera in World Space
    // (Look Direction)
    const short d0 = viewTransformHP.m[0][2];
    const short d1 = viewTransformHP.m[1][2];
    const short d2 = viewTransformHP.m[2][2];

    // X-axis faces
    if (d0 > 0)
        globalFaceMask |= RenderContext::FACE_LEFT; // Left Face (-X)
    else
        globalFaceMask |= RenderContext::FACE_RIGHT; // Right Face (+X)
    // Y-axis faces
    // Include the horizon-level case (d1 == 0) to avoid edge-case popping
    // when pitch is near zero.
    if (d1 <= 0)
        globalFaceMask |= RenderContext::FACE_TOP; // Top Face (+Y)
    // Bottom Face (+Y camera-down case) is intentionally omitted: cockpit
    // perspective does not expose meaningful undersides for our objects.
    // Z-axis faces
    if (d2 > 0)
        globalFaceMask |= RenderContext::FACE_FRONT; // Front Face (-Z)
    else
        globalFaceMask |= RenderContext::FACE_BACK; // Back Face (+Z)

    return globalFaceMask;
}

void Engine3D::renderObjects(const Scene &scene,
                             const Matrix3x3HP &viewTransformHP,
                             ushort numSortedObjects, RenderContext &ctx) {

    ctx.globalFaceMask = computeGlobalFaceMask(viewTransformHP);
    for (ushort i = 0; i < numSortedObjects; i++) {
        const Object3D *obj = scene.getGenericObject(sortedObjects[i].index);
        ctx.objectScaleShift = sortedObjects[i].objectScaleShift;
        obj->render(ctx, viewTransformHP, sortedObjects[i].viewSpaceOffset,
                    sortedObjects[i].observerDistance);
    }
    ctx.objectScaleShift = 0;
}

void Engine3D::renderDecorations(RenderContext &ctx, const Scene &scene,
                                 const Observer &observer) {
    cockpit.render(ctx, observer, scene);
}

void Engine3D::renderScene(const Scene &scene, const Observer &observer,
                           RenderGfx &gfx, DirtyRegions &dirty,
                           DirtyRegions &previousDirty,
                           fixed12_4_t observerSpeed, bool forceFullClear) {
    Matrix3x3HP viewTransformHP = observer.getViewMatrixHP();
    Vector3L observerPos = observer.getPosition();
    gfx.beginFrame();

    // Draw cockpit once per page; it's outside the 3D render area.

    frameCounter = (uchar)((frameCounter + 1) & 0xFF);

    // 1. Visibility checks + distance sorting.
    const ushort numSortedObjects =
        collectAndSortVisibleObjects(scene, viewTransformHP, observerPos);

    // 2. Clear previous frame background via horizon redraw.
    drawHorizonAndClearDirty(gfx, observer, previousDirty, forceFullClear);

    RenderContext ctx(gfx, dirty, zNearPlane, focalLength, halfWidth,
                      halfHeight, observerSpeed, observerPos, observer.getYaw(),
                      observer.getPitch(), observer.getRoll());

    // Cache rotation terms needed by GroundSurface so each tile doesn't have
    // to repeatedly access the full matrix.
    ctx.groundRot00 = viewTransformHP.m[0][0];
    ctx.groundRot01 = viewTransformHP.m[0][1];
    ctx.groundRot02 = viewTransformHP.m[0][2];
    ctx.groundRot20 = viewTransformHP.m[2][0];
    ctx.groundRot21 = viewTransformHP.m[2][1];
    ctx.groundRot22 = viewTransformHP.m[2][2];

    // 2b. Draw ground surfaces as background geometry (still contributes to
    // dirty regions).
    renderGroundSurfaces(scene, viewTransformHP, observerPos, ctx);
    // 3. Draw objects.
    renderObjects(scene, viewTransformHP, numSortedObjects, ctx);

    // 4. Draw decorations.
    renderDecorations(ctx, scene, observer);

    gfx.endFrame();

    gfx.submitPage();
}
