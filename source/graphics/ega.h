#ifndef EGA_H
#define EGA_H

#include <conio.h>
#include <assert.h>
#include <stddef.h>
#include <string.h>
#include "../misc/vscodequirks.h"
#include "graphics_defs.h"

// Write Mode 0 helpers used by the scanline hot path.
// These are header-defined so EGA::drawSpanSolid can be inlined at call sites.
// New convention for the hot path:
// - EGA registers are set once per frame/phase (see EGA::beginFrame()).
// - The Graphics Controller index is expected to remain at 0x08 (Bit Mask)
//   during scanline/span rendering.
// - The Bit Mask value changes frequently (spans are rarely byte-aligned).
//

// Write Mode 0 + Set/Reset: masked write requiring latch load.
// Assumes:
// - Set/Reset is enabled for all planes.
// - Bit Mask register is already programmed.
// latched read, the CPU data byte value is irrelevant.
static inline void ega_wm0_write_latched(volatile uchar __far *ptr);
#pragma aux ega_wm0_write_latched =                                          \
    "OR es:[di],al" /* read latch first, then write something arbitrary back */   \
    parm[es di];

static inline void ega_draw_span_solid_asm(volatile uchar __far *pLine, ushort xFrom, ushort xTo);
#pragma aux ega_draw_span_solid_asm = \
    /* Compute start byte offset: cx = xFrom / 8 */ \
    "mov cx, ax" \
    "shr cx, 1" \
    "shr cx, 1" \
    "shr cx, 1" \
    /* Advance pLine to start byte: di += cx */ \
    "add di, cx" \
    /* Compute span in bytes: bx = (xTo / 8) - (xFrom / 8) */ \
    "mov bx, dx" \
    "shr bx, 1" \
    "shr bx, 1" \
    "shr bx, 1" \
    "sub bx, cx" \
    /* Compute left edge mask: ah = 0xFF >> (xFrom & 7) */ \
    "mov cl, al" \
    "and cl, 7" \
    "mov ah, 0xFF" \
    "shr ah, cl" \
    /* Compute right edge mask: ch = 0xFF << (7 - (xTo & 7)) */ \
    "mov cl, dl" \
    "and cl, 7" \
    "xor cl, 7" \
    "mov ch, 0xFF" \
    "shl ch, cl" \
    /* Set up DX for EGA Bit Mask register data port */ \
    "mov dx, 0x3CF" \
    /* Check if span is within a single byte */ \
    "or bx, bx" \
    "jnz multi_byte" \
    /* Single byte span: combine masks and draw */ \
    "and ah, ch" \
    "mov al, ah" \
    "out dx, al" \
    "or es:[di], al"  /* latched write */ \
    "jmp done" \
    "multi_byte:" \
    /* Multi-byte span: draw left partial byte if needed */ \
    "cmp ah, 0xFF" \
    "je left_full" \
    "mov al, ah" \
    "out dx, al" \
    "or es:[di], al"  /* latched write */ \
    "inc di" \
    "dec bx" \
    "left_full:" \
    /* Draw right partial byte if needed */ \
    "cmp ch, 0xFF" \
    "je right_full" \
    "mov al, ch" \
    "out dx, al" \
    "or es:[bx+di], al"  /* latched write */ \
    "dec bx" \
    "right_full:" \
    /* Draw full middle bytes */ \
    "inc bx" \
    "jz done" \
    "mov al, 0xFF" \
    "out dx, al" \
    "mov cx, bx" \
    "shr cx, 1" \
    "rep stosw" \
    "jnc done" \
    "stosb" \
    "done:" \
    parm [es di] [ax] [dx] \
    modify exact [ax bx cx dx di];

// EGA 320x200 16-color mode constants
#define EGA_BIOS_VIDEO_MODE 0x0D
#define EGA_WIDTH 320
#define EGA_HEIGHT 200
#define EGA_COLORS 16

// Planar EGA/VGA packing: 1 byte = 8 pixels horizontally (per plane)
#define EGA_PIXELS_PER_BYTE 8

