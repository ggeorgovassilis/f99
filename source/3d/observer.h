#ifndef OBSERVER_H
#define OBSERVER_H

#include "math3d.h"

/*
 * View / coordinate conventions
 *
 * World space is Left-Handed:
 * - +X = right
 * - +Y = up
 * - +Z = forward
 *
 * Angles are BRADS (angle_t): 0..65535 maps to 0..360 degrees.
 * Positive rotations are defined by in-game controls / visual intuition:
 * - yaw   + => turn left (looking down +Y, world turns CCW)
 * - pitch + => nose up / look up (rotate around +X)
 * - roll  + => bank right (camera clockwise when looking along +Z; world appears CCW)
 *
 * Matrix conventions:
 * - Matrices are stored as m[row][col].
 * - Engine math uses row-vectors: v' = v * M.
 * - getViewMatrix() returns the rotation that transforms a world-space direction
 *   into view/camera space for the current observer orientation.
 */
class Observer {
private:
    Vector3L position;
    angle_t yaw;    // Rotation around +Y (yaw + turns left)
    angle_t pitch;  // Rotation around +X (pitch + looks up)
    angle_t roll;   // Rotation around +Z (roll + banks right)

    mutable Matrix3x3HP cachedViewMatrixHP;
    mutable bool isMatrixDirty;

public:
    Observer();

    Matrix4x4 getViewMatrix() const;
    Matrix3x3HP getViewMatrixHP() const;

    Vector3L getPosition() const;
    void setPosition(const Vector3L& pos);

    angle_t getYaw() const;
    void setYaw(angle_t yaw);

    angle_t getPitch() const;
    void setPitch(angle_t pitch);

    angle_t getRoll() const;
    void setRoll(angle_t roll);
};

#endif
