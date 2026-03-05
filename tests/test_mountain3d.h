#ifndef TEST_MOUNTAIN3D_H
#define TEST_MOUNTAIN3D_H

#include "test_framework.h"

#include "../source/3d/mountain3d.h"
#include "../source/3d/observer.h"
#include "../source/3d/rendercontext.h"
#include "../source/3d/fixedarithmetics.h"

#include "../source/graphics/graphics.h"

#include "render_device_test_helpers.h"

static inline void count_colors(const EGARamDevice &dev, ushort w, ushort h,
                                uchar c0, uchar c1, uchar c2,
                                long &outN0, long &outN1, long &outN2) {
    outN0 = 0;
    outN1 = 0;
    outN2 = 0;
    for (ushort y = 0; y < h; ++y) {
        for (ushort x = 0; x < w; ++x) {
            const uchar p = rd_getPixel(dev, x, y);
            if (p == c0)
                ++outN0;
            else if (p == c1)
                ++outN1;
            else if (p == c2)
                ++outN2;
        }
    }
}

static inline uchar visible_mask_from_counts(long n0, long n1, long n2) {
    uchar m = 0;
    if (n0 > 0)
        m |= 1;
    if (n1 > 0)
        m |= 2;
    if (n2 > 0)
        m |= 4;
    return m;
}

static void run_mountain3d_tests() {
    printf("Running mountain3d tests...\n");

    // Use distinct colors per face so we can detect which faces actually drew.
    const uchar C0 = 1;
    const uchar C1 = 2;
    const uchar C2 = 3;

    Mountain3D m(1200, 800, C0, C1, C2);

    Observer obs;
    obs.setYaw(DEG_TO_ANGLE(27));
    obs.setPitch(DEG_TO_ANGLE(0));
    obs.setRoll(DEG_TO_ANGLE(0));
    const Matrix3x3HP viewRot = obs.getViewMatrixHP();

    EGARamDevice dev(320, 200);
    RenderGfx gfx(dev);
    DirtyRegions dirty(dev.getWidth(), dev.getHeight());

    // Roughly match Engine3D defaults for this buffer size.
    const ushort halfW = 160;
    const ushort halfH = 100;
    const short focal = 140;

    RenderContext ctx(gfx, dirty, INT_TO_FIXED(10), focal, halfW,
                      halfH);

    // Pick a far-but-safe view offset: keep vertex+offset within Q12.4 range
    // (avoid clamping), yet large enough that 32-bit cross/dot would overflow.
    const Vector3 off1(INT_TO_FIXED(500), INT_TO_FIXED(-44), INT_TO_FIXED(1300));
    const Vector3 off2(INT_TO_FIXED(480), INT_TO_FIXED(-44), INT_TO_FIXED(1340));
    const Vector3 off3(INT_TO_FIXED(460), INT_TO_FIXED(-44), INT_TO_FIXED(1380));

    long n0a, n1a, n2a;
    long n0b, n1b, n2b;
    long n0c, n1c, n2c;

    rd_clear(dev, 0);
    gfx.setColor(0);
    dirty.clear();
    m.render(ctx, viewRot, off1, fixed28_4_t(0));
    count_colors(dev, dev.getWidth(), dev.getHeight(), C0, C1, C2, n0a, n1a,
                 n2a);

    rd_clear(dev, 0);
    gfx.setColor(0);
    dirty.clear();
    m.render(ctx, viewRot, off2, fixed28_4_t(0));
    count_colors(dev, dev.getWidth(), dev.getHeight(), C0, C1, C2, n0b, n1b,
                 n2b);

    rd_clear(dev, 0);
    gfx.setColor(0);
    dirty.clear();
    m.render(ctx, viewRot, off3, fixed28_4_t(0));
    count_colors(dev, dev.getWidth(), dev.getHeight(), C0, C1, C2, n0c, n1c,
                 n2c);

    const uchar ma = visible_mask_from_counts(n0a, n1a, n2a);
    const uchar mb = visible_mask_from_counts(n0b, n1b, n2b);
    const uchar mc = visible_mask_from_counts(n0c, n1c, n2c);

    // In a convex trihedral, you should typically see 1-2 faces.
    // The regression we care about is unstable toggling due to overflow.
    TEST_ASSERT(ma != 0);
    TEST_ASSERT(mb != 0);
    TEST_ASSERT(mc != 0);
    TEST_ASSERT_EQUAL(ma, mb);
    TEST_ASSERT_EQUAL(ma, mc);
}

#endif
