#ifndef COCKPIT_H
#define COCKPIT_H

#include "altimeter.h"
#include "radar.h"
#include "speedometer.h"

struct RenderContext;

class Cockpit {
  public:
    explicit Cockpit(ushort cockpitHeightPx);

    void setHeightPx(ushort cockpitHeightPx);

    // Renders the cockpit overlay.
    // This includes static cockpit elements (cached per page) and dynamic
    // elements like the radar.
    void render(const RenderContext &ctx, const Observer &observer,
                const Scene &scene);

    // Invalidates cached per-page drawing (e.g. after resolution/viewport
    // changes).
    void invalidate();

  private:
    void ensureDrawnForCurrentPage(RenderGfx &gfx);
    void drawStatic(RenderGfx &gfx);

    bool cockpitDrawn[2];
    ushort m_cockpitHeightPx;
    Altimeter altimeter;
    Speedometer speedometer;
    Radar radar;
};

#endif
