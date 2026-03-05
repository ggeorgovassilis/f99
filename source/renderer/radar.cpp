#include "radar.h"

#include "../3d/rendercontext.h"
#include "../graphics/ega.h"
#include "../3d/fixedarithmetics.h"
#include "../debug/debug.h"

#include "tinyfont3x5.h"

#define RADAR_BACKGROUND_COLOR EGA_DARK_GRAY
#define RADAR_CHAR_COLOR COLOR_LIGHT_GREEN

// Draw the radar only when the observer changed enough.
// Redraw decision is computed by comparing quantized (pixel) changes.

// Scale for the 3x5 radar font.
// Smaller keeps N/W/S/E readable on low-res modes.
static void drawRadarChar(RenderGfx &gfx, int cx, int cy, int charIndex) {
    // charIndex: 0=N, 1=W, 2=S, 3=E
    const uchar *bitmap = &TINYFONT3X5_CARDINALS[charIndex * 5];
    TinyFont3x5::drawGlyphCentered(gfx, cx, cy, bitmap,
                                   (uchar)RADAR_CHAR_COLOR);
}

// Calculate scale factor to map RADAR_RANGE world units to RADAR_WIDTH/2
// pixels. Scale = (RADAR_WIDTH / 2) / RADAR_RANGE In Fixed 12.4: Scale = ((32
// << 4) << 4) / RADAR_RANGE  (Result in Q12.4 with extra shift for precision
// potentially) Let's stick to simple Q12.4 Scale * Range = 32 Scale =
// INT_TO_FIXED(32) / RADAR_RANGE If Range is large (2048), scale is small
// < 1.0. 32 / 2048 = 1/64 = 0.015625. In Q12.4 (x16) -> 0.25 (which is 0 due to
// int math if not careful). We need higher precision scale or scale the
// coordinates first. Let's use coordinate scaling: pixel = (coord * 32) /
// RADAR_RANGE
// NOTE: use Q28.4 to support ranges > 2047 without overflow.
static const fixed28_4_t RADAR_RANGE_FIXED =
    fixed28_4_t(4000L, (uchar)0);

enum {
    RADAR_REDRAW_PERIOD_FRAMES = 3,
    RADAR_REDRAW_MOVE_THRESHOLD_PX = 2,
    RADAR_REDRAW_LABEL_THRESHOLD_PX = 1,
    RADAR_REDRAW_FORCE_YAW_DELTA = ANGLE_90
};

static inline angle_t absAngleDelta(angle_t a, angle_t b) {
    long d = (a >= b) ? (long)(a - b) : (long)(b - a);
    if (d > (long)ANGLE_180) {
        d = (long)ANGLE_TURN - d;
    }
    return (angle_t)d;
}

static inline long divBy2TowardZero(long v) {
    if (v >= 0) {
        return v >> 1;
    }
    return -((-v) >> 1);
}

Radar::Radar(ushort cockpitHeightPx)
    : m_cockpitHeightPx(cockpitHeightPx) {
    m_hasLastObserver[0] = false;
    m_hasLastObserver[1] = false;
    m_redrawFrameCounter[0] = 0;
    m_redrawFrameCounter[1] = 0;
}

void Radar::setHeightPx(ushort cockpitHeightPx) {
    if (m_cockpitHeightPx == cockpitHeightPx) {
        return;
    }
    m_cockpitHeightPx = cockpitHeightPx;
    invalidate();
}

void Radar::invalidate() {
    m_hasLastObserver[0] = false;
    m_hasLastObserver[1] = false;
    m_redrawFrameCounter[0] = 0;
    m_redrawFrameCounter[1] = 0;
}

ushort Radar::computeRadarSizePx(ushort screenW) const {
    // Radar is drawn as a square in the bottom-right of the cockpit.
    // Keep it byte-aligned for fast clears: size must be multiple of 8.
    ushort size = m_cockpitHeightPx;
    if (size > (ushort)RADAR_MAX_SIZE_PX) {
        size = (ushort)RADAR_MAX_SIZE_PX;
    }
    if (size > screenW) {
        size = screenW;
    }
    // Round down to 8px multiple (byte alignment).
    size = (ushort)(size & (ushort)~7);
    if (size < (ushort)RADAR_MIN_SIZE_PX) {
        return 0;
    }
    return size;
}

