#ifndef GRAPHICS_DEFS_H
#define GRAPHICS_DEFS_H

#include "../misc/f99types.h"
#include "../misc/rectangle.h"

#define PATTERN_SOLID 0xFF
#define PATTERN_DOTTED 0x81 // Special marker for auto-generated dotted pattern

// Common 4-bit color indices used across devices.
// Kept here so GraphicsT algorithms can reference them without depending on a
// specific hardware header (e.g. ega.h).
#define COLOR_BLACK EGA_BLACK
#define COLOR_BLUE EGA_BLUE
#define COLOR_GREEN EGA_GREEN
#define COLOR_CYAN EGA_CYAN
#define COLOR_RED EGA_RED
#define COLOR_MAGENTA EGA_MAGENTA
#define COLOR_BROWN EGA_BROWN
#define COLOR_LIGHT_GRAY EGA_LIGHT_GRAY
#define COLOR_DARK_GRAY EGA_DARK_GRAY
#define COLOR_LIGHT_BLUE EGA_LIGHT_BLUE
#define COLOR_LIGHT_GREEN EGA_LIGHT_GREEN
#define COLOR_LIGHT_CYAN EGA_LIGHT_CYAN
#define COLOR_LIGHT_RED EGA_LIGHT_RED
#define COLOR_YELLOW EGA_YELLOW
#define COLOR_WHITE EGA_WHITE

// Trapezoid style packing (color + pattern)
// Color: 0..15 (low nibble). Pattern: solid or dotted (bit 4).
#define STYLE_COLOR_MASK 0x0F
#define STYLE_PATTERN_MASK 0x10

#endif
