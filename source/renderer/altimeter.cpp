#include "altimeter.h"

#include "../3d/rendercontext.h"

#include "tinyfont3x5.h"

#include "../graphics/ega.h"
#include "../3d/fixedarithmetics.h"
#include <assert.h>
#include "../misc/vscodequirks.h"

#define COLOR_COCKPIT_DARK_TRIM COLOR_BLACK
#define COLOR_COCKPIT_LIGHT_TRIM COLOR_LIGHT_GRAY

Altimeter::Altimeter(ushort cockpitHeightPx) : m_cockpitHeightPx(cockpitHeightPx) {
    invalidate();
}

void Altimeter::setHeightPx(ushort cockpitHeightPx) {
    m_cockpitHeightPx = cockpitHeightPx;
    invalidate();
}

void Altimeter::invalidate() {
    m_lastDisplayKey[0] = -1;
    m_lastDisplayKey[1] = -1;
}

void Altimeter::render(const RenderContext &ctx, const Observer &observer) {
    RenderGfx &gfx = ctx.gfx;
    const ushort screenW = gfx.getWidth();
    const ushort screenH = gfx.getHeight();

    if (m_cockpitHeightPx == 0) {
        return;
    }

    assert(m_cockpitHeightPx <= screenH);
    const ushort cockpitH = m_cockpitHeightPx;
    const ushort cockpitTop = (ushort)(screenH - cockpitH);
    if (cockpitTop >= screenH) {
        return;
    }

    // Layout matches Cockpit::drawStatic().
    const ushort usableW = (ushort)(screenW & (ushort)~7);
    if (usableW < 8) {
        return;
    }

    // Scale legacy (640x350) cockpit layout constants to the current cockpit height.
    // Old cockpit height: 350 - 210 = 140.
    const ushort kLegacyCockpitH = 140;
    const ushort yOff0 = (ushort)(((unsigned long)cockpitH * 12UL) /
                                  (unsigned long)kLegacyCockpitH);
    const ushort yOff1 = (ushort)(((unsigned long)cockpitH * 52UL) /
                                  (unsigned long)kLegacyCockpitH);
    const ushort yOff2 = (ushort)(((unsigned long)cockpitH * 92UL) /
                                  (unsigned long)kLegacyCockpitH);

    // Legacy horizontal layout (640-wide): left 256px, middle 128px, right 256px.
    // Preserve the same 2:1:2 proportions, byte-aligned.
    ushort leftW = (ushort)((usableW * 2U) / 5U);
    ushort midW = (ushort)(usableW / 5U);
    leftW = (ushort)(leftW & (ushort)~7);
    midW = (ushort)(midW & (ushort)~7);
    if (leftW < 8)
        leftW = 8;
    if (midW < 8)
        midW = 8;
    if ((ushort)(leftW + midW) >= usableW) {
        leftW = usableW;
        midW = 0;
    }

    const ushort x0L = 0;
    const ushort x1L = (ushort)(leftW - 1);

    const ushort y0 = (ushort)(cockpitTop + yOff0);
    const ushort y1 = (ushort)(cockpitTop + yOff1);
    const ushort y2 = (ushort)(cockpitTop + yOff2);
    if (y0 >= screenH || y1 <= y0) {
        return;
    }

    // Tape rectangle inside the left panel. Keep it byte-aligned.
    const ushort tapeMarginX = (ushort)8;
    const ushort tapeW = (ushort)40; // multiple of 8

    ushort tapeX0 = (ushort)(x0L + tapeMarginX);
    tapeX0 = (ushort)(tapeX0 & (ushort)~7);
    ushort tapeX1 = (ushort)(tapeX0 + tapeW - 1);
    if (tapeX1 > x1L) {
        return;
    }
    tapeX1 = (ushort)(tapeX1 | 7);
    if (tapeX1 > x1L) {
        tapeX1 = (ushort)(x1L & (ushort)~7);
        tapeX1 = (ushort)(tapeX1 + 7);
        if (tapeX1 <= tapeX0) {
            return;
        }
    }

    // Use (almost) the full cockpit height for the tape:
    // start below the separator line(s) and leave a small bottom margin.
    ushort tapeY0 = (ushort)(cockpitTop + 2);
    ushort tapeY1 = (ushort)(screenH - 2);
    if (tapeY1 <= tapeY0) {
        return;
    }

    const ushort tapeH = (ushort)(tapeY1 - tapeY0 + 1);
    if (tapeH < 14) {
        return;
    }

    // Tape parameters.
    const short stepM = 100;
    // Pixels per 100m step. Scale with cockpit height (legacy 140px).
    short pxPerStep = (int)(((unsigned long)tapeH * 8UL) /
                          (unsigned long)kLegacyCockpitH);
    if (pxPerStep < 4)
        pxPerStep = 4;
    if (pxPerStep > 10)
        pxPerStep = 10;

    // Read altitude from world Y (meters). Cache per draw page because we
    // render into a double-buffered screen.
    const uchar page = gfx.getDrawPage();
    const short cacheIndex = (page < 2) ? (int)page : -1;
    Vector3L pos = observer.getPosition();
    short altMeters = fixed28_4_to_int(pos.y);
    if (altMeters < 0) {
        altMeters = 0;
    }
    altMeters*=4;
    // Determine what would actually be shown.
    // The tape is quantized by (baseStep, scrollPx); small meter changes that
    // don't affect these values would produce identical pixels.
    const short baseStep = altMeters / stepM;
    const short fracM = altMeters - baseStep * stepM; // 0..99
    const short scrollPx = (fracM * pxPerStep + 50) / 100; // round-to-nearest
    const long displayKey = ((long)baseStep << 8) | (long)(scrollPx & 0xFF);

    if (cacheIndex >= 0 && m_lastDisplayKey[cacheIndex] == displayKey) {
        return;
    }
    if (cacheIndex >= 0) {
        m_lastDisplayKey[cacheIndex] = displayKey;
    }

    // Clear tape background only when we actually redraw.
    gfx.setColor(COLOR_COCKPIT_DARK_TRIM);
    gfx.fillSolidRect_aligned(tapeX0, tapeX1, tapeY0, tapeY1);
    const short tapeTop = (int)tapeY0;
    const short tapeBot = (int)tapeY1;

    // Increase tape border so labels don't clip as they enter/exit.
    // (Digits are 5px tall; we reserve a little more for aesthetics.)
    const short borderY = 6;
    short innerTop = tapeTop + borderY;
    short innerBot = tapeBot - borderY;
    if (innerBot <= innerTop) {
        return;
    }

    const short centerY = (innerTop + innerBot) / 2;
    const short yBase = centerY + scrollPx;

    // Draw ticks and labels. Labels are gross: 100m ticks, numbers every 200m.
    const uchar tickColor = COLOR_COCKPIT_LIGHT_TRIM;
    const uchar textColor = COLOR_LIGHT_GREEN;
    const ushort tickX0 = tapeX0 + 4;
    const ushort tickX1 = tapeX0 + 16;
    const short numXRight = tapeX1 - 4;

    // Enough steps to fill tape height.
    const short halfSteps = (innerBot - innerTop) / pxPerStep + 2;
    for (short k = -halfSteps; k <= halfSteps; ++k) {
        const short stepIdx = baseStep + k;
        if (stepIdx < 0) {
            continue;
        }
        const short y = yBase - k * pxPerStep;
        if (y < innerTop || y > innerBot) {
            continue;
        }

        gfx.setColor(tickColor);
        gfx.setLine((ushort)y);
        gfx.drawSpanSolid((ushort)tickX0, (ushort)tickX1);

        // Number label every 200m (even steps in 100m units).
        if ((stepIdx & 1) == 0) {
            const short valueM = stepIdx * stepM;
            const short labelTop = y - 2;
            // 3x5 font => label occupies [labelTop..labelTop+4].
            if (labelTop >= innerTop && (labelTop + 4) <= innerBot) {
                TinyFont3x5::drawNumberRightAligned(gfx, numXRight, labelTop,
                                                    valueM, textColor);
            }
        }
    }

    // Fixed center marker (current altitude reference).
    gfx.setColor(EGA_RED);
    gfx.setLine((ushort)centerY);
    gfx.drawSpanSolid((ushort)(tapeX0 + 2), (ushort)(tapeX1 - 2));
}
