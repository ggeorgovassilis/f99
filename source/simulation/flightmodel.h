#ifndef FLIGHTMODEL_H
#define FLIGHTMODEL_H

#include "../3d/math3d.h"
#include "../3d/fixedarithmetics.h"

// Basic flight simulation model
// 
// Separation of concerns:
// This class handles the physics (velocity calculation, banking, stalling).
// It updates its own state (Position/Orientation).
// The Game Loop should sync this state to the 'Observer' (Camera) and 'Model' (Player Plane Mesh).

class FlightModel {
public:
    FlightModel();

    // Debug helper: logs if flight constants appear corrupted.
    // Intended for pinpointing memory overwrites.
    static void debugLogConstantsIfCorrupt(const char *where);

    // Debug helper: read raw constant words without logging.
    static void debugReadConstantsRaw(int &outMaxSpeed, int &outStallSpeed,
                                      int &outAccelRate);

    // -- Controls --
    
    // Set engine throttle 0-100%
    void setThrottle(int percent);
    int getThrottle() const;
    void adjustThrottle(int delta); // delta can be +/-

    // Control inputs (called every frame from Input)
    // delta is the control deflection amount (scaled by time/sensitivity)
    void inputPitch(angle_t delta, bool up);    // up=true for nose up
    void inputRoll(angle_t delta, bool right);  // right=true for bank right
    void inputYaw(angle_t delta, bool left);    // left=true for rudder left

    // -- Simulation --

    // Advance simulation by one tick
    void update();

    // -- State --
    
    Vector3L getPosition() const;
    void setPosition(const Vector3L& pos);

    angle_t getYaw() const;
    angle_t getPitch() const;
    angle_t getRoll() const;
    
    // Force specific orientation (e.g. reset)
    void setOrientation(angle_t y, angle_t p, angle_t r);

    fixed12_4_t getSpeed() const;

private:
    Vector3L position;
    angle_t yaw;
    angle_t pitch;
    angle_t roll;

    fixed12_4_t speed;      // Current forward airspeed
    int throttle;           // 0-100 target

    // Physics constants
    // These are simplified for 8086 performance
    fixed12_4_t currentLift; // calculated each frame to detect stall
};

#endif
