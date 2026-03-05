#ifndef TEST_HORIZON_H
#define TEST_HORIZON_H

#include "test_framework.h"
#include "../source/graphics/graphics.h"
#include "render_device_test_helpers.h"
#include "../source/horizon/horizon.h"
#include "../source/3d/fixedarithmetics.h"
#include "../source/3d/observer.h"

// Keep tests consistent with Engine3D's fixed 60° vertical FOV.
// fy = (H/2) / tan(30°) = (H/2) * sqrt(3)
static const long SQRT3_Q16_16 = 113512L; // round(sqrt(3) * 65536)

static short testFocalForHeight(ushort h) {
    const ushort halfH = (ushort)(h >> 1);
    const long fy = (((long)halfH * SQRT3_Q16_16) + 0x8000L) >> 16;
    return clampShort(fy);
}

static void test_horizon_level_splits_sky_ground() {
    EGARamDevice dev;
    RenderGfx gfx(dev);
    Observer obs;
    Horizon horizon;

    Rectangle vp = {0, 0, dev.getWidth(), dev.getHeight()};
    const short f = testFocalForHeight(dev.getHeight());
    horizon.setFocalLength(f);
    horizon.prepare(obs, dev.getWidth(), dev.getHeight());
    horizon.draw(gfx, vp);

    const ushort cx = (ushort)(dev.getWidth() >> 1);
    const ushort yTop = 0;
    const ushort yBottom = (ushort)(dev.getHeight() - 1);

    // Level horizon: sky at top, ground at bottom.
    TEST_ASSERT_EQUAL(EGA_LIGHT_BLUE, rd_getPixel(dev, cx, yTop));
    TEST_ASSERT_EQUAL(EGA_GREEN, rd_getPixel(dev, cx, yBottom));

    printf("Horizon level split passed\n");
}

static void test_horizon_all_sky_when_looking_up() {
    EGARamDevice dev;
    RenderGfx gfx(dev);
    Observer obs;
    obs.setPitch(ANGLE_90);
    Horizon horizon;

    Rectangle vp = {0, 0, dev.getWidth(), dev.getHeight()};
    const short f = testFocalForHeight(dev.getHeight());
    horizon.setFocalLength(f);
    horizon.prepare(obs, dev.getWidth(), dev.getHeight());
    horizon.draw(gfx, vp);

    TEST_ASSERT_EQUAL(EGA_LIGHT_BLUE, rd_getPixel(dev, 0, 0));
    TEST_ASSERT_EQUAL(EGA_LIGHT_BLUE, rd_getPixel(dev, 0, (ushort)(dev.getHeight() - 1)));

    printf("Horizon all sky (looking up) passed\n");
}

static void test_horizon_all_ground_when_looking_down() {
    EGARamDevice dev;
    RenderGfx gfx(dev);
    Observer obs;
    obs.setPitch(ANGLE_270);
    Horizon horizon;

    Rectangle vp = {0, 0, dev.getWidth(), dev.getHeight()};
    const short f = testFocalForHeight(dev.getHeight());
    horizon.setFocalLength(f);
    horizon.prepare(obs, dev.getWidth(), dev.getHeight());
    horizon.draw(gfx, vp);

    TEST_ASSERT_EQUAL(EGA_GREEN, rd_getPixel(dev, 0, 0));
    TEST_ASSERT_EQUAL(EGA_GREEN, rd_getPixel(dev, 0, (ushort)(dev.getHeight() - 1)));

    printf("Horizon all ground (looking down) passed\n");
}

static void test_horizon_roll_30_degrees_tilt() {
    EGARamDevice dev;
    RenderGfx gfx(dev);
    const short f = testFocalForHeight(dev.getHeight());
    const angle_t roll30 = (angle_t)((30L * ANGLE_TURN) / 360L);
    Observer obs;
    obs.setRoll(roll30);
    Horizon horizon;

    Rectangle vp = {0, 0, dev.getWidth(), dev.getHeight()};
    horizon.setFocalLength(f);
    horizon.prepare(obs, dev.getWidth(), dev.getHeight());
    horizon.draw(gfx, vp);

    const ushort yMid = (ushort)(dev.getHeight() >> 1);
    const ushort xLeft = 0;
    const ushort xRight = (ushort)(dev.getWidth() - 1);

    // With roll, left/right at midline should differ (tilted horizon).
    const uchar left = rd_getPixel(dev, xLeft, yMid);
    const uchar right = rd_getPixel(dev, xRight, yMid);
    TEST_ASSERT(left != right);

    printf("Horizon roll 30 degrees tilt passed\n");
}

