#include "ega.h"
#include <i86.h>
#include <dos.h>
#include <conio.h>
#include <string.h>
#include "../debug/debug.h"
#include <stdlib.h>
#include <assert.h>
#include "egahelpers.h"
#include "../misc/vscodequirks.h"
#include "../misc/watcom_compat.h"
#include "../3d/fixedarithmetics.h"

// Volatile is required to prevent compiler from optimizing away the read/write
// cycle
volatile uchar __far *EGA::s_videoMemory = NULL;

// Page state (per-plane addressing)
uchar EGA::s_displayPage = 0;
uchar EGA::s_drawPage = 0;
ushort EGA::s_drawPageOffsetBytes = 0;
volatile uchar __far *EGA::s_drawPageBase = NULL;
volatile uchar __far *EGA::s_drawLineBase = NULL;

uchar EGA::s_currentColor = 0;

const ushort EGA::s_bytesPerLine = EGA_BYTES_PER_SCANLINE(EGA_WIDTH);
const ushort EGA::s_pageSizeBytes = EGA_PAGE_SIZE_BYTES(EGA_WIDTH, EGA_HEIGHT);

static void ega_info() {
    // Diagnostics: query EGA info (BIOS).
    // INT 10h/AH=12h/BL=10h is commonly documented as "Get EGA information".
    // Different BIOSes return slightly different encodings, so we log raw
    // values and compute a conservative heuristic VRAM size.
    logf("Querying EGA BIOS info...");
    union REGS r;
    memset(&r, 0, sizeof(r));
    // Many references specify this as AX=1200h, BL=10h.
    r.w.ax = 0x1200;
    r.h.bl = 0x10;
    int86(0x10, &r, &r);

    const uchar bh = r.h.bh;
    const uchar bl = r.h.bl;
    const uchar ch = r.h.ch;
    const uchar cl = r.h.cl;

    int vramKb = -1;
    // Heuristic 1: BL is 1..4 => 64..256KB.
    if (bl >= 1 && bl <= 4) {
        vramKb = (int)bl * 64;
    }
    // Heuristic 2: BL is 0..3 => 64..256KB.
    else if (bl <= 3) {
        vramKb = ((int)bl + 1) * 64;
    }

    if (vramKb >= 0) {
        logf("EGA BIOS info (INT10h AH=12h BL=10h): BH=%u BL=%u CH=%u CL=%u -> "
             "VRAM~%dKB",
             (unsigned)bh, (unsigned)bl, (unsigned)ch, (unsigned)cl, vramKb);
    } else {
        logf("EGA BIOS info (INT10h AH=12h BL=10h): BH=%u BL=%u CH=%u CL=%u -> "
             "VRAM unknown",
             (unsigned)bh, (unsigned)bl, (unsigned)ch, (unsigned)cl);
    }

    const ushort bytesPerLine = EGA_BYTES_PER_SCANLINE(EGA_WIDTH);
    const ushort pageSizeBytes = EGA_PAGE_SIZE_BYTES(EGA_WIDTH, EGA_HEIGHT);
    logf("EGA paging constants: bytes/line=%u page/plane=%u bytes "
         "(total/page=%lu bytes)",
         (unsigned)bytesPerLine, (unsigned)pageSizeBytes,
         (unsigned long)pageSizeBytes * 4UL);
}

void EGA::init() {
    union REGS regs;
    memset(&regs, 0, sizeof(regs));

    // Set EGA mode 0Dh (320x200, 16 colors)
    regs.h.ah = 0x00;
    regs.h.al = (uchar)EGA_BIOS_VIDEO_MODE;
    int86(0x10, &regs, &regs);

    {
        union REGS check;
        memset(&check, 0, sizeof(check));
        check.h.ah = 0x0F;
        int86(0x10, &check, &check);
        // int86 0x10/0x0F returns AL=Video Mode, AH=Cols, BH=Active Page
        logf("CHECK: Set video mode requested=0x%02X, actual=0x%02X",
             (unsigned)EGA_BIOS_VIDEO_MODE, (unsigned)check.h.al);
    }

    // Get video memory pointer
    s_videoMemory = (volatile uchar __far *)MK_FP(EGA_SEGMENT, 0);
    ega_info();

    if (s_videoMemory == NULL) {
        logf("EGA init failed: video memory NULL");
        exit(1);
    }

    s_displayPage = 0;
    setDrawPage(1);
    egaSetCrtcStartAddress(0);
    //    setPalette();

    logf("EGA init OK: mode 0x%02X, %ux%u, colors=%u",
         (unsigned)EGA_BIOS_VIDEO_MODE, (unsigned)EGA_WIDTH,
         (unsigned)EGA_HEIGHT, (unsigned)EGA_COLORS);
}

