#ifndef TEST_OBJECT3D_HELPERS_H
#define TEST_OBJECT3D_HELPERS_H

#include "test_framework.h"

#include "ega_ram_device.h"
#include "render_device_test_helpers.h"

#include "../source/3d/object3d.h"
#include "../source/3d/rendercontext.h"

#include "../source/graphics/graphics.h"
#include "../source/graphics/ega.h"

class Object3DTestAccess : public Object3D {
public:
    static bool computeWeakPerspectiveScale_pub(const RenderContext &ctx,
                                                fixed12_4_t z,
                                                fixed16_16_t &outScaleX,
                                                fixed16_16_t &outScaleY) {
        return Object3D::computeWeakPerspectiveScale(ctx, z, outScaleX,
                                                     outScaleY);
    }

    static void addDirtyRect_pub(const RenderContext &ctx, int minX, int minY,
                                 int maxX, int maxY) {
        Object3D::addDirtyRect(ctx, minX, minY, maxX, maxY);
    }

    static void drawClippedSpanSolid_pub(const RenderContext &ctx, int y,
                                         int minX, int maxX, uchar color) {
        Object3D::drawClippedSpanSolid(ctx, y, minX, maxX, color);
    }

    static bool computeParallelogramAabbAndReject_pub(
        const RenderContext &ctx,
        short anchorX, short anchorY,
        short edgeAX, short edgeAY,
        short edgeBX, short edgeBY,
        short &outMinX, short &outMinY,
        short &outMaxX, short &outMaxY) {
        return Object3D::computeParallelogramAabbAndReject(
            ctx, anchorX, anchorY, edgeAX, edgeAY, edgeBX, edgeBY,
            outMinX, outMinY, outMaxX, outMaxY);
    }

    static void fillParallelogramSolidWithSpanFallbackNoDirty_pub(
        const RenderContext &ctx,
        short anchorX, short anchorY,
        short edgeAX, short edgeAY,
        short edgeBX, short edgeBY,
        uchar color,
        short minX, short minY, short maxX, short maxY) {
        Object3D::fillParallelogramSolidWithSpanFallbackNoDirty(
            ctx, anchorX, anchorY, edgeAX, edgeAY, edgeBX, edgeBY, color,
            minX, minY, maxX, maxY);
    }
};

static void test_object3d_computeWeakPerspectiveScale_clamps_depth() {
    printf("Test: Object3D weak perspective scale clamps... ");

    EGARamDevice dev(64, 48);
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    dirty.clear();

    // halfW/halfH are in pixels.
    RenderContext ctx(gfx, dirty, /*zNear=*/INT_TO_FIXED(1), /*focal=*/80,
                      /*halfW=*/32, /*halfH=*/24);

    fixed16_16_t sx0, sy0;
    fixed16_16_t sx1, sy1;
    fixed16_16_t sx2, sy2;

    // Very small/negative Z should clamp to an internal safe minimum.
    TEST_ASSERT(Object3DTestAccess::computeWeakPerspectiveScale_pub(ctx, (fixed12_4_t)0, sx0, sy0));
    TEST_ASSERT(Object3DTestAccess::computeWeakPerspectiveScale_pub(ctx, (fixed12_4_t)-10, sx1, sy1));

    // Both should match (both clamp) and be non-zero.
    TEST_ASSERT_EQUAL((long)sx0.raw32(), (long)sx1.raw32());
    TEST_ASSERT((long)sx0.raw32() != 0);
    TEST_ASSERT_EQUAL((long)sy0.raw32(), (long)sx0.raw32());

    // Larger Z should yield smaller scale.
    TEST_ASSERT(Object3DTestAccess::computeWeakPerspectiveScale_pub(ctx, INT_TO_FIXED(50), sx2, sy2));
    TEST_ASSERT((unsigned long)sx0.raw32() > (unsigned long)sx2.raw32());

    printf("Done\n");
}

static void test_object3d_addDirtyRect_clips_and_snaps() {
    printf("Test: Object3D addDirtyRect clips/snaps... ");

    EGARamDevice dev(64, 48);
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    dirty.clear();

    RenderContext ctx(gfx, dirty, INT_TO_FIXED(1), 40, 32, 24);

    // Completely off-screen => no dirty.
    Object3DTestAccess::addDirtyRect_pub(ctx, -20, 0, -1, 10);
    TEST_ASSERT_EQUAL(0, dirty.getCount());

    // Partially off-screen => clipped and then snapped to 8px X grid.
    Object3DTestAccess::addDirtyRect_pub(ctx, -3, -3, 3, 3);
    TEST_ASSERT_EQUAL(1, dirty.getCount());
    const Rectangle *r = dirty.getRegions();

    TEST_ASSERT_EQUAL(0, (int)r[0].x);
    TEST_ASSERT_EQUAL(0, (int)r[0].y);
    TEST_ASSERT_EQUAL(8, (int)r[0].width); // [0..4) expands to [0..8)
    TEST_ASSERT_EQUAL(4, (int)r[0].height);

    printf("Done\n");
}

