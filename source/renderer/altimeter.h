#ifndef ALTIMETER_H
#define ALTIMETER_H

#include "../3d/observer.h"

struct RenderContext;

class Altimeter {
  public:
    explicit Altimeter(ushort cockpitHeightPx);

    void setHeightPx(ushort cockpitHeightPx);

    // Forces re-render on next call (e.g. after cockpit was redrawn).
    void invalidate();

    // Renders the cockpit altimeter (dynamic each frame).
    void render(const RenderContext &ctx, const Observer &observer);

  private:
    ushort m_cockpitHeightPx;

    // Cached last *displayed* state for each draw page (double-buffered).
    // We only repaint when the pixels would change (or the first time we
    // render on that page).
    long m_lastDisplayKey[2];
};

#endif
