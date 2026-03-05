#include "horizon.h"

#include "../3d/fixedarithmetics.h"
#include <assert.h>
#include "../misc/vscodequirks.h"
#include "../misc/utils.h"
#include "../misc/dda_stepper.h"
#include "../debug/debug.h"

namespace {

struct HorizonLine {
    // These need to be longs (fixed28_4_t).
    // The 'cc' term can reach magnitudes of ~750,000 (roughly 16 * 160 * 100 * 3 terms),
    // which overflows a 16-bit integer (32,767).
    // Scaling down to fit in 'short' would introduce visible jitter (~1 degree steps).
    fixed28_4_t ax;
    fixed28_4_t by;
    fixed28_4_t cc;
};

static void drawSolid(RenderGfx &gfx, uchar color, const Rectangle &window) {
    const ushort xLeft = window.x;
    const ushort xRight = (ushort)(window.x + window.width - 1);
    const ushort yTop = window.y;
    const ushort yBottom = (ushort)(window.y + window.height - 1);
    gfx.setColor(color);
    gfx.fillSolidRect_aligned(xLeft, xRight, yTop, yBottom);
}

static void drawHorizontalCase(RenderGfx &gfx, const HorizonLine &line,
                               short ye, fixed28_4_t v00, const Rectangle &window) {
    // ax==0 -> by*y + cc = 0
    short y_hz = 0;
    if (line.by.raw != 0) {
        y_hz = clampi_long(-line.cc.raw / line.by.raw, -1, ye);
    }

    const bool topIsSky = (v00.raw >= 0);

    const ushort wx = window.x;
    const ushort wr = (ushort)(window.x + window.width - 1);
    const ushort wy = window.y;

    // Paint both regions; if one has zero height, it becomes a no-op.
    // Use a fast full-width scanline fill rather than trapezoids.
    if (y_hz >= 0) {
        gfx.setColor(topIsSky ? SKY : GROUND);
        gfx.fillSolidRect_aligned(wx, wr, wy, (ushort)(wy + y_hz));
    }
    if (y_hz < ye) {
        gfx.setColor(topIsSky ? GROUND : SKY);
        gfx.fillSolidRect_aligned(wx, wr,
                                    (ushort)(wy + y_hz + 1), (ushort)(wy + ye));
    }

}

static void drawVerticalCase(RenderGfx &gfx, const HorizonLine &line,
                             short xe, short ye, fixed28_4_t v00, const Rectangle &window) {
    // by==0 -> ax*x + cc = 0
    short x_hz = (line.ax.raw != 0) ? clampi_long(-line.cc.raw / line.ax.raw, -1, xe) : 0;

    const bool leftIsSky = (v00.raw >= 0);
    const ushort wx = window.x;
    const ushort wy = window.y;
    const ushort wb = (ushort)(wy + ye);

    // Paint both regions. To preserve boundary ownership, treat x_hz as
    // belonging to the right region.
    if (x_hz > 0) {
        const ushort right = (ushort)(wx + x_hz - 1);
        gfx.setColor(leftIsSky ? SKY : GROUND);
        if (((wx & 7) == 0) && ((right & 7) == 7)) {
            gfx.fillSolidRect_aligned(wx, right, wy, wb);
        } else {
            gfx.fillTrapezoid(wx, right, wx, right, wy, wb);
        }
    }
    if (x_hz < xe) {
        // x_hz is clamped to [-1, xe]. If it's -1 (line left of screen),
        // the right-region fill should start at the viewport's left edge.
        const short xStart = clamps(x_hz, 0, xe);

        const ushort left = (ushort)(wx + (ushort)xStart);
        const ushort right = (ushort)(wx + xe);
        gfx.setColor(leftIsSky ? GROUND : SKY);
        if (((left & 7) == 0) && ((right & 7) == 7)) {
            gfx.fillSolidRect_aligned(left, right, wy, wb);
        } else {
            gfx.fillTrapezoid(left, right, left, right, wy, wb);
        }
    }
}

static void drawGeneralCase(RenderGfx &gfx, const HorizonLine &line,
                            short xe, short ye, short halfW,
                            fixed16_16_t stepFP,
                            uchar leftColor, uchar rightColor,
                            const Rectangle &window) {
    // General case: x(y) = -(by*y + cc) / ax
    // Rasterize directly per scanline using a 16.16 DDA stepper,
    // so the hot path is a single 32-bit add per step.
    assert(line.ax.raw != 0);
    assert(line.by.raw != 0);

    const ushort wx = window.x;
    const ushort wy = window.y;
    const ushort wr = (ushort)(wx + xe);

    const long axRaw = line.ax.raw;
    const long byRaw = line.by.raw;
    const long ccRaw = line.cc.raw;

    const long rowCenterXTerm = axRaw * (long)halfW;

    // y=0 intersection, exact (single division per draw).
    const short xAtY0 = (short)(-ccRaw / axRaw);

    // DDA step from precomputed 16.16 fixed-point value.
    DDAStep16 xStep;
    xStep.x.setParts(xAtY0, 0);
    xStep.step = stepFP;

    long rowCenterEval = rowCenterXTerm + ccRaw;

    gfx.setLine(wy);
    for (short y = 0; y <= ye; ++y) {
        const short x = xStep.xInt();

        if (x <= 0 || x > xe) {
            // Horizon is outside viewport horizontally on this row.
            // Pick color from the row center sign to avoid clamping inversions.
            const bool rowCenterIsSky = (rowCenterEval >= 0);
            gfx.setColor(rowCenterIsSky ? SKY : GROUND);
            gfx.drawSpanSolid(wx, wr);
        } else {
            // Boundary pixel belongs to the right side.
            gfx.setColor(rightColor);
            gfx.drawSpanSolid((ushort)(wx + (ushort)x), wr);

            // Left side excludes boundary.
            gfx.setColor(leftColor);
            gfx.drawSpanSolid(wx, (ushort)(wx + (ushort)(x - 1)));
        }

        if (y != ye) {
            xStep.stepOnce();
            rowCenterEval += byRaw;
            gfx.incLine();
        }
    }
}

} // namespace