void EGA::close() {
    setTextMode();
    s_videoMemory = NULL;
}

ushort EGA::getWidth() const { return EGA_WIDTH; }

ushort EGA::getHeight() const { return EGA_HEIGHT; }

uchar EGA::getDrawPage() const { return s_drawPage; }

void EGA::setWaitForVBlank(bool enabled) { m_waitForVBlank = enabled; }

void EGA::setTextMode(void) {
    union REGS regs;
    memset(&regs, 0, sizeof(regs));

    // Set text mode 03h (80x25)
    regs.h.ah = 0x00;
    regs.h.al = 0x03;
    int86(0x10, &regs, &regs);
}

void EGA::beginFrame() {
    // Write Mode 0 + Set/Reset:
    // - Color is provided via Set/Reset and changes rarely.
    // - CPU data byte can be a constant (e.g. 0xFF) for span fills.
    // - Bit Mask is used for edge masking.
    setMapMaskAllPlanes();
    setWriteMode0();
    enableSetResetAllPlanes();
    setFunctionSelectReplace();

    // Preserve the convention expected by the hot path:
    // - GC index points at Bit Mask (0x08)
    // - Bit Mask is 0xFF
    setBitMaskToAllPixels();
}

void EGA::endFrame() {}

void EGA::setPalette() {
    // Standard IBM EGA 16-color palette mapping.
    // Each entry is a 6-bit 00rgbRGB value.
    static const uchar palette[EGA_COLORS] = {
        _color(00000000UL), // 0  black
        _color(00001000UL), // 1  blue
        _color(00010000UL), // 2  green
        _color(00000011UL), // 3  cyan
        _color(00100000UL), // 4  red
        _color(00101010UL), // 5  washed green
        _color(00010100UL), // 6  brown (dark yellow)
        _color(00000111UL), // 7  light gray
        _color(00111000UL), // 8  dark gray
        _color(00100011UL), // 9  sky blue
        _color(00010010UL), // 10 light green
        _color(00011111UL), // 11 light cyan
        _color(00100111UL), // 12 light red
        _color(00000001UL), // 13 dark blue
        _color(00110110UL), // 14 yellow
        _color(00111111UL)  // 15 white
    };

    for (uchar i = 0; i < (uchar)EGA_COLORS; ++i) {
        egaWriteAttributeRegister(i, palette[i]);
    }
    egaAttributeControllerEnableVideo();
}

void EGA::setDrawPage(uchar page) {
    if (page == 2) {
        s_drawPage = 2;
    } else {
        s_drawPage = (uchar)(page & 1);
    }
    s_drawPageOffsetBytes = (ushort)(s_drawPage * s_pageSizeBytes);
    s_drawPageBase = s_videoMemory + s_drawPageOffsetBytes;
    s_drawLineBase = s_drawPageBase;
}

