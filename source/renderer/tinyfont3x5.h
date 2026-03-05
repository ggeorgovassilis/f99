#ifndef TINYFONT3X5_H
#define TINYFONT3X5_H

#include <assert.h>
#include "../misc/vscodequirks.h"
#include "../graphics/graphics.h"

// Tiny 3x5 bitmap font renderer.
// - Glyph is 5 rows, bits 0-2 used per row.
// - Draws using spans for speed.
// - Header-only to keep call overhead low on Watcom.
// Digits 0-9, 5 rows each.
// Internal linkage so including this header in multiple translation units is OK.
static const uchar TINYFONT3X5_DIGITS[10 * 5] = {
    // 0
    0x7, 0x5, 0x5, 0x5, 0x7,
    // 1
    0x2, 0x6, 0x2, 0x2, 0x7,
    // 2
    0x7, 0x1, 0x7, 0x4, 0x7,
    // 3
    0x7, 0x1, 0x7, 0x1, 0x7,
    // 4
    0x5, 0x5, 0x7, 0x1, 0x1,
    // 5
    0x7, 0x4, 0x7, 0x1, 0x7,
    // 6
    0x7, 0x4, 0x7, 0x5, 0x7,
    // 7
    0x7, 0x1, 0x1, 0x1, 0x1,
    // 8
    0x7, 0x5, 0x7, 0x5, 0x7,
    // 9
    0x7, 0x5, 0x7, 0x1, 0x7};

// N, W, S, E (existing radar glyphs), 5 rows each.
static const uchar TINYFONT3X5_CARDINALS[4 * 5] = {
    0x5, 0x7, 0x5, 0x5, 0x5,
    0x5, 0x5, 0x5, 0x7, 0x5,
    0x3, 0x4, 0x2, 0x1, 0x6,
    0x7, 0x4, 0x7, 0x4, 0x7};

struct TinyFont3x5 {

    enum {
        CACHE_PAGE = 2,
        CACHE_GLYPH_W = 8,
        CACHE_GLYPH_H = 5,
        CACHE_DIGIT_COUNT = 10,
        CACHE_CARDINAL_COUNT = 4,
        CACHE_GLYPH_COUNT = CACHE_DIGIT_COUNT + CACHE_CARDINAL_COUNT,
        CACHE_BASE_X = 0,
        CACHE_BASE_Y = 0
    };

    static int glyphSlotForRows(const uchar *rows5) {
        assert(rows5 != 0);

        for (int i = 0; i < CACHE_DIGIT_COUNT; ++i) {
            if (rows5 == &TINYFONT3X5_DIGITS[i * 5]) {
                return i;
            }
        }

        for (int i = 0; i < CACHE_CARDINAL_COUNT; ++i) {
            if (rows5 == &TINYFONT3X5_CARDINALS[i * 5]) {
                return CACHE_DIGIT_COUNT + i;
            }
        }

        assert(false);
        return 0;
    }

    static void rasterGlyphGreen(RenderGfx &gfx, int x0, int y0,
                                        const uchar *rows5) {
        assert(rows5 != 0);

        gfx.setColor(EGA_GREEN);
        for (int row = 0; row < 5; ++row) {
            const uchar bits = (uchar)(rows5[row] & 0x7);
            if (bits == 0) {
                continue;
            }

            const int y = y0 + row;
            gfx.setLine((ushort)y);

            int col = 0;
            while (col < 3) {
                if ((bits & (1u << (2 - col))) == 0) {
                    ++col;
                    continue;
                }

                int runStart = col;
                int runEnd = col;
                while (runEnd + 1 < 3 &&
                       (bits & (1u << (2 - (runEnd + 1)))) != 0) {
                    ++runEnd;
                }

                const int xFrom = x0 + runStart;
                const int xTo = x0 + runEnd;
                gfx.drawSpanSolid((ushort)xFrom, (ushort)xTo);

                col = runEnd + 1;
            }
        }
    }

