#include "input.h"

#include "../simulation/flightmodel.h"
#include "../3d/math3d.h"
#include "../debug/debug.h"
#include "../3d/fixedarithmetics.h"

#include <conio.h>
#include <bios.h>
#include <stdlib.h>
#include <stdio.h>

static int angleToDegrees(angle_t a) {
    // BRADS (0..65535) -> degrees (0..359)
    return (int)(((long)a * 360L) >> 16);
}

static inline void fixed28_4_to_parts(fixed28_4_t v, char &sign,
                                     unsigned long &intPart,
                                     unsigned &frac4) {
    long x = v.raw32();
    sign = (x < 0) ? '-' : '+';
    if (x < 0) {
        x = -x;
    }
    fixed28_4_t absV(x);
    intPart = (unsigned long)absV.parts.integer;
    frac4 = (unsigned)(absV.parts.frac * 625UL);
}

bool Input::isKeyPressed() {
    return kbhit() != 0;
}

int Input::getKey() {
    int ch = getch();

    // Extended key (arrows, function keys, etc.)
    if (ch == 0 || ch == 0xE0) {
        int scan = getch();
        return 0x100 + scan;
    }

    return ch;
}

uchar Input::getModifiers() {
    unsigned int flags = _bios_keybrd(_KEYBRD_SHIFTSTATUS);

    uchar mods = 0;
    if (flags & 0x0001) mods |= MOD_SHIFT; // Right shift
    if (flags & 0x0002) mods |= MOD_SHIFT; // Left shift

    return mods;
}

bool Input::isShiftDown() {
    return (getModifiers() & MOD_SHIFT) != 0;
}

void Input::handleUnderscoreKey(FlightModel &model) {
    if (debugSequenceState == 2) {
        // _l_ sequence: Print info
        Vector3L pos = model.getPosition();
        char sx, sy, sz;
        unsigned long ix, iy, iz;
        unsigned fx, fy, fz;
        fixed28_4_to_parts(pos.x, sx, ix, fx);
        fixed28_4_to_parts(pos.y, sy, iy, fy);
        fixed28_4_to_parts(pos.z, sz, iz, fz);
        logf("Observer Location: %c%lu.%04u, %c%lu.%04u, %c%lu.%04u", sx, ix, fx,
             sy, iy, fy, sz, iz, fz);
        logf("Observer View (deg): Yaw: %d, Pitch: %d, Roll: %d",
            angleToDegrees(model.getYaw()),
            angleToDegrees(model.getPitch()),
            angleToDegrees(model.getRoll()));
        debugSequenceState = 0;
    } else if (debugSequenceState == 3) {
        // _l<coords>_ sequence: Teleport
        debugBuffer[debugBufferLen] = '\0';
        int x, y, z;
        // Try parsing x,y,z
        if (sscanf(debugBuffer, "%d,%d,%d", &x, &y, &z) == 3) {
            Vector3L targetPos;
            targetPos.x = INT_TO_FIXED28_4(x);
            targetPos.y = INT_TO_FIXED28_4(y);
            targetPos.z = INT_TO_FIXED28_4(z);
            model.setPosition(targetPos);
            logf("Teleported to %d, %d, %d", x, y, z);
        } else {
            logf("Invalid teleport format '%s'. Use x,y,z", debugBuffer);
        }
        debugSequenceState = 0;
    } else if (debugSequenceState == 5) {
        // _v<angles>_ sequence: Set yaw/pitch/roll (degrees)
        debugBuffer[debugBufferLen] = '\0';
        int yawDeg, pitchDeg, rollDeg;
        if (sscanf(debugBuffer, "%d,%d,%d", &yawDeg, &pitchDeg, &rollDeg) == 3) {
            model.setOrientation(DEG_TO_ANGLE(yawDeg), DEG_TO_ANGLE(pitchDeg), DEG_TO_ANGLE(rollDeg));
            logf("Set view to Yaw: %d, Pitch: %d, Roll: %d", yawDeg, pitchDeg, rollDeg);
        } else {
            logf("Invalid view format '%s'. Use yaw,pitch,roll", debugBuffer);
        }
        debugSequenceState = 0;
    } else if (debugSequenceState == 4) {
        // _v_ sequence with no params: reset state
        debugSequenceState = 0;
    } else {
        // Start of sequence or unexpected _
        debugSequenceState = 1;
    }
}

