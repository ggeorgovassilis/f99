#ifndef DIRTYREGIONS_H
#define DIRTYREGIONS_H

#include "../misc/f99types.h"
#include "../misc/rectangle.h"
#include <assert.h>
#include "../misc/vscodequirks.h"

class DirtyRegions {
public:
    static const int MAX_REGIONS = 100;

    DirtyRegions() : screenWidthPx(0), screenHeightPx(0), count(0) {}

    DirtyRegions(ushort widthPx, ushort heightPx)
        : screenWidthPx(widthPx), screenHeightPx(heightPx), count(0) {
        assert(screenWidthPx > 0);
        assert(screenHeightPx > 0);
        // EGA/planar packing uses 8 pixels per byte; snapping logic assumes
        // width is a multiple of 8.
        assert((screenWidthPx & 7) == 0);
    }

    void setScreenSize(ushort widthPx, ushort heightPx) {
        assert(widthPx > 0);
        assert(heightPx > 0);
        assert((widthPx & 7) == 0);
        screenWidthPx = widthPx;
        screenHeightPx = heightPx;
    }

    ushort getScreenWidthPx() const { return screenWidthPx; }
    ushort getScreenHeightPx() const { return screenHeightPx; }

    void clear() {
        count = 0;
    }

    void add(ushort x, ushort y, ushort width, ushort height) {
        // Convention: half-open rectangle [x, x+width) x [y, y+height).
        assert(screenWidthPx > 0);
        assert(screenHeightPx > 0);
        assert(width > 0);
        assert(height > 0);
        assert(x < screenWidthPx);
        assert(y < screenHeightPx);
        assert((unsigned int)x + (unsigned int)width <=
               (unsigned int)screenWidthPx);
        assert((unsigned int)y + (unsigned int)height <=
               (unsigned int)screenHeightPx);

        // Snap X to the 8-pixel grid (EGA byte boundaries) without shrinking:
        // x' <= x and (x'+w') >= (x+w)
        const ushort xSnapped = (ushort)(x & (ushort)~7);
        const unsigned int xEnd = (unsigned int)x + (unsigned int)width;
        const unsigned int xEndSnapped = (xEnd + 7u) & ~7u;
        const ushort widthSnapped =
            (ushort)(xEndSnapped - (unsigned int)xSnapped);
        assert((xSnapped & 7) == 0);
        assert((widthSnapped & 7) == 0);
        assert((unsigned int)xSnapped + (unsigned int)widthSnapped <=
               (unsigned int)screenWidthPx);

        Rectangle r;
        r.x = xSnapped;
        r.y = y;
        r.width = widthSnapped;
        r.height = height;

        coalesceAndAdd(r);
    }

    int getCount() const { return count; }
    const Rectangle* getRegions() const { return regions; }

private:
    static ushort minU(ushort a, ushort b) { return (a < b) ? a : b; }
    static ushort maxU(ushort a, ushort b) { return (a > b) ? a : b; }
    static unsigned int maxUI(unsigned int a, unsigned int b) {
        return (a > b) ? a : b;
    }

    // Returns true if rectangles overlap or touch (edge/corner).
    static bool overlapsOrTouches(const Rectangle &a, const Rectangle &b) {
        const unsigned int ax2 = (unsigned int)a.x + (unsigned int)a.width;
        const unsigned int ay2 = (unsigned int)a.y + (unsigned int)a.height;
        const unsigned int bx2 = (unsigned int)b.x + (unsigned int)b.width;
        const unsigned int by2 = (unsigned int)b.y + (unsigned int)b.height;
        return ((unsigned int)a.x <= bx2 && ax2 >= (unsigned int)b.x &&
            (unsigned int)a.y <= by2 && ay2 >= (unsigned int)b.y);
    }

    void coalesceAndAdd(const Rectangle &in) {
        Rectangle r = in;

        // Coalesce with any existing regions that overlap/touch.
        int i = 0;
        while (i < count) {
            if (overlapsOrTouches(r, regions[i])) {
                const unsigned int rx2 =
                    (unsigned int)r.x + (unsigned int)r.width;
                const unsigned int ry2 =
                    (unsigned int)r.y + (unsigned int)r.height;
                const unsigned int ix2 =
                    (unsigned int)regions[i].x + (unsigned int)regions[i].width;
                const unsigned int iy2 =
                    (unsigned int)regions[i].y + (unsigned int)regions[i].height;

                const ushort nx1 = minU(r.x, regions[i].x);
                const ushort ny1 = minU(r.y, regions[i].y);
                const unsigned int nx2 = maxUI(rx2, ix2);
                const unsigned int ny2 = maxUI(ry2, iy2);

                r.x = nx1;
                r.y = ny1;
                r.width = (ushort)(nx2 - (unsigned int)nx1);
                r.height = (ushort)(ny2 - (unsigned int)ny1);

                // Remove regions[i] by swapping with last.
                count--;
                regions[i] = regions[count];
                continue;
            }
            i++;
        }

        if (count < MAX_REGIONS) {
            regions[count++] = r;
            return;
        }

        // Fallback: avoid dropping regions (would leave stale pixels).
        // Merge into first region.
        const unsigned int r0x2 =
            (unsigned int)regions[0].x + (unsigned int)regions[0].width;
        const unsigned int r0y2 =
            (unsigned int)regions[0].y + (unsigned int)regions[0].height;
        const unsigned int rx2 = (unsigned int)r.x + (unsigned int)r.width;
        const unsigned int ry2 = (unsigned int)r.y + (unsigned int)r.height;

        const ushort nx1 = minU(regions[0].x, r.x);
        const ushort ny1 = minU(regions[0].y, r.y);
        const unsigned int nx2 = maxUI(r0x2, rx2);
        const unsigned int ny2 = maxUI(r0y2, ry2);

        regions[0].x = nx1;
        regions[0].y = ny1;
        regions[0].width = (ushort)(nx2 - (unsigned int)nx1);
        regions[0].height = (ushort)(ny2 - (unsigned int)ny1);
    }

    ushort screenWidthPx;
    ushort screenHeightPx;
    int count;
    Rectangle regions[MAX_REGIONS];
};

#endif
