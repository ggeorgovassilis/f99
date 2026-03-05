#include "mountain3d.h"
#include "rendercontext.h"
#include "fixedarithmetics.h"
#include "math3d.h"
#include "../misc/utils.h"
#include <assert.h>
#include "../misc/vscodequirks.h"

namespace {

struct ViewVertex {
    long x;
    long y;
    long z;
};

struct LongScreenPoint {
    long x;
    long y;
};

static inline ViewVertex addOffset(const ViewVertex &rot, const Vector3 &offset) {
    ViewVertex v;
    v.x = rot.x + (long)offset.x.raw16();
    v.y = rot.y + (long)offset.y.raw16();
    v.z = rot.z + (long)offset.z.raw16();
    return v;
}

static inline ViewVertex rotateIntPointToView(const Vector3s &p,
                                             const Matrix3x3HP &m) {
    // Treat p as integer object units. Equivalent to rotating (p << 4) in Q12.4.
    // (int * Q2.14) >> 10 yields Q12.4.
    const long x = (long)p.x;
    const long y = (long)p.y;
    const long z = (long)p.z;

    ViewVertex out;
    const long accX = x * (long)m.m[0][0].raw16() + y * (long)m.m[1][0].raw16() +
                      z * (long)m.m[2][0].raw16();
    const long accY = x * (long)m.m[0][1].raw16() + y * (long)m.m[1][1].raw16() +
                      z * (long)m.m[2][1].raw16();
    const long accZ = x * (long)m.m[0][2].raw16() + y * (long)m.m[1][2].raw16() +
                      z * (long)m.m[2][2].raw16();

    // No clamping! Keep full intermediate precision/range.
    out.x = accX >> 10;
    out.y = accY >> 10;
    out.z = accZ >> 10;
    return out;
}

static inline LongScreenPoint projectPerspective(const RenderContext &ctx,
                                            const ViewVertex &v) {
    // v.{x,y,z} are raw Q12.4 in long storage. 
    // Projection offset in pixels is: dxPx = focal * x / z
    long zRaw = v.z;
    if (zRaw <= 0) {
        zRaw = 1;
    }

    const long numX = (long)ctx.focal * v.x;
    const long numY = (long)ctx.focal * v.y;

    const long offX = numX / zRaw;
    const long offY = numY / zRaw;

    LongScreenPoint out;
    out.x = (long)ctx.halfW + offX;
    out.y = (long)ctx.halfH - offY;
    return out;
}

static inline uchar isInsideNear(const ViewVertex &v, fixed12_4_t zNear) {
    return v.z >= (long)zNear.raw16();
}

static inline ViewVertex intersectAtNear(const ViewVertex &a,
                                        const ViewVertex &b,
                                        fixed12_4_t zNear) {
    // Compute intersection of segment a->b with plane z==zNear.
    // Use long math to avoid overflow when vertices are far apart.
    const long zA = a.z;
    const long zB = b.z;
    const long dz = zB - zA;
    // Caller ensures dz != 0 and that zNear is between zA and zB.
    const long delta = (long)zNear.raw16() - zA;

    ViewVertex out = a;
    out.z = (long)zNear.raw16();

    // out.x = a.x + (b.x - a.x) * delta / dz
    if (dz != 0) {
        {
            const long dx = b.x - a.x;
            const long long num = (long long)dx * (long long)delta;
            const long step = (long)(num / dz);
            out.x = a.x + step;
        }
        {
            const long dy = b.y - a.y;
            const long long num = (long long)dy * (long long)delta;
            const long step = (long)(num / dz);
            out.y = a.y + step;
        }
    }
    return out;
}

// Clips a triangle against the near plane z>=zNear. Returns 0..4 vertices.
static inline uchar clipTriangleToNear(const ViewVertex inTri[3],
                                    fixed12_4_t zNear,
                                    ViewVertex outPoly[4]) {
    ViewVertex tmp[4];
    uchar outCount = 0;

    for (uchar i = 0; i < 3; ++i) {
        const ViewVertex &cur = inTri[i];
        const ViewVertex &nxt = inTri[(i + 1) % 3];

        const uchar curIn = isInsideNear(cur, zNear);
        const uchar nxtIn = isInsideNear(nxt, zNear);

        if (curIn && nxtIn) {
            // Keep next.
            tmp[outCount++] = nxt;
        } else if (curIn && !nxtIn) {
            // Leaving: add intersection.
            if (cur.z != nxt.z) {
                tmp[outCount++] = intersectAtNear(cur, nxt, zNear);
            }
        } else if (!curIn && nxtIn) {
            // Entering: add intersection + next.
            if (cur.z != nxt.z) {
                tmp[outCount++] = intersectAtNear(cur, nxt, zNear);
            }
            tmp[outCount++] = nxt;
        } else {
            // Both out: keep nothing.
        }

        if (outCount >= 4) {
            // Should not happen for a triangle clipped by a single plane,
            // but keep it safe.
            break;
        }
    }

    for (uchar i = 0; i < outCount; ++i) {
        outPoly[i] = tmp[i];
    }
    return outCount;
}

static inline long interpCoord_long(long c0, long c1, long d0, long d1) {
    const long dc = c1 - c0;
    const long den = d0 - d1;
    if (den == 0) return c0;
    // Use 64-bit to prevent overflow on 8086 when coords are large
    const long long num = (long long)dc * (long long)d0;
    const long step = (long)(num / den);
    return c0 + step;
}

static inline uchar clipPolyLeft(const LongScreenPoint *in, uchar inCount,
                               LongScreenPoint *out) {
    // Keep x >= 0.
    uchar outCount = 0;
    LongScreenPoint prev = in[inCount - 1];
    long prevD = prev.x;
    uchar prevIn = (prevD >= 0);

    for (uchar i = 0; i < inCount; ++i) {
        const LongScreenPoint cur = in[i];
        const long curD = cur.x;
        const uchar curIn = (curD >= 0);

        if (curIn) {
            if (!prevIn) {
                LongScreenPoint is;
                is.x = 0;
                is.y = interpCoord_long(prev.y, cur.y, prevD, curD);
                out[outCount++] = is;
            }
            out[outCount++] = cur;
        } else if (prevIn) {
            LongScreenPoint is;
            is.x = 0;
            is.y = interpCoord_long(prev.y, cur.y, prevD, curD);
            out[outCount++] = is;
        }

        prev = cur;
        prevD = curD;
        prevIn = curIn;

        if (outCount >= 8) {
            break;
        }
    }
    return outCount;
}

static inline uchar clipPolyRight(const LongScreenPoint *in, uchar inCount,
                                LongScreenPoint *out, long xMax) {
    // Keep x <= xMax.
    uchar outCount = 0;
    LongScreenPoint prev = in[inCount - 1];
    long prevD = xMax - prev.x;
    uchar prevIn = (prevD >= 0);

    for (uchar i = 0; i < inCount; ++i) {
        const LongScreenPoint cur = in[i];
        const long curD = xMax - cur.x;
        const uchar curIn = (curD >= 0);

        if (curIn) {
            if (!prevIn) {
                LongScreenPoint is;
                is.x = xMax;
                is.y = interpCoord_long(prev.y, cur.y, prevD, curD);
                out[outCount++] = is;
            }
            out[outCount++] = cur;
        } else if (prevIn) {
            LongScreenPoint is;
            is.x = xMax;
            is.y = interpCoord_long(prev.y, cur.y, prevD, curD);
            out[outCount++] = is;
        }

        prev = cur;
        prevD = curD;
        prevIn = curIn;

        if (outCount >= 8) {
            break;
        }
    }
    return outCount;
}

static inline uchar clipPolyTop(const LongScreenPoint *in, uchar inCount,
                              LongScreenPoint *out) {
    // Keep y >= 0.
    uchar outCount = 0;
    LongScreenPoint prev = in[inCount - 1];
    long prevD = prev.y;
    uchar prevIn = (prevD >= 0);

    for (uchar i = 0; i < inCount; ++i) {
        const LongScreenPoint cur = in[i];
        const long curD = cur.y;
        const uchar curIn = (curD >= 0);

        if (curIn) {
            if (!prevIn) {
                LongScreenPoint is;
                is.y = 0;
                is.x = interpCoord_long(prev.x, cur.x, prevD, curD);
                out[outCount++] = is;
            }
            out[outCount++] = cur;
        } else if (prevIn) {
            LongScreenPoint is;
            is.y = 0;
            is.x = interpCoord_long(prev.x, cur.x, prevD, curD);
            out[outCount++] = is;
        }

        prev = cur;
        prevD = curD;
        prevIn = curIn;

        if (outCount >= 8) {
            break;
        }
    }
    return outCount;
}

static inline uchar clipPolyBottom(const LongScreenPoint *in, uchar inCount,
                                 LongScreenPoint *out, long yMax) {
    // Keep y <= yMax.
    uchar outCount = 0;
    LongScreenPoint prev = in[inCount - 1];
    long prevD = yMax - prev.y;
    uchar prevIn = (prevD >= 0);

    for (uchar i = 0; i < inCount; ++i) {
        const LongScreenPoint cur = in[i];
        const long curD = yMax - cur.y;
        const uchar curIn = (curD >= 0);

        if (curIn) {
            if (!prevIn) {
                LongScreenPoint is;
                is.y = yMax;
                is.x = interpCoord_long(prev.x, cur.x, prevD, curD);
                out[outCount++] = is;
            }
            out[outCount++] = cur;
        } else if (prevIn) {
            LongScreenPoint is;
            is.y = yMax;
            is.x = interpCoord_long(prev.x, cur.x, prevD, curD);
            out[outCount++] = is;
        }

        prev = cur;
        prevD = curD;
        prevIn = curIn;

        if (outCount >= 8) {
            break;
        }
    }
    return outCount;
}

static inline uchar clipTriangleToViewport(const RenderContext &ctx,
                                         const LongScreenPoint &a,
                                         const LongScreenPoint &b,
                                         const LongScreenPoint &c,
                                         ScreenPoint *outPoly) {
    const long xMax = (long)ctx.halfW * 2 - 1;
    const long yMax = (long)ctx.halfH * 2 - 1;

    LongScreenPoint buf0[8];
    LongScreenPoint buf1[8];
    buf0[0] = a;
    buf0[1] = b;
    buf0[2] = c;
    uchar n = 3;

    n = clipPolyLeft(buf0, n, buf1);
    if (n < 3)
        return 0;
    n = clipPolyRight(buf1, n, buf0, xMax);
    if (n < 3)
        return 0;
    n = clipPolyTop(buf0, n, buf1);
    if (n < 3)
        return 0;
    n = clipPolyBottom(buf1, n, buf0, yMax);
    if (n < 3)
        return 0;

    for (uchar i = 0; i < n; ++i) {
        outPoly[i].x = (short)buf0[i].x;
        outPoly[i].y = (short)buf0[i].y;
    }
    return n;
}

} // namespace

