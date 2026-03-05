#ifndef MOUNTAIN3D_H
#define MOUNTAIN3D_H

#include "object3d.h"

struct RenderContext;

// Mountain3D is a simple trihedral (tetrahedral sides only): three triangular
// faces meeting at an apex. The base is not rendered.
class Mountain3D : public Object3D {
  public:
    // baseSize: approximate diameter of the base in object units.
    // height: apex height above the base plane.
    Mountain3D(ushort baseSize, ushort height,
               uchar colorSide0, uchar colorSide1, uchar colorSide2);

    virtual ~Mountain3D() {}

    virtual void render(const RenderContext &ctx,
                        const Matrix3x3HP &viewRotation,
                        const Vector3 &viewSpaceOffset,
                        fixed28_4_t observerDistance) const;

  private:
    Vector3s m_vertices[4];
    // Three side faces; each entry is 3 vertex indices into m_vertices.
    // Winding is chosen so face normals point outward in object space.
    uchar m_faceVerts[3][3];
    // Precomputed outward-facing face normals in object space, scaled to
    // prevent overflow during render-time backface culling.
    Vector3s m_faceNormals[3];
    uchar m_colors[3];

    short m_baseSize;
    short m_height;

    // LOD: far-distance impostor — fills a small rectangle at the projected
    // mountain center using the most camera-facing face color.
    void renderAsImpostor(const RenderContext &ctx,
                          const Matrix3x3HP &viewRotation,
                          const Vector3 &viewSpaceOffset) const;
};

#endif
