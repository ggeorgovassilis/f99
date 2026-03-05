#ifndef GRAPHICS_H
#define GRAPHICS_H

#include "graphics_defs.h"
#include "graphics_t.h"

// RenderGfx is the single public graphics type exposed to the engine.
// It is selected at compile time so hot loops can be inlined.
#ifndef F99_TESTS
#include "ega.h"
typedef GraphicsT<EGA> RenderGfx;
#else
#include "../../tests/ega_ram_device.h"
typedef GraphicsT<EGARamDevice> RenderGfx;
#endif

#endif