int Radar::getTextRadiusPx(ushort radarSizePx) const {
    const int glyphHalfH = 5 / 2;
    return (int)radarSizePx / 2 - (2 + glyphHalfH);
}

bool Radar::observerDeltaMetricPx(const Observer &a, const Observer &b,
                                  ushort radarSizePx, angle_t yawA,
                                  fixed2_14_t syA, fixed2_14_t cyA) const {
    // Decide redraw based on whether a change would affect any output pixels.
    // This avoids oscillation from comparing an arbitrary summed metric.

    // 1) Translation: if observer moved enough to shift blips by >= 1px.
    const Vector3L pa = a.getPosition();
    const Vector3L pb = b.getPosition();

    const long dxFixed = (long)(pa.x - pb.x);
    const long dzFixed = (long)(pa.z - pb.z);

    const long absDx = iabs_long(dxFixed);
    const long absDz = iabs_long(dzFixed);

    const long maxAbs = (absDx > absDz) ? absDx : absDz;
    const long minAbs = (absDx > absDz) ? absDz : absDx;

    // Approximate magnitude conservatively: max + min/2.
    const long moveFixed = maxAbs + (minAbs >> 1);
    const long halfSize = (long)radarSizePx / 2L;
    const long movePx = divRoundNearest(moveFixed * halfSize,
                                        (long)RADAR_RANGE_FIXED);
    if (movePx > (long)RADAR_REDRAW_MOVE_THRESHOLD_PX) {
        return true;
    }

    // 2) Yaw: if cardinal direction labels would move by >= 1px.
    // Compare quantized pixel offsets using the same math as drawCardinalDirections.
    const angle_t yawB = getCorrectedYaw(b);
    if (yawA == yawB) {
        return false;
    }

    const int textRadius = getTextRadiusPx(radarSizePx);
    const fixed2_14_t syB = fixedSinHigh(yawB);
    const fixed2_14_t cyB = fixedCosHigh(yawB);

    for (int i = 0; i < 4; ++i) {
        fixed2_14_t saA;
        fixed2_14_t caA;
        fixed2_14_t saB;
        fixed2_14_t caB;

        switch (i) {
            case 0: // N: rel = -yaw
                saA = -syA;
                caA = cyA;
                saB = -syB;
                caB = cyB;
                break;
            case 1: // W: rel = 90 - yaw
                saA = cyA;
                caA = syA;
                saB = cyB;
                caB = syB;
                break;
            case 2: // S: rel = 180 - yaw
                saA = syA;
                caA = -cyA;
                saB = syB;
                caB = -cyB;
                break;
            default: // E: rel = 270 - yaw
                saA = -cyA;
                caA = -syA;
                saB = -cyB;
                caB = -syB;
                break;
        }

        const int pxA = -(int)(((long)saA * (long)textRadius) >> 14);
        const int pyA = -(int)(((long)caA * (long)textRadius) >> 14);
        const int pxB = -(int)(((long)saB * (long)textRadius) >> 14);
        const int pyB = -(int)(((long)caB * (long)textRadius) >> 14);

        const int dxPx = pxA - pxB;
        const int dyPx = pyA - pyB;
        const int absDxPx = (dxPx < 0) ? -dxPx : dxPx;
        const int absDyPx = (dyPx < 0) ? -dyPx : dyPx;
        if (absDxPx >= RADAR_REDRAW_LABEL_THRESHOLD_PX ||
            absDyPx >= RADAR_REDRAW_LABEL_THRESHOLD_PX) {
            return true;
        }
    }

    return false;
}

void Radar::renderToCurrentPage(const RenderContext &ctx,
                                const Observer &observer,
                                const Scene &scene,
                                ushort radarSizePx, fixed2_14_t sy,
                                fixed2_14_t cy) const {
    RenderGfx &gfx = ctx.gfx;
    const ushort baseX = (ushort)(ctx.gfx.getWidth() - radarSizePx);
    const ushort baseY = (ushort)(ctx.gfx.getHeight() - radarSizePx);

    drawBackground(gfx, baseX, baseY, radarSizePx);
    drawCenter(gfx, baseX, baseY, radarSizePx);
    drawCardinalDirections(gfx, baseX, baseY, radarSizePx, sy, cy);
    drawObjects(gfx, scene, observer, baseX, baseY, radarSizePx, sy, cy);
}

