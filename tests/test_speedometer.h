#ifndef TEST_SPEEDOMETER_H
#define TEST_SPEEDOMETER_H

#include "test_framework.h"
#include "../source/graphics/graphics.h"

#include "render_device_test_helpers.h"

#include "../source/3d/dirtyregions.h"
#include "../source/3d/rendercontext.h"
#include "../source/3d/fixedarithmetics.h"
#include "../source/graphics/ega.h"
#include "../source/renderer/speedometer.h"

struct SpeedometerRect {
    ushort x0;
    ushort y0;
    ushort w;
    ushort h;
};

static int computeSpeedometerRect(const EGARamDevice &dev,
                                 ushort cockpitHeightPx,
                                 SpeedometerRect &outRect) {
    const ushort screenW = dev.getWidth();
    const ushort screenH = dev.getHeight();

    if (cockpitHeightPx == 0 || cockpitHeightPx > screenH) {
        return 0;
    }

    const ushort cockpitTop = (ushort)(screenH - cockpitHeightPx);
    if (cockpitTop >= screenH) {
        return 0;
    }

    const ushort usableW = (ushort)(screenW & (ushort)~7);
    if (usableW < 8) {
        return 0;
    }

    const ushort barW = (ushort)SPEEDOMETER_W_PX;
    if (barW == 0 || barW > usableW) {
        return 0;
    }

    ushort barX0 = (ushort)SPEEDOMETER_X_OFFSET_PX;
    barX0 = (ushort)(barX0 & (ushort)~7);
    if (barX0 > (ushort)(usableW - barW)) {
        barX0 = (ushort)(usableW - barW);
        barX0 = (ushort)(barX0 & (ushort)~7);
    }

    const ushort barY0 = (ushort)(cockpitTop + 2);
    const ushort barY1 = (ushort)(screenH - 2);
    if (barY1 <= barY0) {
        return 0;
    }

    outRect.x0 = barX0;
    outRect.y0 = barY0;
    outRect.w = barW;
    outRect.h = (ushort)(barY1 - barY0 + 1);
    return 1;
}

static int countColorInRect(const EGARamDevice &dev, const SpeedometerRect &r,
                            uchar color) {
    int count = 0;
    for (ushort y = r.y0; y < (ushort)(r.y0 + r.h); ++y) {
        for (ushort x = r.x0; x < (ushort)(r.x0 + r.w); ++x) {
            if (rd_getPixel(dev, x, y) == color) {
                ++count;
            }
        }
    }
    return count;
}

static void test_speedometer_zero_speed_has_no_green_fill() {
    printf("Test: Speedometer zero speed => no green fill... ");

    EGARamDevice dev(320, 200);
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    dirty.clear();

    rd_clear(dev, 0);
    gfx.setColor(0);

    const ushort cockpitH = 70;
    Speedometer sp(cockpitH);

    const ushort halfW = (ushort)(dev.getWidth() >> 1);
    const ushort halfH = (ushort)(dev.getHeight() >> 1);
    const short focal = (short)((halfW < halfH) ? halfW : halfH);
    RenderContext ctx(gfx, dirty, INT_TO_FIXED(10), focal,
                      halfW, halfH, 0, Vector3L(0, 0, 0), 0, 0, 0);
    sp.render(ctx);

    SpeedometerRect r;
    TEST_ASSERT(computeSpeedometerRect(dev, cockpitH, r));

    const int green = countColorInRect(dev, r, COLOR_LIGHT_GREEN);
    TEST_ASSERT_EQUAL(0, green);

    printf("Done\n");
}

static void test_speedometer_fill_increases_with_speed() {
    printf("Test: Speedometer fill increases with speed... ");

    EGARamDevice dev(320, 200);
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    dirty.clear();

    rd_clear(dev, 0);
    gfx.setColor(0);

    const ushort cockpitH = 70;
    Speedometer sp(cockpitH);

    SpeedometerRect r;
    TEST_ASSERT(computeSpeedometerRect(dev, cockpitH, r));

    const ushort halfW = (ushort)(dev.getWidth() >> 1);
    const ushort halfH = (ushort)(dev.getHeight() >> 1);
    const short focal = (short)((halfW < halfH) ? halfW : halfH);
    RenderContext ctx(gfx, dirty, INT_TO_FIXED(10), focal,
                      halfW, halfH, 0, Vector3L(0, 0, 0), 0, 0, 0);
    sp.render(ctx);
    const int green0 = countColorInRect(dev, r, COLOR_LIGHT_GREEN);

    // FlightModel MAX_SPEED is 4.0 (Q12.4). Use 2.0 and 4.0.
    ctx.observerSpeed = INT_TO_FIXED(2);
    sp.render(ctx);
    const int greenHalf = countColorInRect(dev, r, COLOR_LIGHT_GREEN);

    ctx.observerSpeed = INT_TO_FIXED(4);
    sp.render(ctx);
    const int greenFull = countColorInRect(dev, r, COLOR_LIGHT_GREEN);

    TEST_ASSERT(green0 == 0);
    TEST_ASSERT(greenHalf > green0);
    TEST_ASSERT(greenFull > greenHalf);

    printf("Done\n");
}

static void test_speedometer_cache_skips_redraw_if_speed_unchanged() {
    printf("Test: Speedometer cache skips redraw when unchanged... ");

    EGARamDevice dev(320, 200);
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    dirty.clear();

    rd_clear(dev, 0);
    gfx.setColor(0);

    const ushort cockpitH = 70;
    Speedometer sp(cockpitH);

    SpeedometerRect r;
    TEST_ASSERT(computeSpeedometerRect(dev, cockpitH, r));

    const ushort halfW = (ushort)(dev.getWidth() >> 1);
    const ushort halfH = (ushort)(dev.getHeight() >> 1);
    const short focal = (short)((halfW < halfH) ? halfW : halfH);
    RenderContext ctx(gfx, dirty, INT_TO_FIXED(10), focal,
                      halfW, halfH, INT_TO_FIXED(2),
                      Vector3L(0, 0, 0), 0, 0, 0);

    // First render: establishes cache.
    sp.render(ctx);
    const unsigned int hash1 = rd_computeRectHash(dev, r.x0, r.y0, r.w, r.h);

    // Corrupt the exact widget pixels.
    gfx.setColor(EGA_MAGENTA);
    gfx.fillSolidRect_aligned(r.x0, (ushort)(r.x0 + r.w - 1), r.y0,
                              (ushort)(r.y0 + r.h - 1));
    const unsigned int hashCorrupt = rd_computeRectHash(dev, r.x0, r.y0, r.w, r.h);
    TEST_ASSERT_NOT_EQUAL(hash1, hashCorrupt);

    // Render again with the same speed: should early-out and NOT fix corruption.
    sp.render(ctx);
    const unsigned int hashSame = rd_computeRectHash(dev, r.x0, r.y0, r.w, r.h);
    TEST_ASSERT_EQUAL(hashCorrupt, hashSame);

    // Change speed enough to change filled pixel height: should redraw.
    ctx.observerSpeed = INT_TO_FIXED(4);
    sp.render(ctx);
    const unsigned int hash2 = rd_computeRectHash(dev, r.x0, r.y0, r.w, r.h);
    TEST_ASSERT_NOT_EQUAL(hashCorrupt, hash2);

    printf("Done\n");
}

inline void run_speedometer_tests() {
    test_speedometer_zero_speed_has_no_green_fill();
    test_speedometer_fill_increases_with_speed();
    test_speedometer_cache_skips_redraw_if_speed_unchanged();
}

#endif
