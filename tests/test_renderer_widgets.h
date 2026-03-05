#ifndef TEST_RENDERER_WIDGETS_H
#define TEST_RENDERER_WIDGETS_H

#include "test_framework.h"
#include "../source/graphics/graphics.h"

#include "render_device_test_helpers.h"

#include "../source/renderer/radar.h"
#include "../source/renderer/altimeter.h"
#include "../source/renderer/cockpit.h"
#include "../source/3d/rendercontext.h"
#include "../source/3d/fixedarithmetics.h"
#include "../source/scene/scene.h"
#include "../source/3d/vector.h"
#include "../source/graphics/ega.h"

static int computeCockpitRectForTest(const EGARamDevice &dev,
                                    ushort cockpitH,
                                    ushort &outX0, ushort &outY0,
                                    ushort &outW, ushort &outH) {
    const ushort screenW = dev.getWidth();
    const ushort screenH = dev.getHeight();

    if (cockpitH == 0 || cockpitH > screenH) {
        return 0;
    }

    const ushort cockpitTop = (ushort)(screenH - cockpitH);
    if (cockpitTop >= screenH) {
        return 0;
    }

    const ushort usableW = (ushort)(screenW & (ushort)~7);
    if (usableW < 8) {
        return 0;
    }

    outX0 = 0;
    outY0 = cockpitTop;
    outW = usableW;
    outH = (ushort)(screenH - cockpitTop);
    return 1;
}

static ushort computeRadarSizePxForTest(ushort screenW, ushort cockpitH) {
    const ushort radarMax = 128;
    const ushort radarMin = 64;

    ushort size = cockpitH;
    if (size > radarMax) {
        size = radarMax;
    }
    if (size > screenW) {
        size = screenW;
    }
    size = (ushort)(size & (ushort)~7);
    if (size < radarMin) {
        return 0;
    }
    return size;
}

static void test_radar_hash_changes_with_yaw() {
    printf("Test: Radar hash changes with yaw... ");

    EGARamDevice dev(320, 200);
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    dirty.clear();

    rd_clear(dev, 0);
    gfx.setColor(0);

    const ushort halfW = (ushort)(dev.getWidth() >> 1);
    const ushort halfH = (ushort)(dev.getHeight() >> 1);

    const short focal = (short)((halfW < halfH) ? halfW : halfH);

    RenderContext ctx(gfx, dirty, INT_TO_FIXED(10), focal,
                      halfW, halfH, 0, Vector3L(0, 0, 0), 0, 0, 0);

    Scene scene(8);
    Cuboid *c1 = scene.createCuboid(10, 10, 10, 1, 1, 1);
    c1->position = Vector3L(0, 0, 200);
    c1->addType(OBJ_RADAR_VISIBLE);
    c1->addType(OBJ_LANDMARK);

    Cuboid *c2 = scene.createCuboid(10, 10, 10, 1, 1, 1);
    c2->position = Vector3L(200, 0, 600);
    c2->addType(OBJ_RADAR_VISIBLE);
    c2->addType(OBJ_ENEMY);

    Observer obs;
    obs.setPosition(Vector3L(0, 0, 0));
    obs.setYaw(0);

    const ushort cockpitH = 70;
    Radar radar(cockpitH);

    radar.render(ctx, obs, scene);

    const ushort radarSize = computeRadarSizePxForTest(dev.getWidth(), cockpitH);
    TEST_ASSERT(radarSize > 0);

    const ushort baseX = (ushort)(dev.getWidth() - radarSize);
    const ushort baseY = (ushort)(dev.getHeight() - radarSize);
    const unsigned int hash0 = rd_computeRectHash(dev, baseX, baseY, radarSize,
                                                  radarSize);

    obs.setYaw(ANGLE_90);
    radar.render(ctx, obs, scene);
    const unsigned int hash90 = rd_computeRectHash(dev, baseX, baseY, radarSize,
                                                   radarSize);

    TEST_ASSERT_NOT_EQUAL(hash0, hash90);

    obs.setYaw(ANGLE_90);
    radar.render(ctx, obs, scene);
    const unsigned int hash90b = rd_computeRectHash(dev, baseX, baseY, radarSize,
                                                    radarSize);

    TEST_ASSERT_EQUAL(hash90, hash90b);

    printf("Done\n");
}