angle_t Radar::getCorrectedYaw(const Observer &observer) const {
    angle_t yaw = observer.getYaw();

    // Correct for inverted flight (Pitch between 90 and 270 degrees)
    // If the plane is upside down, the physical heading is reversed relative to
    // Yaw.
    const angle_t pitch = observer.getPitch();
    if (pitch > ANGLE_90 && pitch < ANGLE_270) {
        yaw += ANGLE_180;
    }
    return yaw;
}

void Radar::drawBackground(RenderGfx &gfx, ushort baseX, ushort baseY,
                           ushort radarSizePx) const {
    gfx.setColor(RADAR_BACKGROUND_COLOR);
    // Fast clear: xLeft/xRight are byte-aligned by construction.
    gfx.fillSolidRect_aligned(baseX, (ushort)(baseX + radarSizePx - 1), baseY,
                              (ushort)(baseY + radarSizePx - 1));
}

void Radar::drawCenter(RenderGfx &gfx, ushort baseX, ushort baseY,
                       ushort radarSizePx) const {
    gfx.setColor(EGA_WHITE);
    gfx.setLine(baseY + radarSizePx / 2);
    const ushort cx = baseX + radarSizePx / 2;
    gfx.drawSpanSolid(cx, cx);
}

void Radar::drawCardinalDirections(RenderGfx &gfx, ushort baseX, ushort baseY,
                                   ushort radarSizePx, fixed2_14_t sy,
                                   fixed2_14_t cy) const {
    // Draw Cardinal Directions (N, W, S, E)
    // Radius for text: keep the scaled glyphs inside the box.
    const int textRadius = getTextRadiusPx(radarSizePx);

    for (int i = 0; i < 4; i++) {
        fixed2_14_t sa;
        fixed2_14_t ca;
        switch (i) {
            case 0: // N: rel = -yaw
                sa = -sy;
                ca = cy;
                break;
            case 1: // W: rel = 90 - yaw
                sa = cy;
                ca = sy;
                break;
            case 2: // S: rel = 180 - yaw
                sa = sy;
                ca = -cy;
                break;
            default: // E: rel = 270 - yaw
                sa = -cy;
                ca = -sy;
                break;
        }

        const int px = -(int)(((long)sa * (long)textRadius) >> 14);
        const int py = -(int)(((long)ca * (long)textRadius) >> 14);

        drawRadarChar(gfx, baseX + radarSizePx / 2 + px,
                      baseY + radarSizePx / 2 + py, i);
    }
}

