#ifndef SPEEDOMETER_H
#define SPEEDOMETER_H

#include "../3d/fixedarithmetics.h"

struct RenderContext;

// Horizontal placement of the speedometer bar, in pixels from the left edge.
// Override at compile-time (e.g. add -DSPEEDOMETER_X_OFFSET_PX=64).
#ifndef SPEEDOMETER_X_OFFSET_PX
#define SPEEDOMETER_X_OFFSET_PX 48
#endif

// Width of the speedometer bar, in pixels.
// Must be a multiple of 8 (byte-aligned fills) and wide enough to leave
// an 8px border on each side and still have a non-empty fill area.
// Override at compile-time (e.g. add -DSPEEDOMETER_W_PX=40).
#ifndef SPEEDOMETER_W_PX
#define SPEEDOMETER_W_PX 24
#endif

#if ((SPEEDOMETER_W_PX % 8) != 0)
#error SPEEDOMETER_W_PX must be a multiple of 8.
#endif

#if (SPEEDOMETER_W_PX < 24)
#error SPEEDOMETER_W_PX must be >= 24.
#endif

class Speedometer {
  public:
    explicit Speedometer(ushort cockpitHeightPx);

    void setHeightPx(ushort cockpitHeightPx);

    // Forces re-render on next call (e.g. after cockpit was redrawn).
    void invalidate();

    // Renders the cockpit speedometer (dynamic; cached per draw page).
    void render(const RenderContext &ctx);

  private:
    ushort m_cockpitHeightPx;

    // Cached last *displayed* state for each draw page (double-buffered).
    // We only repaint when the pixels would change (or the first time we
    // render on that page).
    long m_lastDisplayKey[2];
};

#endif