bool Input::handleInput(FlightModel &model, angle_t turnSpeed) {
    // No key waiting: nothing to do this frame
    if (!isKeyPressed()) {
        return true;
    }

    // Double speeds if SHIFT is held
    if (isShiftDown()) {
        turnSpeed = (angle_t)(turnSpeed << 1);
    }

    // Drain buffered keys so we don't let the BIOS/DOS key buffer fill up.
    while (isKeyPressed()) {
        int key = getKey();

        if (key == '_') {
            handleUnderscoreKey(model);
        } else if (debugSequenceState == 1 && key == 'l') {
            debugSequenceState = 2;
        } else if (debugSequenceState == 1 && key == 'r') {
            Vector3L resetPos;
            resetPos.x = 0;
            resetPos.y = INT_TO_FIXED28_4(20);
            resetPos.z = 0;
            model.setPosition(resetPos);
            model.setOrientation(0, 0, 0);
            logf("Flight Model view & location reset");
            debugSequenceState = 0;
        } else if (debugSequenceState == 1 && key == 'v') {
            debugSequenceState = 4;
        } else if (debugSequenceState == 2 && ((key >= '0' && key <= '9') || key == '-')) {
            // Start accumulating params
            debugSequenceState = 3;
            debugBufferLen = 0;
            if (debugBufferLen < 31) {
                debugBuffer[debugBufferLen++] = (char)key;
            }
        } else if (debugSequenceState == 4 && ((key >= '0' && key <= '9') || key == '-')) {
            // Start accumulating view params
            debugSequenceState = 5;
            debugBufferLen = 0;
            if (debugBufferLen < 31) {
                debugBuffer[debugBufferLen++] = (char)key;
            }
        } else if (debugSequenceState == 3) {
            // Accumulating params
            if ((key >= '0' && key <= '9') || key == ',' || key == '-') {
                if (debugBufferLen < 31) {
                    debugBuffer[debugBufferLen++] = (char)key;
                }
            } else {
                // Invalid character for coords, reset
                debugSequenceState = 0;
            }
        } else if (debugSequenceState == 5) {
            // Accumulating view params
            if ((key >= '0' && key <= '9') || key == ',' || key == '-') {
                if (debugBufferLen < 31) {
                    debugBuffer[debugBufferLen++] = (char)key;
                }
            } else {
                // Invalid character for angles, reset
                debugSequenceState = 0;
            }
        } else {
            debugSequenceState = 0;
        }

        switch (key) {
        case Input::KEY_ESC:
        case Input::KEY_Q:
            return false;

        case Input::KEY_UP:
            model.inputPitch(turnSpeed, true);
            break;

		case Input::KEY_DOWN:
			model.inputPitch(turnSpeed, false);
			break;

        case Input::KEY_LEFT:
            model.inputRoll(turnSpeed, false); // Banks Left
            break;

        case Input::KEY_RIGHT:
            model.inputRoll(turnSpeed, true); // Banks Right
            break;

        // Yaw controls (optional, if user wants rudder)
        // Let's use Comma/Period for now (< >)
        case ',':
            model.inputYaw(turnSpeed, true);
            break;
        case '.':
            model.inputYaw(turnSpeed, false);
            break;

        case Input::KEY_PLUS:
            model.adjustThrottle(5); // Increase throttle
            break;

        case Input::KEY_MINUS:
            model.adjustThrottle(-5); // Decrease throttle
            break;

        // Debug Movement (WASD + ZX)
        case Input::KEY_W:
        case Input::KEY_W_SHIFT: {
            fixed12_4_t speed = INT_TO_FIXED(2);
            if (isShiftDown()) speed.setRaw16((short)(speed.raw16() << 1));
			angle_t yaw = model.getYaw();
            Vector3L pos = model.getPosition();
            pos.x.raw += (long)fixedMul(speed, -fixedSin(yaw));
            pos.z.raw += (long)fixedMul(speed, fixedCos(yaw));
            model.setPosition(pos);
            break;
        }

        case Input::KEY_S:
        case Input::KEY_S_SHIFT: {
            fixed12_4_t speed = INT_TO_FIXED(2);
            if (isShiftDown()) speed.setRaw16((short)(speed.raw16() << 1));
			angle_t yaw = model.getYaw();
            Vector3L pos = model.getPosition();
            pos.x.raw -= (long)fixedMul(speed, -fixedSin(yaw));
            pos.z.raw -= (long)fixedMul(speed, fixedCos(yaw));
            model.setPosition(pos);
            break;
        }

        case Input::KEY_A:
        case Input::KEY_A_SHIFT: {
            // Move Left
            fixed12_4_t speed = INT_TO_FIXED(2);
            if (isShiftDown()) speed.setRaw16((short)(speed.raw16() << 1));
            angle_t yaw = model.getYaw() + ANGLE_90;
            Vector3L pos = model.getPosition();
            pos.x.raw += (long)fixedMul(speed, -fixedSin(yaw));
            pos.z.raw += (long)fixedMul(speed, fixedCos(yaw));
            model.setPosition(pos);
            break;
        }

        case Input::KEY_D:
        case Input::KEY_D_SHIFT: {
            // Move Right
            fixed12_4_t speed = INT_TO_FIXED(2);
            if (isShiftDown()) speed.setRaw16((short)(speed.raw16() << 1));
            angle_t yaw = model.getYaw() + ANGLE_90;
            Vector3L pos = model.getPosition();
            pos.x.raw -= (long)fixedMul(speed, -fixedSin(yaw));
            pos.z.raw -= (long)fixedMul(speed, fixedCos(yaw));
            model.setPosition(pos);
            break;
        }

        case Input::KEY_Z:
        case Input::KEY_Z_SHIFT: {
            // Move Up
            fixed12_4_t speed = INT_TO_FIXED(2);
            if (isShiftDown()) speed.setRaw16((short)(speed.raw16() << 1));
            Vector3L pos = model.getPosition();
			pos.y.raw += (long)speed.raw16();
            model.setPosition(pos);
            break;
        }

        case Input::KEY_X:
        case Input::KEY_X_SHIFT: {
            // Move Down
            fixed12_4_t speed = INT_TO_FIXED(2);
			if (isShiftDown()) speed.setRaw16((short)(speed.raw16() << 1));
            Vector3L pos = model.getPosition();
			pos.y.raw -= (long)speed.raw16();
            model.setPosition(pos);
            break;
        }
        }
    }

    return true;
}