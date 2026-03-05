#ifndef TEST_ENGINE3D_H
#define TEST_ENGINE3D_H

#include "test_framework.h"
#include "../source/3d/engine3d.h"

#include "../source/3d/mountain3d.h"

#include "../source/graphics/graphics.h"
#include "../source/3d/dirtyregions.h"
#include "../source/scene/scene.h"
#include "../source/3d/cuboid.h"
#include "../source/3d/fixedarithmetics.h"

#include "render_device_test_helpers.h"

#include "../source/horizon/horizon.h"

// Defined in source/3d/engine3d.cpp
int compareObjects(const void *a, const void *b);

static void test_engine3d_compareObjects_sorts_by_distance_desc() {
    printf("Running Engine3D compareObjects distance sort tests...\n");

    ObjectDistance farObj;
    farObj.index = 0;
    farObj.distance = 100;
    farObj.viewSpaceOffset = Vector3();

    ObjectDistance nearObj;
    nearObj.index = 1;
    nearObj.distance = 50;
    nearObj.viewSpaceOffset = Vector3();

    // compareObjects implements descending distance ordering.
    // If A is farther than B, compare(A,B) should be < 0 so A comes first.
    TEST_ASSERT(compareObjects(&farObj, &nearObj) < 0);
    TEST_ASSERT(compareObjects(&nearObj, &farObj) > 0);
}

static void test_engine3d_compareObjects_is_stable_by_index() {
    printf("Running Engine3D compareObjects stability tests...\n");

    ObjectDistance a;
    a.index = 2;
    a.distance = 123;
    a.viewSpaceOffset = Vector3();

    ObjectDistance b;
    b.index = 5;
    b.distance = 123;
    b.viewSpaceOffset = Vector3();

    // Equal distance: preserves creation order via index.
    TEST_ASSERT(compareObjects(&a, &b) < 0);
    TEST_ASSERT(compareObjects(&b, &a) > 0);
}

static long engine3d_render_scene_world_other_color_count(const Scene &scene,
                                                          const Observer &observer) {
    // Keep this small: unit tests run under 8086 emulation in DOSBox.
    EGARamDevice dev(160, 120);
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    DirtyRegions previousDirty(dev.getWidth(), dev.getHeight());
    dirty.clear();
    previousDirty.clear();

    const ushort cockpitH = 40;
    Engine3D engine(dev.getWidth(), dev.getHeight(), cockpitH);

    engine.renderScene(scene, observer, gfx, dirty, previousDirty, 0, true);

    const ushort worldH = engine.getWorldViewHeightPx();
    long other = 0;
    for (ushort y = 0; y < worldH; ++y) {
        for (ushort x = 0; x < dev.getWidth(); ++x) {
            const uchar p = rd_getPixel(dev, x, y);
            if (p != SKY && p != GROUND) {
                ++other;
            }
        }
    }
    return other;
}

static void test_engine3d_far_visible_overflow_scaling_renders_mountain() {
    printf("Running Engine3D FAR_VISIBLE overflow scaling test...\n");

    Observer observer;
    observer.setPosition(Vector3L(0, 0, 0));
    // Non-zero yaw avoids edge-on symmetry cases for some meshes.
    observer.setYaw(DEG_TO_ANGLE(27));
    observer.setPitch(0);
    observer.setRoll(0);

    // Baseline: empty scene should contain only SKY/GROUND in the world view.
    {
        Scene scene(2);
        const long other0 = engine3d_render_scene_world_other_color_count(scene, observer);
        TEST_ASSERT_EQUAL(0, (int)other0);
    }

    // Very far mountain (beyond Q12.4 representable range): without FAR_VISIBLE
    // it should be culled during Q28.4->Q12.4 conversion.
    {
        Scene scene(4);
        Mountain3D *m = scene.createMountain(800, 500, 1, 4, 14);
        TEST_ASSERT(m != 0);
        m->removeType(OBJ_FAR_VISIBLE);
        m->position = Vector3L(INT_TO_FIXED28_4(0), INT_TO_FIXED28_4(0),
                               INT_TO_FIXED28_4(3000));

        const long other1 = engine3d_render_scene_world_other_color_count(scene, observer);
        TEST_ASSERT_EQUAL(0, (int)other1);
    }

    // Same far mountain with FAR_VISIBLE: Engine3D should scale the offset into
    // Q12.4 and still render it (via ctx.objectScaleShift).
    {
        Scene scene(4);
        Mountain3D *m = scene.createMountain(800, 500, 1, 4, 14);
        TEST_ASSERT(m != 0);
        // createMountain() defaults to FAR_VISIBLE; keep it.
        m->position = Vector3L(INT_TO_FIXED28_4(0), INT_TO_FIXED28_4(0),
                               INT_TO_FIXED28_4(3000));

        const long other2 = engine3d_render_scene_world_other_color_count(scene, observer);
        TEST_ASSERT(other2 > 0);
    }
}