static void test_horizon_pitch_180_inverted() {
    EGARamDevice dev;
    RenderGfx gfx(dev);
    const short f = testFocalForHeight(dev.getHeight());
    // Pitch 180 = Upside down.
    // Normally straight level: Sky Top, Ground Bottom.
    // Upside down: Ground Top, Sky Bottom.
    Observer obs;
    obs.setPitch(ANGLE_180);
    Horizon horizon;
    
    Rectangle vp = {0, 0, dev.getWidth(), dev.getHeight()};
    horizon.setFocalLength(f);
    horizon.prepare(obs, dev.getWidth(), dev.getHeight());
    horizon.draw(gfx, vp);
    
    const ushort cx = (ushort)(dev.getWidth() >> 1);
    const ushort yBottom = (ushort)(dev.getHeight() - 1);

    // Top pixel -> GREEN (Ground)
    TEST_ASSERT_EQUAL(EGA_GREEN, rd_getPixel(dev, cx, 0));
    
    // Bottom pixel -> LIGHT_BLUE (Sky)
    TEST_ASSERT_EQUAL(EGA_LIGHT_BLUE, rd_getPixel(dev, cx, yBottom));
    
    printf("Horizon pitch 180 (Inverted) passed\n");
}

static void test_horizon_yaw_rotations_level() {
    // If Pitch is 0 and Roll is 0, changing Yaw (heading) should NOT change the horizon level.
    // It should always be perfectly split in the middle (Sky Top, Ground Bottom).
    
    EGARamDevice dev;
    RenderGfx gfx(dev);
    Horizon horizon;
    const short f = testFocalForHeight(dev.getHeight());
    
    // Test Yaw 90 (East)
    {
        rd_clear(dev, 0);
        Observer obs;
        obs.setYaw(ANGLE_90);
        Rectangle vp = {0, 0, dev.getWidth(), dev.getHeight()};
        horizon.setFocalLength(f);
        horizon.prepare(obs, dev.getWidth(), dev.getHeight());
        horizon.draw(gfx, vp);
        
        const ushort cx = (ushort)(dev.getWidth() >> 1);
        TEST_ASSERT_EQUAL(EGA_LIGHT_BLUE, rd_getPixel(dev, cx, 10));
        TEST_ASSERT_EQUAL(EGA_GREEN, rd_getPixel(dev, cx, (ushort)(dev.getHeight() - 10)));
    }

    // Test Yaw 180 (South)
    {
        rd_clear(dev, 0);
        Observer obs;
        obs.setYaw(ANGLE_180);
        Rectangle vp = {0, 0, dev.getWidth(), dev.getHeight()};
        horizon.setFocalLength(f);
        horizon.prepare(obs, dev.getWidth(), dev.getHeight());
        horizon.draw(gfx, vp);
        
        const ushort cx = (ushort)(dev.getWidth() >> 1);
        TEST_ASSERT_EQUAL(EGA_LIGHT_BLUE, rd_getPixel(dev, cx, 10));
        TEST_ASSERT_EQUAL(EGA_GREEN, rd_getPixel(dev, cx, (ushort)(dev.getHeight() - 10)));
    }

    // Test Yaw 270 (West)
    {
        rd_clear(dev, 0);
        Observer obs;
        obs.setYaw(ANGLE_270);
        Rectangle vp = {0, 0, dev.getWidth(), dev.getHeight()};
        horizon.setFocalLength(f);
        horizon.prepare(obs, dev.getWidth(), dev.getHeight());
        horizon.draw(gfx, vp);
        
        const ushort cx = (ushort)(dev.getWidth() >> 1);
        TEST_ASSERT_EQUAL(EGA_LIGHT_BLUE, rd_getPixel(dev, cx, 10));
        TEST_ASSERT_EQUAL(EGA_GREEN, rd_getPixel(dev, cx, (ushort)(dev.getHeight() - 10)));
    }
    
    printf("Horizon yaw rotations (Level) passed\n");
}

