#ifndef GROUNDSURFACE_H
#define GROUNDSURFACE_H

#include "object3d.h"

// A single-color flat ground patch (XZ plane, constant Y).
// Intended to be rendered as a background layer (after horizon fill, before
// other objects) so it never paints over other geometry.
class GroundSurface : public Object3D {
  public:
    // Dimensions are full width and full depth in object units.
    GroundSurface(ushort width, ushort depth, uchar color);

    virtual void render(const RenderContext &ctx,
                        const Matrix3x3HP &viewRotation,
                        const Vector3 &viewSpaceOffset,
                        fixed28_4_t observerDistance) const;

  private:
    // Simplified rectangle rendering for distant patches (LOD impostor).
    // Skips rotation and parallelogram rasterization; draws an axis-aligned
    // rectangle using the precomputed screen center and scale.
    void renderLowLOD(const RenderContext &ctx,
                           const ScreenPoint &center,
                           fixed16_16_t scale) const;

    short m_halfWidth;
    short m_halfDepth;
    uchar m_color;
};

#endif