static void test_engine3d_object_normal_culling_skips_object() {
    printf("Running Engine3D object normal culling test...\n");

    Observer observer;
    observer.setPosition(Vector3L(0, 0, 0));
    observer.setYaw(0);
    observer.setPitch(0);
    observer.setRoll(0);

    // With a cull normal pointing toward +Z, any object in front of the
    // observer (+Z relative position) should be culled.
    {
        Scene scene(4);
        Cuboid *c = scene.createCuboid(120, 120, 120, 4, 5, 6);
        TEST_ASSERT(c != 0);
        c->position = Vector3L(INT_TO_FIXED28_4(0), INT_TO_FIXED28_4(0),
                               INT_TO_FIXED28_4(500));
        c->cullNormal = Vector3s(0, 0, 1);

        const long other = engine3d_render_scene_world_other_color_count(scene, observer);
        TEST_ASSERT_EQUAL(0, (int)other);
    }

    // Flip the normal so dot product is negative; now it should render.
    {
        Scene scene(4);
        Cuboid *c = scene.createCuboid(120, 120, 120, 4, 5, 6);
        TEST_ASSERT(c != 0);
        c->position = Vector3L(INT_TO_FIXED28_4(0), INT_TO_FIXED28_4(0),
                               INT_TO_FIXED28_4(500));
        c->cullNormal = Vector3s(0, 0, -1);

        const long other = engine3d_render_scene_world_other_color_count(scene, observer);
        TEST_ASSERT(other > 0);
    }
}

static unsigned int engine3d_render_scene_world_hash_for_angles(int yawDeg, int pitchDeg, int rollDeg) {
    // Keep this smaller than full EGA to reduce DOS heap pressure.
    EGARamDevice dev(512, 300);
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());
    DirtyRegions previousDirty(dev.getWidth(), dev.getHeight());
    dirty.clear();
    previousDirty.clear();

    // Force a stable world-view height in tests.
    // Legacy world view was 210px; with a 300px test buffer that means 90px cockpit.
    Engine3D engine(dev.getWidth(), dev.getHeight(), 90);

    // Deterministic observer.
    Observer observer;
    observer.setPosition(Vector3L(0, 0, 0));
    observer.setYaw(DEG_TO_ANGLE(yawDeg));
    observer.setPitch(DEG_TO_ANGLE(pitchDeg));
    observer.setRoll(DEG_TO_ANGLE(rollDeg));

    // Build a small deterministic scene.
    Scene scene(16);

    Cuboid *c1 = scene.createCuboid(80, 60, 120, 1, 2, 3);
    c1->position = Vector3L(0, 0, 500);
    c1->addType(OBJ_RADAR_VISIBLE);

    Cuboid *c2 = scene.createCuboid(60, 40, 60, 4, 12, 14);
    c2->position = Vector3L(180, 0, 700);
    c2->addType(OBJ_RADAR_VISIBLE);

    Cuboid *c3 = scene.createCuboid(40, 90, 40, 11, 10, 15);
    c3->position = Vector3L(-220, 10, 900);
    c3->addType(OBJ_RADAR_VISIBLE);

    // Render a full frame (force a full clear to make output deterministic on first frame).
    engine.renderScene(scene, observer, gfx, dirty, previousDirty, 0, true);

    const ushort worldH = engine.getWorldViewHeightPx();
    return rd_computeRectHash(dev, 0, 0, dev.getWidth(), worldH);
}