static void test_horizon_yaw_with_pitch() {
    // If we Pitch UP 45 degrees, we see MORE Sky.
    // Regardless of Yaw, expected result is consistent (since Roll is 0).
    // Sky line should move DOWN. (Horizon line is below center).
    
    EGARamDevice dev;
    RenderGfx gfx(dev);
    Horizon horizon;
    const short f = testFocalForHeight(dev.getHeight());
    
    angle_t pitch45 = ANGLE_90 / 2;
    
    // Yaw 0
    {
        Observer obs;
        obs.setPitch(pitch45);
        Rectangle vp = {0, 0, dev.getWidth(), dev.getHeight()};
        horizon.setFocalLength(f);
        horizon.prepare(obs, dev.getWidth(), dev.getHeight());
        horizon.draw(gfx, vp);
        
        // Center should be SKY (since we looked up)
        const ushort cx = (ushort)(dev.getWidth() >> 1);
        const ushort cy = (ushort)(dev.getHeight() >> 1);
        TEST_ASSERT_EQUAL(EGA_LIGHT_BLUE, rd_getPixel(dev, cx, cy));
        
        // Bottom should still be ground?
        // vFOV is 60 degrees.
        // If Pitch is 45, horizon is at bottom of screen?
        // Let's check a pixel near bottom.
        // If 45 deg pitch, horizon line is low.
    }
    
    // Yaw 90
    {
        Observer obs;
        obs.setYaw(ANGLE_90);
        obs.setPitch(pitch45);
        Rectangle vp = {0, 0, dev.getWidth(), dev.getHeight()};
        horizon.setFocalLength(f);
        horizon.prepare(obs, dev.getWidth(), dev.getHeight());
        horizon.draw(gfx, vp);
        
        // Center should be SKY
        const ushort cx = (ushort)(dev.getWidth() >> 1);
        const ushort cy = (ushort)(dev.getHeight() >> 1);
        TEST_ASSERT_EQUAL(EGA_LIGHT_BLUE, rd_getPixel(dev, cx, cy));
    }
    
    printf("Horizon yaw with pitch passed\n");
}

static int countColorsOtherThanSkyGround(const EGARamDevice &dev) {
    int other = 0;
    for (ushort y = 0; y < dev.getHeight(); ++y) {
        for (ushort x = 0; x < dev.getWidth(); ++x) {
            const uchar c = rd_getPixel(dev, x, y);
            if (c != SKY && c != GROUND) {
                ++other;
            }
        }
    }
    return other;
}

static int countColor(const EGARamDevice &dev, uchar color) {
    int count = 0;
    for (ushort y = 0; y < dev.getHeight(); ++y) {
        for (ushort x = 0; x < dev.getWidth(); ++x) {
            if (rd_getPixel(dev, x, y) == color) {
                ++count;
            }
        }
    }
    return count;
}

static void test_horizon_extreme_roll_bounds() {
    EGARamDevice dev;
    RenderGfx gfx(dev);
    const short f = testFocalForHeight(dev.getHeight());
    const angle_t roll89 = (angle_t)((89L * ANGLE_TURN) / 360L);
    Observer obs;
    obs.setRoll(roll89);
    Horizon horizon;

    Rectangle vp = {0, 0, dev.getWidth(), dev.getHeight()};
    horizon.setFocalLength(f);
    horizon.prepare(obs, dev.getWidth(), dev.getHeight());
    horizon.draw(gfx, vp);

    const int skyCount = countColor(dev, SKY);
    const int groundCount = countColor(dev, GROUND);
    const int otherCount = countColorsOtherThanSkyGround(dev);

    TEST_ASSERT(skyCount > 0);
    TEST_ASSERT(groundCount > 0);
    TEST_ASSERT_EQUAL(0, otherCount);

    printf("Horizon extreme roll bounds passed\n");
}

static void test_horizon_extreme_pitch_uniform_fill() {
    EGARamDevice dev;
    RenderGfx gfx(dev);
    const short f = testFocalForHeight(dev.getHeight());
    const angle_t pitch89 = (angle_t)((89L * ANGLE_TURN) / 360L);
    Observer obs;
    obs.setPitch(pitch89);
    Horizon horizon;

    Rectangle vp = {0, 0, dev.getWidth(), dev.getHeight()};
    horizon.setFocalLength(f);
    horizon.prepare(obs, dev.getWidth(), dev.getHeight());
    horizon.draw(gfx, vp);

    const int skyCount = countColor(dev, SKY);
    const int groundCount = countColor(dev, GROUND);
    const int otherCount = countColorsOtherThanSkyGround(dev);
    const int total = (int)dev.getWidth() * (int)dev.getHeight();

    TEST_ASSERT_EQUAL(0, otherCount);
    TEST_ASSERT_EQUAL(total, skyCount + groundCount);
    TEST_ASSERT((skyCount == 0) || (groundCount == 0));

    printf("Horizon extreme pitch uniform fill passed\n");
}

inline void run_horizon_tests() {
    printf("Running horizon tests...\n");
    fflush(stdout);
    test_horizon_level_splits_sky_ground();
    test_horizon_all_sky_when_looking_up();
    test_horizon_all_ground_when_looking_down();
    test_horizon_roll_30_degrees_tilt();
    test_horizon_pitch_180_inverted();
    test_horizon_yaw_rotations_level();
    test_horizon_yaw_with_pitch();
    test_horizon_extreme_roll_bounds();
    test_horizon_extreme_pitch_uniform_fill();
}

#endif