static void test_altimeter_hash_changes_on_altitude_change() {
    printf("Test: Altimeter hash changes on altitude change... ");

    EGARamDevice dev(320, 200);
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    dirty.clear();

    rd_clear(dev, 0);
    gfx.setColor(0);

    const ushort halfW = (ushort)(dev.getWidth() >> 1);
    const ushort halfH = (ushort)(dev.getHeight() >> 1);

    const short focal = (short)((halfW < halfH) ? halfW : halfH);

    RenderContext ctx(gfx, dirty, INT_TO_FIXED(10), focal,
                      halfW, halfH, 0, Vector3L(0, 0, 0), 0, 0, 0);

    const ushort cockpitH = 70;
    Altimeter altimeter(cockpitH);

    Observer obs;
    obs.setPosition(Vector3L(INT_TO_FIXED28_4(0), INT_TO_FIXED28_4(0),
                             INT_TO_FIXED28_4(0)));

    altimeter.render(ctx, obs);

    ushort x0, y0, w, h;
    TEST_ASSERT(computeCockpitRectForTest(dev, cockpitH, x0, y0, w, h));

    const unsigned int hash0 = rd_computeRectHash(dev, x0, y0, w, h);

    gfx.setColor(EGA_MAGENTA);
    gfx.fillSolidRect_aligned(x0, (ushort)(x0 + w - 1), y0,
                              (ushort)(y0 + h - 1));
    const unsigned int hashCorrupt = rd_computeRectHash(dev, x0, y0, w, h);
    TEST_ASSERT_NOT_EQUAL(hash0, hashCorrupt);

    altimeter.render(ctx, obs);
    const unsigned int hashSame = rd_computeRectHash(dev, x0, y0, w, h);
    TEST_ASSERT_EQUAL(hashCorrupt, hashSame);

    obs.setPosition(Vector3L(INT_TO_FIXED28_4(0), INT_TO_FIXED28_4(200),
                             INT_TO_FIXED28_4(0)));
    altimeter.render(ctx, obs);
    const unsigned int hash1 = rd_computeRectHash(dev, x0, y0, w, h);
    TEST_ASSERT_NOT_EQUAL(hashCorrupt, hash1);

    printf("Done\n");
}

static void test_cockpit_hash_changes_with_state() {
    printf("Test: Cockpit hash changes with state... ");

    EGARamDevice dev(320, 200);
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    dirty.clear();

    rd_clear(dev, 0);
    gfx.setColor(0);

    const ushort halfW = (ushort)(dev.getWidth() >> 1);
    const ushort halfH = (ushort)(dev.getHeight() >> 1);

    const short focal = (short)((halfW < halfH) ? halfW : halfH);

    RenderContext ctx(gfx, dirty, INT_TO_FIXED(10), focal,
                      halfW, halfH, 0, Vector3L(0, 0, 0), 0, 0, 0);

    Scene scene(8);
    Cuboid *c1 = scene.createCuboid(10, 10, 10, 1, 1, 1);
    c1->position = Vector3L(200, 0, 600);
    c1->addType(OBJ_RADAR_VISIBLE);
    c1->addType(OBJ_ENEMY);

    Observer obs;
    obs.setPosition(Vector3L(INT_TO_FIXED28_4(0), INT_TO_FIXED28_4(0),
                             INT_TO_FIXED28_4(0)));
    obs.setYaw(0);

    const ushort cockpitH = 70;
    Cockpit cockpit(cockpitH);

    cockpit.render(ctx, obs, scene);

    ushort x0, y0, w, h;
    TEST_ASSERT(computeCockpitRectForTest(dev, cockpitH, x0, y0, w, h));
    const unsigned int hash0 = rd_computeRectHash(dev, x0, y0, w, h);

    ctx.observerSpeed = INT_TO_FIXED(4);
    obs.setPosition(Vector3L(INT_TO_FIXED28_4(0), INT_TO_FIXED28_4(200),
                             INT_TO_FIXED28_4(0)));
    obs.setYaw(ANGLE_90);
    cockpit.render(ctx, obs, scene);
    const unsigned int hash1 = rd_computeRectHash(dev, x0, y0, w, h);

    TEST_ASSERT_NOT_EQUAL(hash0, hash1);

    cockpit.render(ctx, obs, scene);
    const unsigned int hash1b = rd_computeRectHash(dev, x0, y0, w, h);
    TEST_ASSERT_EQUAL(hash1, hash1b);

    printf("Done\n");
}

inline void run_renderer_widget_tests() {
    test_radar_hash_changes_with_yaw();
    test_altimeter_hash_changes_on_altitude_change();
    test_cockpit_hash_changes_with_state();
}

#endif