Mountain3D::Mountain3D(ushort baseSize, ushort height, uchar colorSide0,
                       uchar colorSide1, uchar colorSide2)
    : m_baseSize((short)baseSize), m_height((short)height) {

    // Guard against silent narrowing to signed short.
    assert(baseSize <= 32767);
    assert(height <= 32767);

    // Base triangle in XZ plane. Apex above base plane.
    // Not perfectly equilateral, but stable and integer-friendly.
    const short half = (short)(m_baseSize / 2);
    const short quarter = (short)(m_baseSize / 4);

    // Base vertices (y=0): roughly a triangle around origin.
    m_vertices[0] = Vector3s(-half, 0, -quarter);
    m_vertices[1] = Vector3s(half, 0, -quarter);
    m_vertices[2] = Vector3s(0, 0, half);

    // Apex.
    m_vertices[3] = Vector3s(0, m_height, 0);

    // Mountains are large landmarks and should stay visible for a long time.
    // fixed12_4_t max is ~2047.9375 (raw16=32767). Engine3D applies an
    // additional visibility shift, so this gives a very long effective range.
    visibilityDistance = fixed12_4_t((short)32767);

    // Opt into far-visibility behavior (long-range culling + safe scaling of
    // large view offsets in Engine3D).
    addType(OBJ_FAR_VISIBLE);

    // Initialize faces (apex + two base verts) and ensure outward winding.
    // This is required for stable rendering and view-space backface culling.
    {
        const uchar baseFaces[3][3] = {{3, 0, 1}, {3, 1, 2}, {3, 2, 0}};
        for (uchar f = 0; f < 3; ++f) {
            uchar a = baseFaces[f][0];
            uchar b = baseFaces[f][1];
            uchar c = baseFaces[f][2];

            const long ax = (long)m_vertices[a].x;
            const long ay = (long)m_vertices[a].y;
            const long az = (long)m_vertices[a].z;
            const long bx = (long)m_vertices[b].x;
            const long by = (long)m_vertices[b].y;
            const long bz = (long)m_vertices[b].z;
            const long cx = (long)m_vertices[c].x;
            const long cy = (long)m_vertices[c].y;
            const long cz = (long)m_vertices[c].z;

            const Normal3i64 n = cross3i(bx - ax, by - ay, bz - az,
                                         cx - ax, cy - ay, cz - az);

            // Centroid (approx, integer). For a convex mountain centered at
            // the origin, the outward normal should point roughly in the same
            // direction as the centroid vector.
            const long mx = (ax + bx + cx) / 3;
            const long my = (ay + by + cy) / 3;
            const long mz = (az + bz + cz) / 3;

            const long long outDot = dot3i(n, mx, my, mz);
            if (outDot < 0) {
                swapValues(b, c);
            }

            m_faceVerts[f][0] = (uchar)a;
            m_faceVerts[f][1] = (uchar)b;
            m_faceVerts[f][2] = (uchar)c;
        }
    }

    // Precompute object-space face normals for fast backface culling in
    // render().  Only the direction matters, so we scale the cross product
    // down to keep max component ≤ 2048.  This guarantees the render-time
    // dot product (9 * 2048 * maxVertex) stays within 32-bit long range.
    for (uchar f = 0; f < 3; ++f) {
        const Vector3s &va = m_vertices[m_faceVerts[f][0]];
        const Vector3s &vb = m_vertices[m_faceVerts[f][1]];
        const Vector3s &vc = m_vertices[m_faceVerts[f][2]];

        const long abx = (long)vb.x - va.x;
        const long aby = (long)vb.y - va.y;
        const long abz = (long)vb.z - va.z;
        const long acx = (long)vc.x - va.x;
        const long acy = (long)vc.y - va.y;
        const long acz = (long)vc.z - va.z;

        // 32-bit cross product: edge components < baseSize < 32768,
        // so products < 32768^2 ≈ 1 billion — well within long range.
        long nx = aby * acz - abz * acy;
        long ny = abz * acx - abx * acz;
        long nz = abx * acy - aby * acx;

        long maxC = iabs_long(nx);
        if (iabs_long(ny) > maxC) maxC = iabs_long(ny);
        if (iabs_long(nz) > maxC) maxC = iabs_long(nz);

        while (maxC > 2048) {
            maxC >>= 1;
            nx >>= 1;
            ny >>= 1;
            nz >>= 1;
        }

        m_faceNormals[f] = Vector3s((short)nx, (short)ny, (short)nz);
    }

    m_colors[0] = colorSide0;
    m_colors[1] = colorSide1;
    m_colors[2] = colorSide2;

    // Bounding radius: conservative (|x|+|y|+|z|) in integer units.
    // Convert to Q12.4.
    short maxR = 1;
    for (uchar i = 0; i < 4; ++i) {
        const short ax = iabs_short(m_vertices[i].x);
        const short ay = iabs_short(m_vertices[i].y);
        const short az = iabs_short(m_vertices[i].z);
        const short r = (ax + ay + az);
        if (r > maxR)
            maxR = r;
    }

    // IMPORTANT: fixed12_4_t exposes a 12-bit signed integer part via bitfields.
    // INT_TO_FIXED(maxR) can wrap if maxR > 2047, yielding an incorrect (even
    // negative) radius. Build in raw fixed space and clamp instead.
    setBoundingRadius(clampFixed12_4(((long)maxR) << 4));

    // Let Scene::sanitize set a default visibilityDistance unless overridden.
}

