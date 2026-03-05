#ifndef TEST_GROUNDSURFACE_H
#define TEST_GROUNDSURFACE_H

#include "test_framework.h"

#include "test_ppm_writer.h"
#include "render_device_test_helpers.h"

#include "../source/graphics/graphics.h"

#include "../source/3d/dirtyregions.h"
#include "../source/3d/groundsurface.h"
#include "../source/3d/rendercontext.h"
#include "../source/3d/fixedarithmetics.h"
#include "../source/3d/observer.h"

static int countColorPixels(const EGARamDevice &dev, uchar color) {
    int count = 0;
    for (ushort y = 0; y < dev.getHeight(); ++y) {
        for (ushort x = 0; x < dev.getWidth(); ++x) {
            if (rd_getPixel(dev, x, y) == color) {
                ++count;
            }
        }
    }
    return count;
}

static int countRowsWithColor(const EGARamDevice &dev, uchar color) {
    int rows = 0;
    for (ushort y = 0; y < dev.getHeight(); ++y) {
        int any = 0;
        for (ushort x = 0; x < dev.getWidth(); ++x) {
            if (rd_getPixel(dev, x, y) == color) {
                any = 1;
                break;
            }
        }
        if (any) {
            ++rows;
        }
    }
    return rows;
}

// test_groundsurface_rejects_when_fully_before_near_plane removed: Rejection logic moved to Engine3D.


static void test_groundsurface_renders_some_pixels_when_visible() {
    printf("Test: GroundSurface draws pixels when visible... ");

    EGARamDevice dev;
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    dirty.clear();

    rd_clear(dev, 0);
    gfx.setColor(0);

    const ushort halfW = (ushort)(dev.getWidth() >> 1);
    const ushort halfH = (ushort)(dev.getHeight() >> 1);

    const short focal = (short)((halfW < halfH) ? halfW : halfH);

    RenderContext ctx(gfx, dirty, INT_TO_FIXED(10), focal,
                      halfW, halfH, 0,
                      Vector3L(0, INT_TO_FIXED(50), 0),
                      0, DEG_TO_ANGLE(20), 0);

    const uchar groundColor = 6;
    GroundSurface g(900, 900, groundColor);

    // Pitch down a bit so the projected quad has height.
    Observer obs;
    obs.setPitch(DEG_TO_ANGLE(20));
    const Matrix3x3HP viewRotation = obs.getViewMatrixHP();

    // GroundSurface expects per-frame cached rotation rows in the context.
    ctx.groundRot00 = viewRotation.m[0][0];
    ctx.groundRot01 = viewRotation.m[0][1];
    ctx.groundRot02 = viewRotation.m[0][2];
    ctx.groundRot20 = viewRotation.m[2][0];
    ctx.groundRot21 = viewRotation.m[2][1];
    ctx.groundRot22 = viewRotation.m[2][2];

    // Put patch in front of the camera.
    const Vector3 viewSpaceOffset(0, -60, 400);

    const fixed28_4_t dist = (fixed28_4_t)fixedAbs(viewSpaceOffset.x) +
                             (fixed28_4_t)fixedAbs(viewSpaceOffset.y) +
                             (fixed28_4_t)fixedAbs(viewSpaceOffset.z);
    g.render(ctx, viewRotation, viewSpaceOffset, dist);
    TestPpmWriter::savePpmP6("test.ppm", dev);
    TEST_ASSERT(dirty.getCount() >= 1);
    TEST_ASSERT(countColorPixels(dev, groundColor) > 0);

    printf("Done\n");
}

