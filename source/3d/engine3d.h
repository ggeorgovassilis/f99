#ifndef ENGINE3D_H
#define ENGINE3D_H

#include "math3d.h"
#include "object3d.h"
#include "observer.h"
#include "../graphics/graphics.h"
#include "../scene/scene.h"
#include "../renderer/cockpit.h"
#include "../horizon/horizon.h"

// Scales Object3D::visibilityDistance by 2^shift when performing visibility
// culling. This allows larger effective draw distances without changing the
// Q12.4 storage type.
//
// Keep it small to avoid overflow surprises.
#define ENGINE3D_VISIBILITY_DISTANCE_SHIFT 3

struct RenderContext;
class DirtyRegions;

struct ObjectDistance {
    ushort index;
  int distance; // View-space Z (depth) used for painter sorting
    Vector3 viewSpaceOffset;
  fixed28_4_t observerDistance; // Manhattan distance in view units (Q28.4)
  uchar objectScaleShift;
};

class Engine3D {
  public:
    // Default cockpit height (legacy 640x350 layout used 140px cockpit).
    static const ushort DEFAULT_COCKPIT_HEIGHT_PX = 140;
    static const ushort DEFAULT_SCREEN_HEIGHT_PX = 350;
    static const ushort MIN_WORLD_VIEW_HEIGHT_PX = 32;

    fixed12_4_t aspectRatio;
    short focalLength;

    // Construct the 3D engine.
    // Does not touch graphics state.
    // cockpitHeightPx==0 selects a default based on screen height.
    Engine3D(ushort width, ushort height, ushort cockpitHeightPx = 0);
    // Destructor.
    ~Engine3D() {};

    // Render the full scene using the observer's view matrix.
    // Conventions: scene objects are depth-sorted (painter's algorithm) and
    // rendered directly to the graphics context;
    // scene.getNumObjects() should be <= MAX_SCENE_OBJECTS.
    void renderScene(const Scene &scene, const Observer &observer,
                     RenderGfx &gfx, DirtyRegions &dirty,
                     DirtyRegions &previousDirty,
                     fixed12_4_t observerSpeed,
                     bool forceFullClear = false);
    // Set the viewport size in pixels.
    // Expectations: width and height are positive; updates cached
    // half-dimensions.
    void setViewport(ushort width, ushort height);

    // Returns the current world-view height in pixels.
    ushort getWorldViewHeightPx() const { return (ushort)(halfHeight * 2); }

    // Set perspective projection parameters in 12.4 fixed-point.
    // Conventions: aspect scales X (typically height/width in fixed); zNear and
    // zFar are positive view-space distances with zFar > zNear.
    void setProjection(fixed12_4_t aspect, fixed12_4_t zNear, fixed12_4_t zFar);

  private:
    // Updates cached pinhole focal lengths (in pixels) based on the current
    // viewport and a fixed vertical field-of-view (vFOV).
    void updateFocalLengths();

    static ushort defaultCockpitHeightPxForScreen(ushort screenH);
    static ushort computeCockpitHeightPxForScreen(ushort screenH,
                                                  ushort desiredCockpitHeightPx);
    // Phase 1: visibility checks + painter's algorithm sorting.
    // Iterates over all generic objects, performs frustum and distance culling,
    // transforms visible objects into view space, and sorts them by depth.
    ushort collectAndSortVisibleObjects(const Scene &scene,
                    const Matrix3x3HP &viewTransformHP,
                    const Vector3L &observerPos);

    // Phase 2: background redraw for page flipping.
    // Clears the dirty regions from the previous frame by redrawing the horizon.
    void drawHorizonAndClearDirty(RenderGfx &gfx, const Observer &observer,
                                  DirtyRegions &previousDirty,
                                  bool forceFullClear);

    // Phase 3: compute global face visibility mask for axis-aligned objects.
    // Computes which faces of axis-aligned objects (like cuboids) are visible
    // based on the current view transformation.
    uchar computeGlobalFaceMask(const Matrix3x3HP &viewTransformHP) const;

    // Phase 4: render scene objects.
    // Renders the sorted objects from back to front (painter's algorithm).
    void renderObjects(const Scene &scene, const Matrix3x3HP &viewTransformHP,
                       ushort numSortedObjects, RenderContext &ctx);

    // Background pass: render ground surfaces (after horizon fill, before
    // painter-sorted objects) so they never overdraw other geometry.
    // Ground surfaces are rendered without depth sorting as they are assumed
    // to be flat on the ground plane.
    void renderGroundSurfaces(const Scene &scene,
                  const Matrix3x3HP &viewTransformHP,
                  const Vector3L &observerPos,
                  RenderContext &ctx);

    // Phase 5: render decorations (HUD-like overlays).
    void renderDecorations(RenderContext &ctx, const Scene &scene,
                           const Observer &observer);

    // Helper methods for drawObject
    bool isObjectVisible(const Object3D &obj, const Vector3 &relativePos,
               const Vector3 &viewSpaceOffset) const;

    bool isWithinVisibilityDistance(const Vector3 &relativePos,
                    const Object3D &obj,
                    fixed28_4_t &outObserverDistance);

    // Helper for collectAndSortVisibleObjects
    // Processes a single object: calculates distance, performs culling,
    // and computes view-space coordinates.
    bool processObjectForSorting(const Object3D &obj,
                                 const Matrix3x3HP &viewTransformHP,
                                 const Vector3L &observerPos,
                                 ObjectDistance &outDist);

    // Helper for renderGroundSurfaces
    // Processes and renders a single ground surface patch.
    void processGroundSurface(const Object3D &obj,
                              const Matrix3x3HP &viewTransformHP,
                              const Vector3L &observerPos,
                              RenderContext &ctx,
                              bool haveConstY,
                              fixed12_4_t ryConst,
                              short yTermXConst,
                              short yTermYConst);

    fixed12_4_t
        zNearPlane; // used for near-plane clipping/culling in view space
    fixed12_4_t zFarPlane;

    // Cached integer half-dimensions for faster projection
    ushort halfWidth;
    ushort halfHeight;
    uchar frameCounter;

    ushort screenWidth;
    ushort screenHeight;
    ushort cockpitHeightPx;
    long halfWidth_over_focalLength_fixed8;
    long halfHeight_over_focalLength_fixed8;

    ObjectDistance sortedObjects[SCENE_MAX_OBJECTS];
    Cockpit cockpit;
    Horizon horizon;
};

#endif
