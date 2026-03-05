#ifndef TEST_CUBOID_H
#define TEST_CUBOID_H

#include "test_framework.h"
#include "../source/graphics/graphics.h"

#include "render_device_test_helpers.h"

#include "../source/3d/cuboid.h"
#include "../source/3d/dirtyregions.h"
#include "../source/3d/rendercontext.h"
#include "../source/3d/math3d.h"
#include "../source/3d/observer.h"

static int countColorInRect(const EGARamDevice &dev, ushort x0, ushort y0,
                            ushort x1, ushort y1, uchar color) {
    int count = 0;
    for (ushort y = y0; y <= y1; ++y) {
        for (ushort x = x0; x <= x1; ++x) {
            if (rd_getPixel(dev, x, y) == color) {
                ++count;
            }
        }
    }
    return count;
}

static int countColorPixelsFull(const EGARamDevice &dev, uchar color) {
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

static void test_cuboid_small_renders_single_face() {
    printf("Test: Cuboid small => single filled Z face... ");

    EGARamDevice dev(320, 200);
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    dirty.clear();

    const ushort halfW = (ushort)(dev.getWidth() / 2);
    const ushort halfH = (ushort)(dev.getHeight() / 2);

    const short focal = (short)((halfW < halfH) ? halfW : halfH);

    RenderContext ctx(gfx, dirty, INT_TO_FIXED(10), focal, halfW, halfH);

    // Dimensions chosen so projected extents are small (<=10 px), but > 1 px.
    // With identity rotation and z=500, this should take the smallOnScreen
    // path.
    Cuboid c(160, 160, 160, COLOR_BLUE, COLOR_GREEN, COLOR_CYAN);
    c.visibilityDistance = INT_TO_FIXED(200);

    const Matrix3x3HP viewRotation = Matrix3x3HP::identity();
    const Vector3 viewSpaceOffset(INT_TO_FIXED(0), INT_TO_FIXED(0),
                                  INT_TO_FIXED(500));

    const fixed28_4_t dist = (fixed28_4_t)fixedAbs(viewSpaceOffset.x) +
                             (fixed28_4_t)fixedAbs(viewSpaceOffset.y) +
                             (fixed28_4_t)fixedAbs(viewSpaceOffset.z);
    ctx.globalFaceMask = (uchar)RenderContext::FACE_FRONT;
    c.render(ctx, viewRotation, viewSpaceOffset, dist);

    // Center should be inside the filled face.
    TEST_ASSERT_EQUAL(1, rd_getPixel(dev, halfW, halfH));

    // Dirty region should be present and tightly bounded (snapped in X only).
    TEST_ASSERT_EQUAL(1, dirty.getCount());
    const Rectangle *r = dirty.getRegions();
    TEST_ASSERT(r[0].width > 0);
    TEST_ASSERT(r[0].height > 0);

    // Expected Y span is small around center.
    TEST_ASSERT(r[0].y <= halfH);
    TEST_ASSERT((ushort)(r[0].y + r[0].height) > halfH);

    printf("Done\n");
}

static void test_cuboid_trihedral_renders_multiple_colors() {
    printf("Test: Cuboid trihedral => multiple face colors... ");

    // Use a rotated view so Z also projects into X/Y and faces are
    // non-degenerate.
    Observer obs;
    obs.setYaw(DEG_TO_ANGLE(40));
    obs.setPitch(DEG_TO_ANGLE(-20));
    const Matrix3x3HP viewRotation = obs.getViewMatrixHP();

    // Use a larger cuboid and bring it a bit closer so faces don't
    // quantize to degenerate (0px height) parallelograms under fixed-point.
    // Use explicit colors 1, 2, 3 for front, right, top faces.
    Cuboid c(140, 110, 90, COLOR_BLUE, COLOR_GREEN, COLOR_CYAN);
    c.visibilityDistance = INT_TO_FIXED(500);
    const Vector3 viewSpaceOffset(INT_TO_FIXED(15), INT_TO_FIXED(5),
                                  INT_TO_FIXED(20));

    EGARamDevice dev;
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    dirty.clear();

    rd_clear(dev, 0);
    gfx.setColor(0);

    const ushort halfW = (ushort)(dev.getWidth() >> 1);
    const ushort halfH = (ushort)(dev.getHeight() >> 1);

    const short focal = (short)((halfW < halfH) ? halfW : halfH);

    RenderContext ctx(gfx, dirty, INT_TO_FIXED(10), focal, halfW, halfH);

    const fixed28_4_t dist = (fixed28_4_t)fixedAbs(viewSpaceOffset.x) +
                             (fixed28_4_t)fixedAbs(viewSpaceOffset.y) +
                             (fixed28_4_t)fixedAbs(viewSpaceOffset.z);

    // Enable all visible faces for this trihedral view
    ctx.globalFaceMask = (uchar)(RenderContext::FACE_FRONT |
                                 RenderContext::FACE_RIGHT |
                                 RenderContext::FACE_TOP);
    c.render(ctx, viewRotation, viewSpaceOffset, dist);
    TEST_ASSERT(dirty.getCount() >= 1);

    int x0i = (int)halfW - 140;
    int y0i = (int)halfH - 140;
    int x1i = (int)halfW + 140;
    int y1i = (int)halfH + 140;
    if (x0i < 0)
        x0i = 0;
    if (y0i < 0)
        y0i = 0;
    if (x1i >= (int)dev.getWidth())
        x1i = (int)dev.getWidth() - 1;
    if (y1i >= (int)dev.getHeight())
        y1i = (int)dev.getHeight() - 1;

    const ushort x0 = (ushort)x0i;
    const ushort y0 = (ushort)y0i;
    const ushort x1 = (ushort)x1i;
    const ushort y1 = (ushort)y1i;

    const int cnt1 = countColorInRect(dev, x0, y0, x1, y1, 1);
    const int cnt2 = countColorInRect(dev, x0, y0, x1, y1, 2);
    const int cnt3 = countColorInRect(dev, x0, y0, x1, y1, 3);

    printf("Colors found: 1=%d, 2=%d, 3=%d... ", cnt1, cnt2, cnt3);

    TEST_ASSERT(cnt1 > 0);
    TEST_ASSERT(cnt2 > 0);
    TEST_ASSERT(cnt3 > 0);

    printf("Done\n");
}

static void test_cuboid_tiny_draws_degenerate_face() {
    printf("Test: Cuboid tiny => draws degenerate face... ");

    EGARamDevice dev;
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    dirty.clear();

    rd_clear(dev, 0);
    gfx.setColor(0);

    const ushort halfW = (ushort)(dev.getWidth() >> 1);
    const ushort halfH = (ushort)(dev.getHeight() >> 1);

    const short focal = (short)((halfW < halfH) ? halfW : halfH);

    RenderContext ctx(gfx, dirty, INT_TO_FIXED(10), focal, halfW, halfH);

    // A very small cuboid far away: projected extents quantize to <= 1px.
    // With the single-face path and the scanline fallback, this should still
    // draw a tiny span deterministically.
    const uchar frontColor = 9;
    Cuboid c(2, 2, 1, frontColor, 1, 1);
    c.visibilityDistance = INT_TO_FIXED(50);

    const Matrix3x3HP viewRotation = Matrix3x3HP::identity();
    const Vector3 viewSpaceOffset(INT_TO_FIXED(0), INT_TO_FIXED(0),
                                  INT_TO_FIXED(1900));

    const fixed28_4_t dist = (fixed28_4_t)fixedAbs(viewSpaceOffset.x) +
                             (fixed28_4_t)fixedAbs(viewSpaceOffset.y) +
                             (fixed28_4_t)fixedAbs(viewSpaceOffset.z);
    ctx.globalFaceMask = (uchar)RenderContext::FACE_FRONT;
    c.render(ctx, viewRotation, viewSpaceOffset, dist);

    TEST_ASSERT(dirty.getCount() >= 1);
    TEST_ASSERT_EQUAL(frontColor, rd_getPixel(dev, halfW, halfH));

    printf("Done\n");
}

static void test_cuboid_smallOnScreen_zface_degenerate_draws_span() {
    printf("Test: Cuboid smallOnScreen degenerate Z-face => draws span... ");

    EGARamDevice dev;
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    dirty.clear();

    rd_clear(dev, 0);
    gfx.setColor(0);

    const ushort halfW = (ushort)(dev.getWidth() >> 1);
    const ushort halfH = (ushort)(dev.getHeight() >> 1);

    const short focal = (short)((halfW < halfH) ? halfW : halfH);

    RenderContext ctx(gfx, dirty, INT_TO_FIXED(10), focal, halfW, halfH);

    // Choose dimensions such that:
    // - object is far enough to use smallOnScreen path
    // - Y half-axis projects to 0px (vy2y == 0)
    // - Z half-axis still contributes to overall extents so we don't hit the
    //   <=1px early return
    const uchar frontColor = 7;
    Cuboid c(20, 2, 80, frontColor, 1, 1);
    c.visibilityDistance = INT_TO_FIXED(200);

    Observer obs;
    obs.setPitch(DEG_TO_ANGLE(30));
    const Matrix3x3HP viewRotation = obs.getViewMatrixHP();
    const Vector3 viewSpaceOffset(INT_TO_FIXED(0), INT_TO_FIXED(0),
                                  INT_TO_FIXED(1900));

    const fixed28_4_t dist = (fixed28_4_t)fixedAbs(viewSpaceOffset.x) +
                             (fixed28_4_t)fixedAbs(viewSpaceOffset.y) +
                             (fixed28_4_t)fixedAbs(viewSpaceOffset.z);


    ctx.globalFaceMask = (uchar)RenderContext::FACE_FRONT;
    c.render(ctx, viewRotation, viewSpaceOffset, dist);

    TEST_ASSERT(dirty.getCount() >= 1);
    TEST_ASSERT(countColorPixelsFull(dev, frontColor) > 0);

    printf("Done\n");
}

inline void run_cuboid_tests() {
    test_cuboid_small_renders_single_face();
    test_cuboid_trihedral_renders_multiple_colors();
    test_cuboid_tiny_draws_degenerate_face();
    test_cuboid_smallOnScreen_zface_degenerate_draws_span();
}

#endif