// Helpers for deriving VRAM addressing sizes without hard-coding.
#define EGA_BYTES_PER_SCANLINE(widthPixels)                                    \
    ((ushort)((widthPixels) / (ushort)EGA_PIXELS_PER_BYTE))

#define EGA_PAGE_SIZE_BYTES(widthPixels, heightPixels)                         \
    ((ushort)(EGA_BYTES_PER_SCANLINE(widthPixels) * (ushort)(heightPixels)))

// EGA color palette (standard 16-color)
#define EGA_BLACK 0
#define EGA_BLUE 1
#define EGA_GREEN 2
#define EGA_CYAN 3
#define EGA_RED 4
#define EGA_MAGENTA 5
#define EGA_BROWN 6
#define EGA_LIGHT_GRAY 7
#define EGA_DARK_GRAY 8
#define EGA_LIGHT_BLUE 9
#define EGA_LIGHT_GREEN 10
#define EGA_LIGHT_CYAN 11
#define EGA_LIGHT_RED 12
#define EGA_YELLOW 14
#define EGA_WHITE 15

class EGA {
  private:
  public:
    EGA() : m_waitForVBlank(false) {}

    void init();
    void close();

    // Optimized Stateful API
    void beginFrame();
    void endFrame();

    inline void setColor(uchar color) {
        // Write Mode 0 + Set/Reset: color is programmed into the Graphics
        // Controller Set/Reset register (0x00). Color changes are rare.
        s_currentColor = color;
        outp(0x3CE, 0x00);
        outp(0x3CF, (uchar)(color & 0x0F));
        // Restore the hot-path convention: GC index points at Bit Mask (0x08).
        outp(0x3CE, 0x08);
    }

    // Sets the custom hardware palette.
    void setPalette();

    inline void setLine(ushort y) {
        assert(y < EGA_HEIGHT);
        s_drawLineBase = s_drawPageBase + (ushort)(y * (ushort)s_bytesPerLine);
    }

    inline void incLine() {
        s_drawLineBase += s_bytesPerLine;
        assert((s_drawLineBase - s_drawPageBase) < s_pageSizeBytes);
    }

    inline void drawSpanSolid(ushort xFrom, ushort xTo) {
        // Assumes EGA registers are already set up by beginFrame/setColor.

        assert(s_drawLineBase != NULL);
        assert(xFrom <= xTo);
        assert(xTo < EGA_WIDTH);

        ega_draw_span_solid_asm(s_drawLineBase, xFrom, xTo);
    }

    void fillSolidRect_aligned(ushort xLeft, ushort xRight, ushort yTop,
                               ushort yBottom);

    // Blit cached tiny 3x5 glyph from VRAM page srcPage to current draw page.
    // Source must be byte-aligned at srcX and fit inside screen bounds.
    // Destination can be unaligned, but must be fully on-screen.
    void blitTinyGlyph3x5FromPage(uchar srcPage, ushort srcX, ushort srcY,
                                  short dstX, short dstY, uchar color);
    // Page control
    void submitPage();

    void setDrawPage(uchar page);

    // Returns the currently selected drawing page (0..2).
    uchar getDrawPage() const;

    ushort getWidth() const;
    ushort getHeight() const;

    void setWaitForVBlank(bool enabled);

    static void waitForVBlank();

  private:
    static void setTextMode(void);

    static const ushort s_bytesPerLine;
    static const ushort s_pageSizeBytes;

    // Framebuffer base + paging state.
    static volatile uchar __far *s_videoMemory;
    static uchar s_displayPage;
    static uchar s_drawPage;
    static ushort s_drawPageOffsetBytes;
    static volatile uchar __far *s_drawPageBase;
    static volatile uchar __far *s_drawLineBase;

    static uchar s_currentColor;
    // Mask caching and LUTs were removed: bit masks change frequently and we
    // keep the span hot path branch-free.

    bool m_waitForVBlank;
};

#endif