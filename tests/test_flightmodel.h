#ifndef TEST_FLIGHTMODEL_H
#define TEST_FLIGHTMODEL_H

#include "../source/simulation/flightmodel.h"
#include "test_framework.h"

static void run_flightmodel_tests() {
    printf("Running FlightModel tests...\n");
    
    FlightModel model;
    
    // Initial state
    TEST_ASSERT_EQUAL(50, model.getThrottle());
    fixed12_4_t initSpeed = model.getSpeed();
    TEST_ASSERT(initSpeed > 0);
    
    // Test Throttle
    model.setThrottle(100);
    TEST_ASSERT_EQUAL(100, model.getThrottle());
    
    // Run simulation for a few ticks and check acceleration
    for(int i=0; i<10; i++) model.update();
    TEST_ASSERT(model.getSpeed() > initSpeed); // Should have accelerated
    
    // Test Turning
    model.setOrientation(0, 0, 0); // Reset
    model.inputRoll(2000, true); // Bank Right ~11 degrees
    angle_t roll = model.getRoll();
    TEST_ASSERT(roll > 0);
    
    angle_t initialYaw = model.getYaw(); // 0
    model.update(); // Should turn right -> Yaw decreases (Yaw+ is Left)
    model.update();
    
    // angle is unsigned, so small negative becomes large positive
    angle_t newYaw = model.getYaw();
    TEST_ASSERT(newYaw != 0);
    // 0 - delta -> huge number (e.g. 65500)
    TEST_ASSERT(newYaw > 60000); 

}
#endif