Horizon::Horizon(short focalPx)
        : screenW(0), screenH(0), halfW(0), halfH(0), focal(0), focalSquared(0),
            lineAx(0), lineBy(0), lineCcFull(0),
            generalSlopeNum(0), generalSlopeDen(1), generalStepFP(0L),
            generalLeftColor(SKY), generalRightColor(GROUND),
            horizonCase(CASE_GENERAL),
            lineValid(false) {
    if (focalPx != 0) {
        setFocalLength(focalPx);
    }
}

void Horizon::setFocalLength(short focalPx) {
    assert(focalPx != 0);
    focal = focalPx;
    focalSquared = (long)focal * (long)focal;
}

void Horizon::prepare(const Observer &observer, ushort newScreenW,
                      ushort newScreenH) {
    // Cache screen-dependent constants. These change only when the viewport changes.
    if (newScreenW != screenW || newScreenH != screenH) {
        screenW = newScreenW;
        screenH = newScreenH;
        halfW = (ushort)(screenW >> 1);
        halfH = (ushort)(screenH >> 1);
    }

    // Focal lengths must be set for correct pitch -> horizon mapping.
    assert(focal != 0);

    // Ground plane normal in world space is (0, +1, 0).
    // Transform it into view space using the same rotation used for world vectors.
    // Use Matrix3x3HP (Q2.14) for high precision normals to avoid snapping at small angles.
    const Matrix3x3HP view = observer.getViewMatrixHP();

    // Matrix3x3HP is [row][col], elements are fixed2_14_t (short).
    const long nx = view.m[1][0];
    const long ny = view.m[1][1];
    const long nz = view.m[1][2];

    // Build a line equation in full-screen pixel coordinates using the
    // current pinhole projection.
    //
    // Using centered coordinates u = x - halfW and v = halfH - y:
    // ray dir ~ (u/fx, v/fy, 1). Horizon is where normal·dir == 0:
    //   nx*(u/fx) + ny*(v/fy) + nz = 0
    // => (nx*fy)*u + (ny*fx)*v + (nz*fx*fy) = 0
    // Substitute u,v back to x,y to obtain ax*x + by*y + cc = 0.
    const long f = (long)focal;
    lineAx.raw = nx * f;
    lineBy.raw = -(ny * f);
    // Reuse computed ax/by terms to avoid extra multiplies.
    // cc = -(ax*halfW) - (by*halfH) + nz*f*f  (note: by = -(ny*f))
    lineCcFull.raw =
        -(lineAx.raw * (long)halfW) -
        (lineBy.raw * (long)halfH) +
        (nz * focalSquared);

    // Cache frame-invariant orientation case.
    if (lineAx.raw == 0) {
        horizonCase = CASE_HORIZONTAL;
    } else if (lineBy.raw == 0) {
        horizonCase = CASE_VERTICAL;
    } else {
        horizonCase = CASE_GENERAL;
    }

    // General-case stepping and side colors are frame-invariant.
    if (lineAx.raw > 0) {
        generalSlopeNum = -lineBy.raw;
        generalSlopeDen = lineAx.raw;
        generalLeftColor = GROUND;
        generalRightColor = SKY;
    } else if (lineAx.raw < 0) {
        generalSlopeNum = lineBy.raw;
        generalSlopeDen = -lineAx.raw;
        generalLeftColor = SKY;
        generalRightColor = GROUND;
    } else {
        // Unused outside CASE_GENERAL, keep denominator valid.
        generalSlopeNum = 0;
        generalSlopeDen = 1;
        generalLeftColor = SKY;
        generalRightColor = GROUND;
    }

    // Precompute the 16.16 fixed-point DDA step once per frame.
    // drawGeneralCase() reuses this for every dirty-region redraw.
    generalStepFP = divToFixed16_16(generalSlopeNum, generalSlopeDen);

    lineValid = true;
}

