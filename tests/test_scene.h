#ifndef TEST_SCENE_H
#define TEST_SCENE_H

#include "test_framework.h"
#include "../source/scene/scene.h"
#include "../source/3d/groundsurface.h"

#include "../source/3d/mountain3d.h"

void test_scene_management() {
    printf("Test: Scene Management... ");
    
    // Scene with max 6 owned objects (5 generic + 1 background)
    Scene scene(6);
    TEST_ASSERT_EQUAL(0, scene.getNumObjects());
    TEST_ASSERT_EQUAL(0, scene.getNumGenericObjects());
    TEST_ASSERT_EQUAL(0, scene.getNumBackgroundObjects());
    
    // Add 1 object
    Cuboid* c1 = scene.createCuboid(10, 10, 10, 1, 1, 1);
    TEST_ASSERT_EQUAL(1, scene.getNumObjects());
    TEST_ASSERT_EQUAL(1, scene.getNumGenericObjects());
    TEST_ASSERT_EQUAL(0, scene.getNumBackgroundObjects());
    TEST_ASSERT_EQUAL(c1, scene.getObject(0));

    // Add 1 background object
    GroundSurface* g1 = scene.createGroundSurface(10, 10, 1);
    TEST_ASSERT(g1 != 0);
    TEST_ASSERT_EQUAL(1, scene.getNumObjects());
    TEST_ASSERT_EQUAL(1, scene.getNumGenericObjects());
    TEST_ASSERT_EQUAL(1, scene.getNumBackgroundObjects());
    TEST_ASSERT_EQUAL((Object3D*)g1, scene.getBackgroundObject(0));
    
    // Fill up generic list (total 5 cuboids)
    for(int i=0; i<4; i++) {
        Cuboid* c = scene.createCuboid(10, 10, 10, 1, 1, 1);
        TEST_ASSERT(c != 0);
    }
    TEST_ASSERT_EQUAL(5, scene.getNumObjects());
    TEST_ASSERT_EQUAL(5, scene.getNumGenericObjects());
    TEST_ASSERT_EQUAL(1, scene.getNumBackgroundObjects());
    
    // We cannot test overflow because Scene assertions behave by exiting the program.
    // So we stop here, satisfied that we could fill the scene.

    // Spatial index can be built from current render list.
    printf("Done\n");
}

static void test_scene_addObject_sanitizes_and_deduplicates() {
    printf("Test: Scene addObject sanitize/dedup... ");

    Scene scene(4);
    Cuboid c(10, 10, 10, 1, 1, 1);
    c.visibilityDistance = 0;

    scene.addObject(&c);
    TEST_ASSERT_EQUAL(1, scene.getNumGenericObjects());
    TEST_ASSERT(c.visibilityDistance > 0);

    scene.addObject(&c);
    TEST_ASSERT_EQUAL(1, scene.getNumGenericObjects());

    printf("Done\n");
}

static void test_scene_createGroundSurfaceAt_sets_position() {
    printf("Test: Scene createGroundSurfaceAt position... ");

    Scene scene(4);
    Vector3L center(INT_TO_FIXED28_4(10), INT_TO_FIXED28_4(-2),
                    INT_TO_FIXED28_4(30));
    GroundSurface *g = scene.createGroundSurfaceAt(center, 20, 20, 1);

    TEST_ASSERT(g != 0);
    TEST_ASSERT_EQUAL(1, scene.getNumBackgroundObjects());
    TEST_ASSERT_EQUAL((Object3D *)g, scene.getBackgroundObject(0));
    TEST_ASSERT_EQUAL(center.x, g->position.x);
    TEST_ASSERT_EQUAL(center.y, g->position.y);
    TEST_ASSERT_EQUAL(center.z, g->position.z);

    printf("Done\n");
}

static void test_scene_createMountain_registers_in_generic_list() {
    printf("Test: Scene createMountain registers... ");

    Scene scene(4);
    TEST_ASSERT_EQUAL(0, scene.getNumObjects());
    TEST_ASSERT_EQUAL(0, scene.getNumGenericObjects());

    Mountain3D *m = scene.createMountain(200, 120, 1, 2, 3);
    TEST_ASSERT(m != 0);
    TEST_ASSERT_EQUAL(1, scene.getNumObjects());
    TEST_ASSERT_EQUAL(1, scene.getNumGenericObjects());
    TEST_ASSERT_EQUAL((Object3D *)m, scene.getGenericObject(0));

    printf("Done\n");
}

void run_scene_tests() {
    test_scene_management();
    test_scene_addObject_sanitizes_and_deduplicates();
    test_scene_createGroundSurfaceAt_sets_position();
    test_scene_createMountain_registers_in_generic_list();
}

#endif
