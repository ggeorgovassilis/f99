#include "speedometer.h"

#include "../3d/rendercontext.h"

#include "../graphics/ega.h"
#include <assert.h>
#include "../misc/vscodequirks.h"

#define COLOR_COCKPIT_DARK_TRIM COLOR_BLACK
#define COLOR_COCKPIT_LIGHT_TRIM COLOR_LIGHT_GRAY

Speedometer::Speedometer(ushort cockpitHeightPx)
    : m_cockpitHeightPx(cockpitHeightPx) {
    invalidate();
}

void Speedometer::setHeightPx(ushort cockpitHeightPx) {
    m_cockpitHeightPx = cockpitHeightPx;
    invalidate();
}

void Speedometer::invalidate() {
    m_lastDisplayKey[0] = -1;
    m_lastDisplayKey[1] = -1;
}

void Speedometer::render(const RenderContext &ctx) {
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

    // Bar rectangle positioned relative to left screen edge.
    const ushort barW = (ushort)SPEEDOMETER_W_PX;
    if (barW > usableW) {
        return;
    }

    ushort barX0 = (ushort)SPEEDOMETER_X_OFFSET_PX;
    // Keep it byte-aligned for fast fills.
    barX0 = (ushort)(barX0 & (ushort)~7);
    if (barX0 > (ushort)(usableW - barW)) {
        barX0 = (ushort)(usableW - barW);
        barX0 = (ushort)(barX0 & (ushort)~7);
    }
    const ushort barX1 = (ushort)(barX0 + barW - 1);

    // Use (almost) the full cockpit height for the bar.
    ushort barY0 = (ushort)(cockpitTop + 2);
    ushort barY1 = (ushort)(screenH - 2);
    if (barY1 <= barY0) {
        return;
    }

    const int barTop = (int)barY0;
    const int barBot = (int)barY1;

    // Inner area leaves room for a border.
    const int border = 2;
    const int innerTop = barTop + border;
    const int innerBot = barBot - border;
    if (innerBot <= innerTop) {
        return;
    }

    const int innerH = innerBot - innerTop + 1;

    // Map current speed to a filled pixel height.
    // FlightModel uses MAX_SPEED = 4.0 (Q12.4).
    static const fixed12_4_t MAX_SPEED = INT_TO_FIXED(4);

    fixed12_4_t speed = ctx.observerSpeed;
        if (speed < 0)
		speed = fixed12_4_t((short)0);
    if (speed > MAX_SPEED)
        speed = MAX_SPEED;

    int fillPx = 0;
	if (MAX_SPEED.raw16() > 0) {
		fillPx = (int)(((long)speed.raw16() * (long)innerH +
					   ((long)MAX_SPEED.raw16() / 2L)) /
					  (long)MAX_SPEED.raw16());
    }
    if (fillPx < 0)
        fillPx = 0;
    if (fillPx > innerH)
        fillPx = innerH;

    // Cache per draw page because we render into a double-buffered screen.
    const uchar page = gfx.getDrawPage();
    const int cacheIndex = (page < 2) ? (int)page : -1;

    // Pixel-level cache key: bar fill in pixels.
    const long displayKey = (long)fillPx;

    if (cacheIndex >= 0 && m_lastDisplayKey[cacheIndex] == displayKey) {
        return;
    }
    if (cacheIndex >= 0) {
        m_lastDisplayKey[cacheIndex] = displayKey;
    }

    // Clear bar background only when we actually redraw.
    gfx.setColor(COLOR_COCKPIT_DARK_TRIM);
    gfx.fillSolidRect_aligned(barX0, barX1, barY0, barY1);

    // Border.
    gfx.setColor(COLOR_COCKPIT_LIGHT_TRIM);
    gfx.setLine(barY0);
    gfx.drawSpanSolid(barX0, barX1);
    gfx.setLine(barY1);
    gfx.drawSpanSolid(barX0, barX1);

    gfx.setColor(COLOR_COCKPIT_LIGHT_TRIM);
    for (ushort y = (ushort)(barY0 + 1); y < barY1; ++y) {
        gfx.setLine(y);
        gfx.drawSpanSolid(barX0, (ushort)(barX0 + 7));
        gfx.drawSpanSolid((ushort)(barX1 - 7), barX1);
    }

    // Filled portion grows upward from bottom.
    if (fillPx > 0) {
        const int fillY1 = innerBot;
        const int fillY0 = innerBot - fillPx + 1;

        gfx.setColor(COLOR_LIGHT_GREEN);
        gfx.fillSolidRect_aligned((ushort)(barX0 + 8), (ushort)(barX1 - 8),
                                  (ushort)fillY0, (ushort)fillY1);
    }
}
