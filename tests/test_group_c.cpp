// Test group C: engine, renderer widget, and integration tests.
#include "test_framework.h"
#include "test_scene.h"
#include "test_engine3d.h"
#include "test_speedometer.h"
#include "test_renderer_widgets.h"

void run_test_group_c() {
    run_scene_tests();
    run_engine3d_tests();
    run_speedometer_tests();
    run_renderer_widget_tests();
}
