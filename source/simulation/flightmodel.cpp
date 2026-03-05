#include "flightmodel.h"
#include "../debug/debug.h"
#include "../misc/asserts.h"

#include <limits.h>

namespace {
static inline fixed12_4_t readFixed12_4Const(const fixed12_4_t *p) {
    volatile const fixed12_4_t *vp = p;
    fixed12_4_t out;
    out.setRaw16((short)vp->raw);
    return out;
}

static inline int readIntConst(const int *p) {
    volatile const int *vp = p;
    return *vp;
}

static inline fixed28_4_t readFixed28_4(const fixed28_4_t *p) {
    volatile const fixed28_4_t *vp = p;
    fixed28_4_t out;
    out.raw = vp->raw;
    return out;
}

static inline int angleToDegrees(angle_t a) {
    // BRADS (0..65535) -> degrees (0..359)
    return (int)(((long)a * 360L) >> 16);
}

static inline void fixed28_4_to_parts(fixed28_4_t v, char &sign,
                                     unsigned long &intPart,
                                     unsigned &frac4) {
    long x = v.raw32();
    assert(x != LONG_MIN);
    sign = (x < 0) ? '-' : '+';
    if (x < 0) {
        x = -x;
    }
    fixed28_4_t absV(x);
    intPart = (unsigned long)absV.parts.integer;
    frac4 = (unsigned)(absV.parts.frac * 625UL);
}

} // namespace

// Constants
// Speed is 12.4 fixed point. 1.0 = 16 units.
// Let's say top speed (100% throttle) is 8.0 units per tick.
// Existing code used MOVE_SPEED = FIXED_ONE >> 2 (0.25).
// 8.0 would be very fast. Let's stick to maybe 2.0 as max speed (32 units).
static const fixed12_4_t MAX_SPEED = INT_TO_FIXED(4); 
static const fixed12_4_t MIN_SPEED = INT_TO_FIXED(0);
static const fixed12_4_t STALL_SPEED = INT_TO_FIXED(1) + (INT_TO_FIXED(1) >> 1); // 1.5

// Acceleration: How fast we reach target speed
static const fixed12_4_t ACCEL_RATE = INT_TO_FIXED(1) >> 4; // 1/16 per tick

// Aerodynamics
// How fast the plane turns when banked.
static const int BANK_TURN_FACTOR = 400; // Empirical tuning

FlightModel::FlightModel() 
    : position(0, 50, 0),
      yaw(0), pitch(0), roll(0),
      speed(INT_TO_FIXED(1)), // Start with some speed
      throttle(50),
      currentLift(0)
{
    // Sanity checks: even if these are "impossible", we want them loud.
	assert(readFixed12_4Const(&MAX_SPEED).raw16() == 64);
	assert(readFixed12_4Const(&MIN_SPEED).raw16() == 0);
	assert(readFixed12_4Const(&STALL_SPEED).raw16() == 24);
	assert(readFixed12_4Const(&ACCEL_RATE).raw16() == 1);
    assert(readIntConst(&BANK_TURN_FACTOR) == 400);

    ASSERT_RANGE_INCLUSIVE(throttle, 0, 100);
}

void FlightModel::setThrottle(int percent) {
    // Defensive: clamp, then re-assert bounds.
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    throttle = percent;
    ASSERT_RANGE_INCLUSIVE(throttle, 0, 100);
}

int FlightModel::getThrottle() const {
    return throttle;
}

void FlightModel::adjustThrottle(int delta) {
    // Avoid 16-bit signed overflow UB on some toolchains/flags.
    long raw = (long)throttle + (long)delta;
    // This should never be huge; if it is, something is corrupt.
    assert(raw > -10000L);
    assert(raw < 10000L);
    setThrottle((int)raw);
}

void FlightModel::inputPitch(angle_t delta, bool up) {
    if (up) pitch += delta;
    else    pitch -= delta;
}

void FlightModel::inputRoll(angle_t delta, bool right) {
    if (right) roll += delta;
    else       roll -= delta;
}

void FlightModel::inputYaw(angle_t delta, bool left) {
    if (left) yaw += delta;
    else      yaw -= delta;
}