static void test_groundsurface_single_scanline_fallback_path() {
    printf("Test: GroundSurface single-scanline fallback... ");

    EGARamDevice dev;
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    dirty.clear();

    rd_clear(dev, 0);
    gfx.setColor(0);

    const ushort halfW = (ushort)(dev.getWidth() >> 1);
    const ushort halfH = (ushort)(dev.getHeight() >> 1);

    const short focal = (short)((halfW < halfH) ? halfW : halfH);

    RenderContext ctx(gfx, dirty, INT_TO_FIXED(10), focal,
                      halfW, halfH);

    const uchar groundColor = 2;
    GroundSurface g(1000, 1000, groundColor);

    // Identity rotation => vx_vs.y and vz_vs.y are zero, so the projected
    // parallelogram collapses to a single scanline and GroundSurface should
    // draw a span rather than rejecting the shape.
    const Matrix3x3HP viewRotation = Matrix3x3HP::identity();

    // GroundSurface expects per-frame cached rotation rows in the context.
    ctx.groundRot00 = viewRotation.m[0][0];
    ctx.groundRot01 = viewRotation.m[0][1];
    ctx.groundRot02 = viewRotation.m[0][2];
    ctx.groundRot20 = viewRotation.m[2][0];
    ctx.groundRot21 = viewRotation.m[2][1];
    ctx.groundRot22 = viewRotation.m[2][2];
    const Vector3 viewSpaceOffset(INT_TO_FIXED(0), INT_TO_FIXED(-80), INT_TO_FIXED(600));

    const fixed28_4_t dist = (fixed28_4_t)fixedAbs(viewSpaceOffset.x) +
                             (fixed28_4_t)fixedAbs(viewSpaceOffset.y) +
                             (fixed28_4_t)fixedAbs(viewSpaceOffset.z);
    g.render(ctx, viewRotation, viewSpaceOffset, dist);

    TEST_ASSERT(dirty.getCount() >= 1);
    TEST_ASSERT(countColorPixels(dev, groundColor) > 0);
    TEST_ASSERT_EQUAL(1, countRowsWithColor(dev, groundColor));

    printf("Done\n");
}

static void test_groundsurface_renders_rectangle_at_lod_distance() {
    printf("Test: GroundSurface LOD rectangle... ");

    EGARamDevice dev;
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    dirty.clear();
    rd_clear(dev, 0);

    const ushort halfW = (ushort)(dev.getWidth() >> 1);
    const ushort halfH = (ushort)(dev.getHeight() >> 1);
    const short focal = (short)((halfW < halfH) ? halfW : halfH);
    RenderContext ctx(gfx, dirty, INT_TO_FIXED(10), focal, halfW, halfH);

    const uchar groundColor = 4;
    GroundSurface g(200, 200, groundColor);
    g.visibilityDistance = INT_TO_FIXED(100);

    const Matrix3x3HP viewRotation = Matrix3x3HP::identity();
    ctx.groundRot00 = viewRotation.m[0][0];
    ctx.groundRot01 = viewRotation.m[0][1];
    ctx.groundRot02 = viewRotation.m[0][2];
    ctx.groundRot20 = viewRotation.m[2][0];
    ctx.groundRot21 = viewRotation.m[2][1];
    ctx.groundRot22 = viewRotation.m[2][2];

    // Distance triggers LOD: 3 * dist > 5 * vis.
    // Vector3(int,int,int) applies INT_TO_FIXED internally.
    const Vector3 viewSpaceOffset(0, -30, 200);
    const fixed28_4_t dist = (fixed28_4_t)fixedAbs(viewSpaceOffset.x) +
                             (fixed28_4_t)fixedAbs(viewSpaceOffset.y) +
                             (fixed28_4_t)fixedAbs(viewSpaceOffset.z);
    TEST_ASSERT(3L * (long)dist > 5L * (long)g.visibilityDistance);

    g.render(ctx, viewRotation, viewSpaceOffset, dist);

    TEST_ASSERT(dirty.getCount() >= 1);
    TEST_ASSERT(countColorPixels(dev, groundColor) > 0);

    printf("Done\n");
}

inline void run_groundsurface_tests() {
    // test_groundsurface_rejects_when_fully_before_near_plane();
    test_groundsurface_renders_some_pixels_when_visible();
    test_groundsurface_single_scanline_fallback_path();
    test_groundsurface_renders_rectangle_at_lod_distance();
}

#endif
