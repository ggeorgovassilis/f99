#ifndef EGAHELPERS_H
#define EGAHELPERS_H

#include <i86.h>
#include <dos.h>
#include <conio.h>
#include <assert.h>

#include "../misc/f99types.h"
#include "../misc/vscodequirks.h"
#include "../3d/fixedarithmetics.h"

// EGA memory segment
#define EGA_SEGMENT 0xA000

// EGA registers
#define EGA_GRAPHICS_CONTROLLER 0x3CE

#define EGA_SEQUENCER 0x3C4

#define EGA_DATA_PORT 0x3CF

// CRTC base port is adapter-dependent:
// - Color: 0x3D4 (with Input Status 1 at 0x3DA)
// - Mono : 0x3B4 (with Input Status 1 at 0x3BA)
// The BIOS Data Area stores the active base I/O port at 0x40:0x63.
inline ushort egaGetCrtcIndexPort() {
    volatile ushort __far *pCrtcBase =
        (volatile ushort __far *)MK_FP(0x0040, 0x0063);
    ushort port = *pCrtcBase;
    // Defensive fallback: assume color base if BDA is unavailable/zero.
    if (port == 0) {
        port = 0x3D4;
    }
    return port;
}

inline ushort egaGetInputStatus1Port() {
    // Input Status Register 1 is base + 6 for both color and mono.
    return (ushort)(egaGetCrtcIndexPort() + 6);
}

// Inline helpers — definitions moved here so they can be inlined by callers.
inline void writeSequencerRegister(uchar index, uchar value) {
    outp(EGA_SEQUENCER, index);
    outp(EGA_SEQUENCER + 1, value);
}

inline void writeGraphicsRegister(uchar index, uchar value) {
    outp(EGA_GRAPHICS_CONTROLLER, index);
    outp(EGA_GRAPHICS_CONTROLLER + 1, value);
}

inline void writeCrtcRegister(uchar index, uchar value) {
    // Use byte port writes for maximum compatibility.
    // Some emulators / virtualization layers don’t correctly emulate word I/O
    // to these ports.
    const ushort crtcIndexPort = egaGetCrtcIndexPort();
    outp(crtcIndexPort, index);
    outp((ushort)(crtcIndexPort + 1), value);
}

inline void egaSetCrtcStartAddress(unsigned short addr) {
    writeCrtcRegister(0x0C, (uchar)((addr >> 8) & 0xFF));
    writeCrtcRegister(0x0D, (uchar)(addr & 0xFF));
}

inline void setMapMaskAllPlanes() {
    writeSequencerRegister(0x02, 0x0F); // map mask: all planes
}

inline void setWriteMode2() {
    writeGraphicsRegister(0x05, 0x02); // write mode 2
}

inline void setWriteMode0() {
    writeGraphicsRegister(0x05, 0x00); // write mode 0
}

inline void setReadMapSelect(uchar plane) {
    writeGraphicsRegister(0x04, (uchar)(plane & 0x03));
}

inline void setBitMaskRegister() { outp(EGA_GRAPHICS_CONTROLLER, 0x08); }

inline void disableSetReset() {
    writeGraphicsRegister(0x01, 0x00); // disable set/reset (not used in WM2)
}

inline void enableSetResetAllPlanes() {
    // Enable Set/Reset for all 4 planes.
    writeGraphicsRegister(0x01, 0x0F);
}

inline void setFunctionSelectReplace() {
    // Data Rotate register (0x03):
    // - bits 0-2: rotate count (0)
    // - bits 3-4: function select (00 = replace)
    writeGraphicsRegister(0x03, 0x00);
}

inline void setBitMaskToAllPixels() {
    // Reset bit mask to default (all pixels enabled)
    writeGraphicsRegister(0x08, 0xFF);
}

inline void egaSetColor(uchar color) { writeGraphicsRegister(0x00, color); }

// Attribute Controller helpers (palette registers, 0x3C0).
// Note: requires flipping the Attribute Controller index/data flip-flop by
// reading Input Status Register 1 (0x3DA) before writing.
inline void egaWriteAttributeRegister(uchar index, uchar value) {
    (void)inp(egaGetInputStatus1Port());
    outp(0x3C0, index);
    outp(0x3C0, value);
}

inline void egaAttributeControllerEnableVideo() {
    // Set bit 5 to re-enable video output after Attribute Controller writes.
    (void)inp(egaGetInputStatus1Port());
    outp(0x3C0, 0x20);
}

inline void ega_gc_set_bitmask_data(uchar mask) {
    outp(EGA_DATA_PORT, mask);
}

uchar egaBitStringToUchar(const char *bits) {
    assert(bits != 0);

    uchar value = 0;
    uchar bitCount = 0;

    const char *p = bits;
    for (; *p != '\0'; ++p) {
        const char c = *p;
        if (c != '0' && c != '1') {
            break;
        }
        assert(bitCount < 8);
        value = (uchar)((uchar)(value << 1) | (uchar)(c == '1' ? 1 : 0));
        ++bitCount;
    }

    // Allow common integer suffixes when called via token stringizing:
    // e.g. "00001000UL" or "00111111u".
    for (; *p != '\0'; ++p) {
        const char c = *p;
        assert(c == 'U' || c == 'u' || c == 'L' || c == 'l');
    }

    // Must have at least one bit.
    assert(bitCount > 0);

    return value;
}

// Convenience for palette tables: parse the token itself as bits.
// Example: _color(00001000UL) -> 0x08.
// This avoids C/C++ numeric-literal rules (leading-0 octal), because the token
// is stringized and parsed by egaBitStringToUchar().
#define _color(bitsToken) egaBitStringToUchar(#bitsToken)

#endif // EGAHELPERS_H
