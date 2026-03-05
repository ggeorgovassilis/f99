// Test group B: 3D object and scene rendering tests.
#include "test_framework.h"
#include "test_horizon.h"
#include "test_cuboid.h"
#include "test_groundsurface.h"
#include "test_mountain3d.h"
#include "test_object3d_helpers.h"

void run_test_group_b() {
    run_horizon_tests();
    run_cuboid_tests();
    run_groundsurface_tests();
    run_mountain3d_tests();
    run_object3d_helper_tests();
}
