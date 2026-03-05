// Test group A: math, utility, and data-structure tests.
#include "test_framework.h"
#include "test_utils.h"
#include "test_math3d.h"
#include "test_observer.h"
#include "test_flightmodel.h"
#include "test_commandline.h"
#include "test_dda_stepper.h"
#include "test_dirtyregions.h"

void run_test_group_a() {
    run_utils_tests();
    run_math3d_tests();
    run_observer_tests();
    run_flightmodel_tests();
    run_commandline_tests();
    run_dda_stepper_tests();
    run_dirtyregions_tests();
}
