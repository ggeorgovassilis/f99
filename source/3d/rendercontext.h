#ifndef RENDERCONTEXT_H
#define RENDERCONTEXT_H

#include "../graphics/graphics.h"
#include "dirtyregions.h"
#include "vector.h"

struct RenderContext {
    // Face visibility mask for axis-aligned objects, computed once per frame
    // from the camera look direction (see Engine3D::computeGlobalFaceMask).
    uchar globalFaceMask;

    // Bit values for globalFaceMask.
    enum FaceMaskBits {
        FACE_FRONT  = (1 << 0), // -Z
        FACE_BACK   = (1 << 1), // +Z
        FACE_RIGHT  = (1 << 2), // +X
        FACE_LEFT   = (1 << 3), // -X
        FACE_TOP    = (1 << 4), // +Y
        FACE_BOTTOM = (1 << 5)  // -Y (currently not rendered)
    };

    RenderGfx& gfx;
    DirtyRegions& dirty;
    // Camera / Projection params
    fixed12_4_t zNear;
    short focal;
    ushort halfW, halfH;

    // Simulation state exposed to decorations (cockpit instruments etc)
    fixed12_4_t observerSpeed;

    // Observer state (for debug diagnostics)
    Vector3L observerPos;
    angle_t observerYaw;
    angle_t observerPitch;
    angle_t observerRoll;

    // Cached camera rotation terms for GroundSurface (Matrix3x3HP rows 0 and 2).
    // Populated by Engine3D once per frame to avoid per-tile matrix access.
    fixed2_14_t groundRot00, groundRot01, groundRot02;
    fixed2_14_t groundRot20, groundRot21, groundRot22;

    // Per-object scaling shift applied to far-visible objects to keep large
    // offsets representable in Q12.4 without changing their apparent size.
    uchar objectScaleShift;

        RenderContext(RenderGfx& g, DirtyRegions& d, fixed12_4_t zn, short f,
                                    ushort hw, ushort hh, fixed12_4_t obsSpeed, const Vector3L& obsPos,
                                    angle_t yaw, angle_t pitch, angle_t roll)
            : globalFaceMask(0), gfx(g), dirty(d), zNear(zn), focal(f), halfW(hw), halfH(hh),
                    observerSpeed(obsSpeed), observerPos(obsPos), observerYaw(yaw),
                    observerPitch(pitch), observerRoll(roll),
                    groundRot00(0), groundRot01(0), groundRot02(0),
                groundRot20(0), groundRot21(0), groundRot22(0), objectScaleShift(0) {}

        // Backward-compatible constructor (observer defaults to zero).
        RenderContext(RenderGfx& g, DirtyRegions& d, fixed12_4_t zn, short f, ushort hw,
                                    ushort hh)
            : globalFaceMask(0), gfx(g), dirty(d), zNear(zn), focal(f), halfW(hw), halfH(hh),
                    observerSpeed(0), observerPos(0, 0, 0), observerYaw(0), observerPitch(0),
                    observerRoll(0),
                    groundRot00(0), groundRot01(0), groundRot02(0),
                groundRot20(0), groundRot21(0), groundRot22(0), objectScaleShift(0) {}
};

#endif