static void test_object3d_drawClippedSpanSolid_writes_pixels_and_dirty() {
    printf("Test: Object3D drawClippedSpanSolid draws/clips... ");

    EGARamDevice dev(64, 48);
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    dirty.clear();

    rd_clear(dev, 0);

    RenderContext ctx(gfx, dirty, INT_TO_FIXED(1), 40, 32, 24);

    // Out-of-bounds y => no-op.
    Object3DTestAccess::drawClippedSpanSolid_pub(ctx, -1, 0, 10, 3);
    TEST_ASSERT_EQUAL(0, dirty.getCount());

    // Span clamps and draws.
    Object3DTestAccess::drawClippedSpanSolid_pub(ctx, 10, -5, 10, 3);
    TEST_ASSERT_EQUAL(1, dirty.getCount());

    // Verify a couple of pixels.
    TEST_ASSERT_EQUAL(3, rd_getPixel(dev, 0, 10));
    TEST_ASSERT_EQUAL(3, rd_getPixel(dev, 10, 10));
    TEST_ASSERT_EQUAL(0, rd_getPixel(dev, 11, 10));

    printf("Done\n");
}

static void test_object3d_computeParallelogramAabbAndReject_rejects_offscreen() {
    printf("Test: Object3D parallelogram AABB reject... ");

    EGARamDevice dev(64, 48);
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    dirty.clear();
    RenderContext ctx(gfx, dirty, INT_TO_FIXED(1), 40, 32, 24);

    short minX, minY, maxX, maxY;

    // Off-screen to the left.
    const bool vis0 = Object3DTestAccess::computeParallelogramAabbAndReject_pub(
        ctx, (short)-100, (short)10, (short)8, (short)0, (short)0, (short)8,
        minX, minY, maxX, maxY);
    TEST_ASSERT(!vis0);
    TEST_ASSERT(maxX < 0);

    // On-screen.
    const bool vis1 = Object3DTestAccess::computeParallelogramAabbAndReject_pub(
        ctx, (short)10, (short)10, (short)8, (short)0, (short)0, (short)8,
        minX, minY, maxX, maxY);
    TEST_ASSERT(vis1);
    TEST_ASSERT(minX <= maxX);
    TEST_ASSERT(minY <= maxY);

    printf("Done\n");
}

static void test_object3d_fillParallelogramSolid_spanFallback_draws_single_scanline() {
    printf("Test: Object3D parallelogram span fallback... ");

    EGARamDevice dev(64, 48);
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    dirty.clear();
    rd_clear(dev, 0);
    RenderContext ctx(gfx, dirty, INT_TO_FIXED(1), 40, 32, 24);

    // Force degenerate case (minY == maxY) to hit span fallback.
    Object3DTestAccess::fillParallelogramSolidWithSpanFallbackNoDirty_pub(
        ctx,
        /*anchorX=*/10, /*anchorY=*/20,
        /*edgeAX=*/10, /*edgeAY=*/0,
        /*edgeBX=*/5, /*edgeBY=*/0,
        /*color=*/EGA_MAGENTA,
        /*minX=*/10, /*minY=*/20, /*maxX=*/30, /*maxY=*/20);

    TEST_ASSERT(dirty.getCount() > 0);
    TEST_ASSERT_EQUAL(EGA_MAGENTA, rd_getPixel(dev, 10, 20));
    TEST_ASSERT_EQUAL(EGA_MAGENTA, rd_getPixel(dev, 30, 20));

    printf("Done\n");
}

inline void run_object3d_helper_tests() {
    test_object3d_computeWeakPerspectiveScale_clamps_depth();
    test_object3d_addDirtyRect_clips_and_snaps();
    test_object3d_drawClippedSpanSolid_writes_pixels_and_dirty();
    test_object3d_computeParallelogramAabbAndReject_rejects_offscreen();
    test_object3d_fillParallelogramSolid_spanFallback_draws_single_scanline();
}

#endif