void FlightModel::setPosition(const Vector3L& pos) {
    position = pos;
}

Vector3L FlightModel::getPosition() const {
    return position;
}

angle_t FlightModel::getYaw() const { return yaw; }
angle_t FlightModel::getPitch() const { return pitch; }
angle_t FlightModel::getRoll() const { return roll; }

void FlightModel::setOrientation(angle_t y, angle_t p, angle_t r) {
    yaw = y;
    pitch = p;
    roll = r;
}

fixed12_4_t FlightModel::getSpeed() const {
    return speed;
}

void FlightModel::update() {
    // Re-check constants (treat as potentially corrupt memory).
	assert(readFixed12_4Const(&MAX_SPEED).raw16() == 64);
	assert(readFixed12_4Const(&MIN_SPEED).raw16() == 0);
	assert(readFixed12_4Const(&STALL_SPEED).raw16() == 24);
	assert(readFixed12_4Const(&ACCEL_RATE).raw16() == 1);
    assert(readIntConst(&BANK_TURN_FACTOR) == 400);

    ASSERT_RANGE_INCLUSIVE(throttle, 0, 100);

    // speed must stay within plausible bounds.
    // Allow a tiny cushion to catch wrap/overflow early without false positives.

    // 1. Calculate Target Speed based on Throttle
    // Max speed = 4.0 (64 units) at 100% throttle
    fixed12_4_t throttleFixed = INT_TO_FIXED(throttle);
    fixed12_4_t hundredFixed = INT_TO_FIXED(100);
    assert(hundredFixed != 0);
    assert(throttleFixed >= 0);
    assert(throttleFixed <= hundredFixed);

    fixed12_4_t throttleRatio = fixedDiv(throttleFixed, hundredFixed);
    // throttleRatio should be in [0,1] in Q12.4

    fixed12_4_t maxSpeed = readFixed12_4Const(&MAX_SPEED);
    fixed12_4_t targetSpeed = fixedMul(maxSpeed, throttleRatio);

    // 2. Accelerate/Decelerate
    assert(readFixed12_4Const(&ACCEL_RATE) >= 0);
    if (speed < targetSpeed) {
        speed += ACCEL_RATE;
        if (speed > targetSpeed) speed = targetSpeed;
    } else if (speed > targetSpeed) {
        speed -= ACCEL_RATE;
        if (speed < targetSpeed) speed = targetSpeed;
    }

    // Speed should now be within hard limits.

    // 3. Aerodynamic Turning (Bank-to-turn)
    // If we are banked, we turn.
    // +Roll (Right bank) -> Turns Right -> Yaw decreases (because Yaw+ is Left)
    // Amount is proportional to Sin(Roll)
    fixed2_14_t bankSin = fixedSinHigh(roll); // Q2.14 for precision (Max 16384)
    // Q2.14 sin range sanity
    assert(bankSin.raw16() >= fixed2_14_t((short)-16384).raw16());
    assert(bankSin.raw16() <= fixed2_14_t((short)16384).raw16());
    // We want Yaw -= bankSin * Factor
    
    // Original formula: fixedSin(roll) (Q12.4, Max 16) * 400 >> 4 = Max 400 units/frame.
    // New formula: fixedSinHigh(roll) (Q2.14, Max 16384) * 400 >> 14 = Max 400.
    // This provides much smoother turn rates for small bank angles.
    long turnProd = (long)bankSin * (long)readIntConst(&BANK_TURN_FACTOR);
    // |bankSin|<=16384, factor<=400 => |turnProd|<=6553600
    assert(turnProd >= -8000000L);
    assert(turnProd <= 8000000L);
    // NOTE: right-shift of negative is implementation-defined; keep the shift but
    // assert the result stays bounded.
    int turnDelta = (int)(turnProd >> 14);
    assert(turnDelta >= -readIntConst(&BANK_TURN_FACTOR));
    assert(turnDelta <= readIntConst(&BANK_TURN_FACTOR));

    // Correct turn direction when flying inverted (Pitch between 90 and 270 degrees)
    // When inverted, the Lift vector points "Down" (World), so the horizontal component
    // from Banking acts in the opposite direction relative to Yaw.
    if (pitch > ANGLE_90 && pitch < ANGLE_270) {
        turnDelta = -turnDelta;
    }

    // Since +Roll -> -Yaw
    yaw -= (angle_t)turnDelta;

    // 4. Calculate Velocity Vector
    // Forward direction depends on Yaw and Pitch
    // We use the same coordinate system as inputs:
    // +Y = Up
    // +Z = Forward (North)
    // +X = Right (East)
    // Yaw+ = Turn Left (towards -X)
    // Pitch+ = Nose Up (towards +Y)
    
    fixed12_4_t cosP = fixedCos(pitch);
    fixed12_4_t sinP = fixedSin(pitch);
    fixed12_4_t cosY = fixedCos(yaw);
    fixed12_4_t sinY = fixedSin(yaw);

    // sin/cos should be roughly within [-1, 1] in Q12.4, with tiny tolerance.

    // v_forward_local = (0, 0, speed)
    // We transform this by the orientation.
    // y = speed * sin(pitch)
    // h_speed = speed * cos(pitch)
    // x = h_speed * -sin(yaw)  (Left-handed yaw)
    // z = h_speed * cos(yaw)

    fixed12_4_t hSpeed = fixedMul(speed, cosP);
    
    fixed12_4_t dy = fixedMul(speed, sinP);
    // Scale down vertical speed so it's harder to climb/descend rapidly
    dy = fixedMul(dy, fixed12_4_t(FIXED_QUARTER));

    fixed12_4_t dx = fixedMul(hSpeed, -sinY);
    fixed12_4_t dz = fixedMul(hSpeed, cosY);

    // Velocity components should not exceed speed by much.
    fixed12_4_t absDx = fixedAbs(dx);
    fixed12_4_t absDy = fixedAbs(dy);
    fixed12_4_t absDz = fixedAbs(dz);
	assert(absDx <= fixed12_4_t((short)(speed.raw16() + 2)));
	assert(absDy <= fixed12_4_t((short)(speed.raw16() + 2)));
	assert(absDz <= fixed12_4_t((short)(speed.raw16() + 2)));

    // 5. Stall Physics (Simplified)
    // If too slow, we drop.
    // For simplicity, we just add a downward velocity if below stall speed,
    // and push the nose down.
    if (speed < STALL_SPEED) {
        // Drop speed depends on how deep in stall we are
        fixed12_4_t stallSeverity = STALL_SPEED - speed;
        assert(stallSeverity >= 0);
		assert(stallSeverity <= fixed12_4_t((short)(STALL_SPEED.raw16() - MIN_SPEED.raw16())));
        
        // Apply vertical drop (independent of pitch)
        // position.y -= stallSeverity;

        // Force nose down to recover speed (auto-correct stability)
        // Pitch decreases
        angle_t noseDrop = (angle_t)(stallSeverity * 16); 
        (void)noseDrop;
        // We gently push pitch towards -90 degrees (dive)
        // But simply subtracting is easier.
        // But we must handle the unsigned wrap-around carefully if pitch is near 0.
        // Actually pitch is angle_t (uint16). 
        // If we just subtract, it wraps. We should use signed arithmetic for checks.
        // Let's simply subtract, assuming the user will correct or crash.
        // pitch -= noseDrop;
        
        // Actually, let's just apply gravity to Y.
        position.y -= (stallSeverity >> 1);
    }
    
    // 6. Apply Velocity
	position.x.raw += (long)dx.raw16();
	position.y.raw += (long)dy.raw16();
	position.z.raw += (long)dz.raw16();

    // Ground collision check (simplest form)
    if (position.y < INT_TO_FIXED28_4(5)) {
        position.y = INT_TO_FIXED28_4(5);
        // Crash? Stop? Bounce? 
        // For now, just slide on the "ground"
        if (pitch > 32768) { // If pointing down (negative pitch in signed equivalent)
             pitch = 0; // Level out
        }
    }

    // Post-conditions
    ASSERT_RANGE_INCLUSIVE(throttle, 0, 100);
}