void Radar::drawObjects(RenderGfx &gfx, const Scene &scene,
                        const Observer &observer, ushort baseX, ushort baseY,
                        ushort radarSizePx, fixed2_14_t sy,
                        fixed2_14_t cy) const {
    const Vector3L obsPos = observer.getPosition();

    // We use long for range checks to avoid overflow if RADAR_RANGE is large
    const long rangeLimit = (long)RADAR_RANGE_FIXED;
    const short rangeDivisor = (short)(rangeLimit >> 1);

    ushort lastLineY = 0xFFFF;
    for (int i = 0; i < scene.getNumObjects(); ++i) {
        const Object3D &obj = *scene.getObject(i);

        if (!obj.hasType(OBJ_RADAR_VISIBLE))
            continue;

        // Calculate relative position (dx, dz)
        const long dxLong = (long)(obj.position.x - obsPos.x);
        const long dzLong = (long)(obj.position.z - obsPos.z);

        // Gross range check (simple box)
        if (dxLong > rangeLimit || dxLong < -rangeLimit)
            continue;
        if (dzLong > rangeLimit || dzLong < -rangeLimit)
            continue;

        const fixed28_4_t dx(dxLong);
        const fixed28_4_t dz(dzLong);

        // Rotate by -yaw to align with ship heading (ship is local forward +Z)
        // x' = x*cos(yaw) + z*sin(yaw)
        // z' = -x*sin(yaw) + z*cos(yaw)
        // Important: do the accumulate in 32-bit. For far objects, the sum of
        // two Q12.4 terms can exceed 16-bit range and wrap, making some blips
        // appear to rotate the wrong way.
        const long rxLong = (((long)dx.raw32() * (long)cy.raw16()) +
                         ((long)dz.raw32() * (long)sy.raw16())) >> 14;
        const long rzLong = (((-(long)dx.raw32()) * (long)sy.raw16()) +
                         ((long)dz.raw32() * (long)cy.raw16())) >> 14;

        // Map to screen pixels:
        // pixel = (coord * (RADAR_WIDTH/2)) / RADAR_RANGE
        const long pxVal = rxLong * ((long)radarSizePx / 2L);
        const long pyVal = rzLong * ((long)radarSizePx / 2L);

        int px = (int)div32_16(divBy2TowardZero(pxVal), rangeDivisor);
        int py =
            -(int)div32_16(divBy2TowardZero(pyVal), rangeDivisor); // -Y because screen Y is down

        // Offset to center
        px += (int)radarSizePx / 2;
        py += (int)radarSizePx / 2;

        if (px >= 0 && px < (int)radarSizePx && py >= 0 &&
            py < (int)radarSizePx) {
            uchar color = EGA_WHITE;
            if (obj.hasType(OBJ_ENEMY)) {
                color = EGA_LIGHT_RED;
            } else if (obj.hasType(OBJ_VESSEL)) {
                color = EGA_LIGHT_CYAN;
            } else if (obj.hasType(OBJ_LANDMARK)) {
                color = EGA_YELLOW;
            }

            gfx.setColor(color);
            const ushort lineY = (ushort)(baseY + (ushort)py);
            if (lineY != lastLineY) {
                gfx.setLine(lineY);
                lastLineY = lineY;
            }
            gfx.drawSpanSolid(baseX + px, baseX + px);
        }
    }
}

void Radar::render(const RenderContext &ctx, const Observer &observer,
                   const Scene &scene) {
    const ushort screenW = ctx.gfx.getWidth();
    const ushort screenH = ctx.gfx.getHeight();

    const ushort radarSizePx = computeRadarSizePx(screenW);
    if (radarSizePx == 0) { // happens only in unit tests, fast exit.
        return;
    }

    const uchar page = ctx.gfx.getDrawPage();
    assert(page<2);

    const angle_t yaw = getCorrectedYaw(observer);
    const fixed2_14_t sy = fixedSinHigh(yaw);
    const fixed2_14_t cy = fixedCosHigh(yaw);

    bool shouldRedraw = !m_hasLastObserver[page];
    bool forceImmediateRedraw = false;
    if (!shouldRedraw) {
        const angle_t prevYaw = getCorrectedYaw(m_lastObserver[page]);
        forceImmediateRedraw =
            absAngleDelta(yaw, prevYaw) >= (angle_t)RADAR_REDRAW_FORCE_YAW_DELTA;

        shouldRedraw = observerDeltaMetricPx(observer, m_lastObserver[page],
                                             radarSizePx, yaw, sy, cy);
    }

    if (!shouldRedraw) {
        return;
    }

    if (!forceImmediateRedraw && m_hasLastObserver[page]) {
        ++m_redrawFrameCounter[page];
        if (m_redrawFrameCounter[page] <
            (uchar)RADAR_REDRAW_PERIOD_FRAMES) {
            return;
        }
    }

    m_redrawFrameCounter[page] = 0;

    // Keep both pages synchronized to avoid visible oscillation when
    // double-buffering flips between pages.
    const uchar prevDrawPage = ctx.gfx.getDrawPage();
    for (uchar p = 0; p < 2; ++p) {
        ctx.gfx.setDrawPage(p);
        renderToCurrentPage(ctx, observer, scene, radarSizePx, sy, cy);
        m_lastObserver[p] = observer;
        m_hasLastObserver[p] = true;
        m_redrawFrameCounter[p] = 0;
    }
    ctx.gfx.setDrawPage(prevDrawPage);
}