void Horizon::draw(RenderGfx &gfx, const Rectangle &window) {
    const ushort w = window.width;
    const ushort h = window.height;
    assert(w > 0 && h > 0);
    assert(window.x + w <= gfx.getWidth() && window.y + h <= gfx.getHeight());
    // Dirty viewports are guaranteed to be aligned to EGA byte boundaries.
    // This allows solid fills to avoid per-byte edge masks.
    assert((window.x & 7) == 0);
    assert((w & 7) == 0);
    assert((((ushort)(window.x + w - 1)) & 7) == 7);

    const ushort xe = w - 1;
    const ushort ye = h - 1;
    const ushort windowHalfW = w >> 1;

    assert(lineValid);

    // IMPORTANT: When redrawing a sub-viewport (dirty rectangle), the horizon
    // orientation must match the full-screen horizon and be clipped to the
    // window. The horizon line is therefore computed in full-screen space and
    // then shifted so it can be evaluated using window-local coordinates.
    HorizonLine line;
    line.ax = lineAx;
    line.by = lineBy;

    // Convert full-screen line equation to window-local coordinates:
    // For a pixel (x, y) inside the window, its full-screen coordinate is
    // (X, Y) = (window.x + x, window.y + y).
    // Substitute: ax*X + by*Y + ccFull = ax*x + by*y + (ccFull + ax*wx + by*wy)
    line.cc.raw = lineCcFull.raw + line.ax.raw * (long)window.x +
                  line.by.raw * (long)window.y;

    // Corner evaluations can be done with 2 multiplies instead of 4.
    // v(x,y) = ax*x + by*y + cc.
    fixed28_4_t v00;
    v00.raw = line.cc.raw;
    fixed28_4_t dX;
    dX.raw = line.ax.raw * (long)xe;
    fixed28_4_t dY;
    dY.raw = line.by.raw * (long)ye;

    fixed28_4_t vW0;
    vW0.raw = v00.raw + dX.raw;
    fixed28_4_t v0H;
    v0H.raw = v00.raw + dY.raw;
    fixed28_4_t vWH;
    vWH.raw = v00.raw + dX.raw + dY.raw;

    const bool allSky = (v00.raw >= 0 && vW0.raw >= 0 && v0H.raw >= 0 && vWH.raw >= 0);
    const bool allGnd = (v00.raw < 0 && vW0.raw < 0 && v0H.raw < 0 && vWH.raw < 0);

    if (allSky) {
        drawSolid(gfx, SKY, window);
        return;
    }
    if (allGnd) {
        drawSolid(gfx, GROUND, window);
        return;
    }

    switch (horizonCase) {
    case CASE_HORIZONTAL:
        drawHorizontalCase(gfx, line, ye, v00, window);
        return;
    case CASE_VERTICAL:
        drawVerticalCase(gfx, line, xe, ye, v00, window);
        return;
    case CASE_GENERAL:
        drawGeneralCase(gfx, line, xe, ye, windowHalfW,
                        generalStepFP,
                        generalLeftColor, generalRightColor,
                        window);
        return;
    default:
        assert(false);
        return;
    }
}