void EGA::blitTinyGlyph3x5FromPage(uchar srcPage, ushort srcX, ushort srcY,
                                   short dstX, short dstY, uchar color) {
    assert(srcPage <= 2);
    assert((srcX & 7) == 0);
    assert((ushort)(srcX + 2) < EGA_WIDTH);
    assert((ushort)(srcY + 4) < EGA_HEIGHT);

    if (dstX < 0 || dstY < 0 || dstX > (short)(EGA_WIDTH - 3) ||
        dstY > (short)(EGA_HEIGHT - 5)) {
        return;
    }

    const ushort dstByteX = (ushort)((ushort)dstX >> 3);
    const uchar dstBitOffset = (uchar)((ushort)dstX & 7);
    const ushort srcByteX = (ushort)(srcX >> 3);

    volatile uchar __far *pDst =
        s_drawPageBase + (ushort)((ushort)dstY * s_bytesPerLine) + dstByteX;
    volatile uchar __far *pSrc =
        s_videoMemory + (ushort)(srcPage * s_pageSizeBytes) +
        (ushort)((ushort)srcY * s_bytesPerLine) + srcByteX;

    // Read source plane 1 (green bit), then write masked Set/Reset=GREEN to
    // destination. This keeps black source pixels transparent.
    setReadMapSelect(1);
    setBitMaskRegister();
    setMapMaskAllPlanes();
    setWriteMode0();
    enableSetResetAllPlanes();
    setFunctionSelectReplace();
    setColor(color);

    for (uchar row = 0; row < 5; ++row) {
        const uchar mask = (uchar)(*pSrc & 0xE0);

        if (mask != 0) {
            const uchar maskA = (uchar)(mask >> dstBitOffset);
            if (maskA != 0) {
                ega_gc_set_bitmask_data(maskA);
                ega_wm0_write_latched(pDst);
            }

            if (dstBitOffset != 0) {
                const uchar maskB = (uchar)(mask << (8 - dstBitOffset));
                if (maskB != 0 && (ushort)(dstByteX + 1) < s_bytesPerLine) {
                    ega_gc_set_bitmask_data(maskB);
                    ega_wm0_write_latched(pDst + 1);
                }
            }
        }

        pSrc += s_bytesPerLine;
        pDst += s_bytesPerLine;
    }

    setReadMapSelect(0);
    ega_gc_set_bitmask_data(0xFF);
}

void EGA::submitPage() {
    if (m_waitForVBlank) {
        waitForVBlank();
    }

    // Display the page we just rendered.
    ushort offset = (ushort)(s_drawPage * s_pageSizeBytes);
    egaSetCrtcStartAddress(offset);
    s_displayPage = s_drawPage;

    // Flip to the other page for the next frame's drawing.
    // We use exactly two pages (0 and 1) for double-buffering.
    setDrawPage((uchar)((s_drawPage == 0) ? 1 : 0));
}

void EGA::waitForVBlank() {
    // Input Status Register 1:
    // - Color base: 0x3DA
    // - Mono base : 0x3BA
    // Bit 3: Vertical sync active.
    // We wait for the *leading edge* (0 -> 1). If we're already in v-sync,
    // first wait for it to end.
    const ushort status1Port = egaGetInputStatus1Port();
    while (inp(status1Port) & 0x08)
        ;
    while (!(inp(status1Port) & 0x08))
        ;
}

void EGA::fillSolidRect_aligned(ushort xLeft, ushort xRight, ushort yTop,
                                ushort yBottom) {
    // Preconditions: caller already asserts alignment + clipping.
    assert((xLeft & 7) == 0);
    assert((xRight & 7) == 7);
    assert(xLeft <= xRight);
    assert(yTop <= yBottom);
    assert(yBottom < EGA_HEIGHT);
    assert(xRight < EGA_WIDTH);
    assert(s_drawPageBase != NULL);

    const ushort startByte = (ushort)(xLeft >> 3);
    const ushort endByte = (ushort)(xRight >> 3);
    const size_t count = (size_t)(endByte - startByte + 1);

    // Base pointer for the active draw page + first scanline + start byte.
    volatile uchar __far *pLine =
        s_drawPageBase + (ushort)(yTop * (ushort)s_bytesPerLine) + startByte;

    // In Write Mode 0 + Set/Reset with Bit Mask=0xFF, writing any byte updates
    // all 8 pixels to the Set/Reset color. No latch load needed since every
    // pixel is overwritten.
    ega_gc_set_bitmask_data(0xFF);
    const ushort d = yBottom - yTop;
    for (ushort y = 0; y <= d; ++y) {
        _fmemset((void __far *)pLine, 0xFF, count);
        pLine += s_bytesPerLine;
    }
}
