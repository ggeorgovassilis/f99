#ifndef RADAR_H
#define RADAR_H

#include "../graphics/graphics.h"
#include "../scene/scene.h"
#include "../3d/observer.h"

struct RenderContext;

class Radar {
  public:
    explicit Radar(ushort cockpitHeightPx);
    void setHeightPx(ushort cockpitHeightPx);

    void render(const RenderContext &ctx, const Observer &observer,
                const Scene &scene);

    // Forces a radar redraw on the next render().
    void invalidate();

  private:
    angle_t getCorrectedYaw(const Observer &observer) const;
    bool observerDeltaMetricPx(const Observer &a, const Observer &b,
                               ushort radarSizePx, angle_t yawA,
                               fixed2_14_t syA, fixed2_14_t cyA) const;
    void renderToCurrentPage(const RenderContext &ctx, const Observer &observer,
                             const Scene &scene, ushort radarSizePx,
                             fixed2_14_t sy, fixed2_14_t cy) const;
    int getTextRadiusPx(ushort radarSizePx) const;

    ushort computeRadarSizePx(ushort screenW) const;

    void drawBackground(RenderGfx &gfx, ushort baseX, ushort baseY,
              ushort radarSizePx) const;
    void drawCenter(RenderGfx &gfx, ushort baseX, ushort baseY,
            ushort radarSizePx) const;
    void drawCardinalDirections(RenderGfx &gfx, ushort baseX, ushort baseY,
          ushort radarSizePx, fixed2_14_t sy,
          fixed2_14_t cy) const;
    void drawObjects(RenderGfx &gfx, const Scene &scene,
                     const Observer &observer, ushort baseX, ushort baseY,
           ushort radarSizePx, fixed2_14_t sy,
           fixed2_14_t cy) const;

    bool m_hasLastObserver[2];
    Observer m_lastObserver[2];
    ushort m_cockpitHeightPx;
    uchar m_redrawFrameCounter[2];

    enum {
      RADAR_MAX_SIZE_PX = 128,
      RADAR_MIN_SIZE_PX = 64,
        // World units radius covering the radar view from center to edge.
        // E.g. 512 radius fit in 32 pixels.
        RADAR_RANGE = 1800
    };
};

#endif
