#include "cockpit.h"

#include "../3d/rendercontext.h"
#include "../graphics/ega.h"
#include <assert.h>
#include "../misc/vscodequirks.h"

#define COLOR_COCKPIT_BG COLOR_DARK_GRAY
#define COLOR_COCKPIT_DARK_TRIM COLOR_BLACK
#define COLOR_COCKPIT_LIGHT_TRIM COLOR_LIGHT_GRAY

Cockpit::Cockpit(ushort cockpitHeightPx)
    : m_cockpitHeightPx(cockpitHeightPx), altimeter(cockpitHeightPx),
            speedometer(cockpitHeightPx), radar(cockpitHeightPx) {
    cockpitDrawn[0] = false;
    cockpitDrawn[1] = false;
}

void Cockpit::setHeightPx(ushort cockpitHeightPx) {
    if (m_cockpitHeightPx == cockpitHeightPx) {
        return;
    }
    m_cockpitHeightPx = cockpitHeightPx;
    altimeter.setHeightPx(cockpitHeightPx);
    speedometer.setHeightPx(cockpitHeightPx);
    radar.setHeightPx(cockpitHeightPx);
    invalidate();
}

void Cockpit::invalidate() {
    cockpitDrawn[0] = false;
    cockpitDrawn[1] = false;
    altimeter.invalidate();
    speedometer.invalidate();
    radar.invalidate();
}

void Cockpit::drawStatic(RenderGfx &gfx) {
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

    // Ensure byte-aligned drawable width for fast fills (8px per byte).
    const ushort usableW = (ushort)(screenW & (ushort)~7);
    if (usableW < 8) {
        return;
    }

    const ushort cockpitBottom = (ushort)(screenH - 1);

    // Scale legacy (640x350) cockpit layout constants to the current cockpit
    // height. Old cockpit height: 350 - 210 = 140.
    const ushort kLegacyCockpitH = 140;
    const ushort yOff0 = (ushort)(((unsigned long)cockpitH * 12UL) /
                                  (unsigned long)kLegacyCockpitH);
    const ushort yOff1 = (ushort)(((unsigned long)cockpitH * 52UL) /
                                  (unsigned long)kLegacyCockpitH);
    const ushort yOff2 = (ushort)(((unsigned long)cockpitH * 92UL) /
                                  (unsigned long)kLegacyCockpitH);

    // Base cockpit fill (aligned, full width).
    gfx.setColor(COLOR_COCKPIT_BG);
    gfx.fillSolidRect_aligned(0, (ushort)(usableW - 1), cockpitTop,
                              cockpitBottom);

    // Separator line between world view and cockpit.
    gfx.setColor(COLOR_COCKPIT_LIGHT_TRIM);
    gfx.setLine(cockpitTop);
    gfx.drawSpanSolid(0, (ushort)(screenW - 1));
    gfx.setColor(COLOR_COCKPIT_DARK_TRIM);
    gfx.setLine(cockpitTop + 1);
    gfx.drawSpanSolid(0, (ushort)(screenW - 1));

    // Simple instrument panels (use byte-aligned X to keep fills fast).
    const ushort y0 = (ushort)(cockpitTop + yOff0);
    const ushort y1 = (ushort)(cockpitTop + yOff1);
    const ushort y2 = (ushort)(cockpitTop + yOff2);

    // Legacy horizontal layout (640-wide): left 256px, middle 128px, right
    // 256px. Preserve the same 2:1:2 proportions, byte-aligned.
    ushort leftW = (ushort)((usableW * 2U) / 5U);
    ushort midW = (ushort)(usableW / 5U);
    leftW = (ushort)(leftW & (ushort)~7);
    midW = (ushort)(midW & (ushort)~7);
    if (leftW < 8)
        leftW = 8;
    if (midW < 8)
        midW = 8;
    if ((ushort)(leftW + midW) >= usableW) {
        // Degenerate: fall back to a single full-width block.
        leftW = usableW;
        midW = 0;
    }

    const ushort x0L = 0;
    const ushort x1L = (ushort)(leftW - 1);
    const ushort x0M = leftW;
    const ushort x1M = (ushort)(leftW + (midW ? (ushort)(midW - 1) : 0));
    const ushort x0R = (ushort)(leftW + midW);
    const ushort x1R = (ushort)(usableW - 1);

    if (y2 < cockpitBottom) {
        gfx.setColor(COLOR_BLUE);
        gfx.fillSolidRect_aligned(x0L, x1L, y0, y1);
        if (x0R < usableW) {
            gfx.fillSolidRect_aligned(x0R, x1R, y0, y1);
        }

        gfx.setColor(COLOR_GREEN);
        if (midW) {
            gfx.fillSolidRect_aligned(x0M, x1M, y0, y2);
        }
    }
}

void Cockpit::ensureDrawnForCurrentPage(RenderGfx &gfx) {
    const uchar page = gfx.getDrawPage();
    if (page > 1) {
        return;
    }

    if (cockpitDrawn[page]) {
        return;
    }
    drawStatic(gfx);
    cockpitDrawn[page] = true;
}

void Cockpit::render(const RenderContext &ctx, const Observer &observer,
                     const Scene &scene) {
    ensureDrawnForCurrentPage(ctx.gfx);
    altimeter.render(ctx, observer);
    speedometer.render(ctx);
    radar.render(ctx, observer, scene);
}