void Mountain3D::render(const RenderContext &ctx, const Matrix3x3HP &viewRotation,
                        const Vector3 &viewSpaceOffset,
                        fixed28_4_t /*observerDistance*/) const {
    assert(ctx.halfW > 0);
    assert(ctx.halfH > 0);
    assert(ctx.gfx.getWidth() > 0);
    assert(ctx.gfx.getHeight() > 0);
    assert(ctx.zNear > 0);
    assert(ctx.focal != 0);

    const uchar objectShift = ctx.objectScaleShift;

    // Rotate vertices into view space and add object offset (full perspective).
    ViewVertex vv[4];

    for (uchar i = 0; i < 4; ++i) {
        ViewVertex vRot = rotateIntPointToView(m_vertices[i], viewRotation);

        if (objectShift != 0) {
            vRot.x >>= objectShift;
            vRot.y >>= objectShift;
            vRot.z >>= objectShift;
        }

        vv[i] = addOffset(vRot, viewSpaceOffset);
    }

    const ushort viewW = ctx.halfW * 2;
    const ushort viewH = ctx.halfH * 2;
    const ushort clipH = viewH;

    for (uchar face = 0; face < 3; ++face) {
        const uchar iA = m_faceVerts[face][0];
        const uchar iB = m_faceVerts[face][1];
        const uchar iC = m_faceVerts[face][2];

        // Backface cull using precomputed object-space normal rotated into
        // view space via fixedMul14 (16-bit IMUL, ~150 cycles each on 8086).
        // Eliminates all 64-bit math from the per-face hot path.
        {
            const Vector3s &fn = m_faceNormals[face];
            const long rnx = (long)fixedMul14(fn.x, viewRotation.m[0][0].raw16())
                           + (long)fixedMul14(fn.y, viewRotation.m[1][0].raw16())
                           + (long)fixedMul14(fn.z, viewRotation.m[2][0].raw16());
            const long rny = (long)fixedMul14(fn.x, viewRotation.m[0][1].raw16())
                           + (long)fixedMul14(fn.y, viewRotation.m[1][1].raw16())
                           + (long)fixedMul14(fn.z, viewRotation.m[2][1].raw16());
            const long rnz = (long)fixedMul14(fn.x, viewRotation.m[0][2].raw16())
                           + (long)fixedMul14(fn.y, viewRotation.m[1][2].raw16())
                           + (long)fixedMul14(fn.z, viewRotation.m[2][2].raw16());

            // Shift vertex right to keep dot within 32-bit long range.
            // Normal components ≤ ±6144 (3 × 2048); vertex >> 4 ≤ ±51200;
            // worst-case dot ≈ 3 × 6144 × 51200 ≈ 943M < 2.1G.
            const long dot = rnx * (vv[iA].x >> 4)
                           + rny * (vv[iA].y >> 4)
                           + rnz * (vv[iA].z >> 4);
            if (dot >= 0) {
                continue;
            }
        }

        // Clip triangle to near plane to avoid extreme projection when one
        // vertex is behind the camera.
        ViewVertex tri[3];
        tri[0] = vv[iA];
        tri[1] = vv[iB];
        tri[2] = vv[iC];

        ViewVertex poly[4];
        const uchar n = clipTriangleToNear(tri, ctx.zNear, poly);
        if (n < 3) {
            continue;
        }

        // Project all clipped polygon vertices once to avoid redundant
        // perspective divides when the near-clip produces a quad (n==4).
        LongScreenPoint projected[4];
        for (uchar vi = 0; vi < n; ++vi) {
            projected[vi] = projectPerspective(ctx, poly[vi]);
        }

        // Triangulate (n==3 => one tri, n==4 => two tris).
        const uchar triCount = (n == 4) ? 2 : 1;
        for (uchar ti = 0; ti < triCount; ++ti) {
            const LongScreenPoint &pa = projected[0];
            const LongScreenPoint &pb = projected[ti ? 2 : 1];
            const LongScreenPoint &pc = projected[ti ? 3 : 2];

            // Clip in screen space so partially-visible triangles render
            // correctly even when 2 vertices are outside the viewport.
            ScreenPoint clipped[8];
            const uchar nClip = clipTriangleToViewport(ctx, pa, pb, pc, clipped);
            if (nClip < 3) {
                continue;
            }
            // Compute bounding box once over the entire clipped polygon
            // rather than per fan-triangle (all sub-triangles share the
            // same vertex set).
            {
                ushort minX = clipped[0].x;
                ushort maxX = clipped[0].x;
                ushort minY = clipped[0].y;
                ushort maxY = clipped[0].y;
                for (uchar ci = 1; ci < nClip; ++ci) {
                    ScreenPoint sp = clipped[ci];
                    if (sp.x < minX) minX = sp.x;
                    if (sp.x > maxX) maxX = sp.x;
                    if (sp.y < minY) minY = sp.y;
                    if (sp.y > maxY) maxY = sp.y;
                }

                addDirtyRect(ctx, minX, minY, maxX, maxY);
            }

            // Triangulate the clipped polygon as a fan.
            for (uchar ci = 1; ci < nClip - 1; ++ci) {
                const ScreenPoint &ca = clipped[0];
                const ScreenPoint &cb = clipped[ci];
                const ScreenPoint &cc = clipped[ci + 1];

                // Degenerate reject.
                if (signedArea2(ca.x, ca.y, cb.x, cb.y, cc.x, cc.y) == 0) {
                    continue;
                }

                ctx.gfx.fillTriangle(ca.x, ca.y, cb.x, cb.y, cc.x, cc.y,
                                     m_colors[face]);
            }
        }
    }
}