#define TEST_ASSERT_EQUAL_ULONG(expected, actual)                                                     \
    do {                                                                                              \
        if ((expected) != (actual)) {                                                                 \
            printf(ANSI_COLOR_RED "FAIL: %s:%d: Expected %lu, got %lu" ANSI_COLOR_RESET "\n",       \
                   __FILE__, __LINE__, (unsigned long)(expected), (unsigned long)(actual));           \
            tests_failed++;                                                                           \
        } else {                                                                                      \
            tests_passed++;                                                                           \
        }                                                                                             \
    } while (0)

static void test_engine3d_renders_scene_hash_is_stable_for_angles(int yawDeg, int pitchDeg, int rollDeg,
                                      unsigned int expectedHash) {
    printf("Running Engine3D renderScene hash test (yaw=%d pitch=%d roll=%d)...\n", yawDeg, pitchDeg,
           rollDeg);

    const unsigned int hash = engine3d_render_scene_world_hash_for_angles(yawDeg, pitchDeg, rollDeg);
    printf("Engine3D world hash: %u\n", hash);

    // NOTE: This is a golden-image style test over an in-memory framebuffer.
    // The hash is expected to change when the renderer changes intentionally
    // (projection/rasterization/culling/ordering). Update expectedHash values
    // in that case.
    TEST_ASSERT_EQUAL_ULONG(expectedHash, hash);
}

static void test_engine3d_renders_scene_hash_is_stable() {
    printf("Running Engine3D renderScene hash test...\n");

    test_engine3d_renders_scene_hash_is_stable_for_angles(0, 8, 0, 27845U);
}

static void test_engine3d_renders_scene_hash_is_stable_extreme_yaw() {
    printf("Running Engine3D renderScene extreme yaw hash tests...\n");
    // Pitch/roll fixed, sweep yaw.
    test_engine3d_renders_scene_hash_is_stable_for_angles(80, 8, 0, 21445U);
    test_engine3d_renders_scene_hash_is_stable_for_angles(120, 8, 0, 21445U);
    test_engine3d_renders_scene_hash_is_stable_for_angles(250, 8, 0, 21445U);
    test_engine3d_renders_scene_hash_is_stable_for_angles(330, 8, 0, 2872U);
}

static void test_engine3d_renders_scene_hash_is_stable_extreme_pitch() {
    printf("Running Engine3D renderScene extreme pitch hash tests...\n");
    // Yaw/roll fixed, sweep pitch.
    test_engine3d_renders_scene_hash_is_stable_for_angles(0, 80, 0, 20933U);
    test_engine3d_renders_scene_hash_is_stable_for_angles(0, 120, 0, 20933U);
    test_engine3d_renders_scene_hash_is_stable_for_angles(0, 250, 0, 40389U);
    test_engine3d_renders_scene_hash_is_stable_for_angles(0, 330, 0, 17250U);
}

static void test_engine3d_renders_scene_hash_is_stable_extreme_roll() {
    printf("Running Engine3D renderScene extreme roll hash tests...\n");
    // Yaw/pitch fixed, sweep roll.
    test_engine3d_renders_scene_hash_is_stable_for_angles(0, 8, 80, 13256U);
    test_engine3d_renders_scene_hash_is_stable_for_angles(0, 8, 120, 23280U);
    test_engine3d_renders_scene_hash_is_stable_for_angles(0, 8, 250, 63628U);
    test_engine3d_renders_scene_hash_is_stable_for_angles(0, 8, 330, 3407U);
}

void run_engine3d_tests() {
    printf("Running engine3d tests...\n");
    test_engine3d_compareObjects_sorts_by_distance_desc();
    test_engine3d_compareObjects_is_stable_by_index();
    test_engine3d_far_visible_overflow_scaling_renders_mountain();
    test_engine3d_object_normal_culling_skips_object();
    test_engine3d_renders_scene_hash_is_stable();
    test_engine3d_renders_scene_hash_is_stable_extreme_yaw();
    test_engine3d_renders_scene_hash_is_stable_extreme_pitch();
    test_engine3d_renders_scene_hash_is_stable_extreme_roll();
}

#endif