    static void ensureGlyphCache(RenderGfx &gfx) {
        static bool cacheReady = false;
        if (cacheReady) {
            return;
        }

        const int atlasW = CACHE_GLYPH_COUNT * CACHE_GLYPH_W;
        const int atlasH = CACHE_GLYPH_H;
        assert((CACHE_BASE_X & 7) == 0);
        assert(((CACHE_BASE_X + atlasW - 1) & 7) == 7);
        assert(CACHE_BASE_X >= 0 && CACHE_BASE_Y >= 0);
        assert((CACHE_BASE_X + atlasW - 1) < (int)gfx.getWidth());
        assert((CACHE_BASE_Y + atlasH - 1) < (int)gfx.getHeight());

        const uchar prevPage = gfx.getDrawPage();
        gfx.setDrawPage((uchar)CACHE_PAGE);

        const ushort clearX0 = (ushort)CACHE_BASE_X;
        const ushort clearX1 =
            (ushort)(CACHE_BASE_X + CACHE_GLYPH_COUNT * CACHE_GLYPH_W - 1);
        const ushort clearY0 = (ushort)CACHE_BASE_Y;
        const ushort clearY1 = (ushort)(CACHE_BASE_Y + CACHE_GLYPH_H - 1);

        gfx.setColor(COLOR_BLACK);
        gfx.fillSolidRect_aligned(clearX0, clearX1, clearY0, clearY1);

        for (int i = 0; i < CACHE_DIGIT_COUNT; ++i) {
            const int x = CACHE_BASE_X + i * CACHE_GLYPH_W;
            rasterGlyphGreen(gfx, x, CACHE_BASE_Y, &TINYFONT3X5_DIGITS[i * 5]);
        }

        for (int i = 0; i < CACHE_CARDINAL_COUNT; ++i) {
            const int slot = CACHE_DIGIT_COUNT + i;
            const int x = CACHE_BASE_X + slot * CACHE_GLYPH_W;
            rasterGlyphGreen(gfx, x, CACHE_BASE_Y,
                             &TINYFONT3X5_CARDINALS[i * 5]);
        }

        gfx.setDrawPage(prevPage);
        cacheReady = true;
    }

    // Draw a 3x5 glyph with its top-left at (x0,y0).
    static void drawGlyphTopLeft(RenderGfx &gfx, int x0, int y0,
                                 const uchar *rows5, uchar color) {
        assert(rows5 != 0);
        const int slot = glyphSlotForRows(rows5);
        assert(slot >= 0 && slot < CACHE_GLYPH_COUNT);
        assert(x0 >= 0 && y0 >= 0);
        assert(x0 <= (int)gfx.getWidth() - 3);
        assert(y0 <= (int)gfx.getHeight() - 5);

        ensureGlyphCache(gfx);
        const ushort srcX = (ushort)(CACHE_BASE_X + slot * CACHE_GLYPH_W);
        const ushort srcY = (ushort)CACHE_BASE_Y;
        gfx.blitTinyGlyph3x5FromPage((uchar)CACHE_PAGE, srcX, srcY,
                                     (short)x0, (short)y0, color);
    }

    // Draw a 3x5 glyph centered around (cx,cy).
    static void drawGlyphCentered(RenderGfx &gfx, int cx, int cy,
                                  const uchar *rows5, uchar color) {
        const int glyphW = 3;
        const int glyphH = 5;
        const int x0 = cx - (glyphW / 2);
        const int y0 = cy - (glyphH / 2);
        drawGlyphTopLeft(gfx, x0, y0, rows5, color);
    }

    static void drawDigitTopLeft(RenderGfx &gfx, int x0, int y0,
                                 int digit, uchar color) {
        assert(digit >= 0 && digit <= 9);
        drawGlyphTopLeft(gfx, x0, y0, &TINYFONT3X5_DIGITS[digit * 5], color);
    }

    static void drawNumberRightAligned(RenderGfx &gfx, int xRight,
                                       int yTop, int value, uchar color) {
        // Draw right-aligned, up to 6 digits, no sign.
        assert(value >= 0);

        int v = value;
        int digits[6];
        int count = 0;
        do {
            digits[count++] = v % 10;
            v /= 10;
        } while (v > 0 && count < 6);

        const int digitW = 3;
        const int gap = 1;

        int x = xRight;
        for (int i = 0; i < count; ++i) {
            drawDigitTopLeft(gfx, x - (digitW - 1), yTop, digits[i], color);
            x -= (digitW + gap);
        }
    }
};

#endif
