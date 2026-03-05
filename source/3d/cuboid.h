#ifndef CUBOID_H
#define CUBOID_H

#include "object3d.h"

class Cuboid : public Object3D {
  public:
    // Constructs a rectangular cuboid centered at the origin.
    // Dimensions are full width, height, depth.
    Cuboid(ushort width, ushort height, ushort depth, uchar colorFront,
           uchar colorSide, uchar colorTop);

    virtual ~Cuboid() {}

    virtual void render(const RenderContext &ctx,
                        const Matrix3x3HP &viewRotation,
                        const Vector3 &viewSpaceOffset,
                        fixed28_4_t observerDistance) const;


  private:
    Vector3s m_vertices[8];

    // Face colors (solid fill).
    uchar m_colorFront;
    uchar m_colorSide;
    uchar m_colorTop;

    // Cached half-extents in object units.
    short m_halfWidth;
    short m_halfHeight;
    short m_halfDepth;
    bool computeWeakPerspectiveBasis(const RenderContext &ctx,
                                    const Matrix3x3HP &viewRotation,
                                    const Vector3 &viewSpaceOffset,
                                    Object3D::WeakPerspectiveBasis &out) const;

    void renderAsSingleFace(const RenderContext &ctx,
                const Object3D::WeakPerspectiveBasis &basis,
                const Matrix3x3HP &viewRotation) const;
    void renderAsTrihedral(const RenderContext &ctx,
                           const Object3D::WeakPerspectiveBasis &basis) const;
                           
    void addDirtyForTrihedral(const RenderContext &ctx,
                                         const Object3D::WeakPerspectiveBasis &b) const;
  protected:
};

#endif
