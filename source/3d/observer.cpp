#include "observer.h"
#include "../debug/debug.h"

Observer::Observer()
    : position(0, 0, 0), yaw(0), pitch(0), roll(0), isMatrixDirty(true) {
    logf("Observer created at (0,0,0) with yaw=0, pitch=0, roll=0");
}


Matrix3x3HP Observer::getViewMatrixHP() const {
    if (isMatrixDirty) {
        buildViewMatrixHP(yaw, pitch, roll, cachedViewMatrixHP);

        isMatrixDirty = false;
    }
    return cachedViewMatrixHP;
}

Vector3L Observer::getPosition() const { return position; }
void Observer::setPosition(const Vector3L &pos) { position = pos; }

angle_t Observer::getYaw() const { return yaw; }
void Observer::setYaw(angle_t y) {
    if (yaw == y) return;
    yaw = y;
    isMatrixDirty = true;
}

angle_t Observer::getPitch() const { return pitch; }
void Observer::setPitch(angle_t p) {
    if (pitch == p) return;
    pitch = p;
    isMatrixDirty = true;
}

angle_t Observer::getRoll() const { return roll; }
void Observer::setRoll(angle_t r) {
    if (roll == r) return;
    roll = r;
    isMatrixDirty = true;
}
