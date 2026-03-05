#ifndef TEST_PPM_WRITER_H
#define TEST_PPM_WRITER_H

#include "ega_ram_device.h"
#include "render_device_test_helpers.h"

#include <stdio.h>
#include <stdlib.h>

// Test-only utility for writing debug images.
// PPM P6 format: https://netpbm.sourceforge.net/doc/ppm.html
class TestPpmWriter {
  public:
    // Saves EGARamDevice content as a binary PPM (P6).
    // Returns true on success, false on any I/O error.
    static bool savePpmP6(const char *filePath, const EGARamDevice &dev) {
        if (!filePath) {
            return false;
        }

        FILE *f = fopen(filePath, "wb");
        if (!f) {
            return false;
        }

        const ushort width = dev.getWidth();
        const ushort height = dev.getHeight();

        // Header
        // P6\n<width> <height>\n255\n
        if (fprintf(f, "P6\n%u %u\n255\n", (unsigned)width, (unsigned)height) < 0) {
            fclose(f);
            return false;
        }

        // Write scanlines in a small temporary RGB buffer.
        const unsigned int lineBytes = (unsigned int)width * 3u;
        unsigned char *rgbLine = (unsigned char *)malloc(lineBytes);
        if (!rgbLine) {
            fclose(f);
            return false;
        }

        for (ushort y = 0; y < height; ++y) {
            unsigned char *p = rgbLine;
            for (ushort x = 0; x < width; ++x) {
                const uchar colorIndex = (uchar)(rd_getPixel(dev, x, y) & 0x0F);
                unsigned char r, g, b;
                ega16ToRgb(colorIndex, r, g, b);
                *p++ = r;
                *p++ = g;
                *p++ = b;
            }

            if (fwrite(rgbLine, 1, lineBytes, f) != lineBytes) {
                free(rgbLine);
                fclose(f);
                return false;
            }
        }

        free(rgbLine);
        fclose(f);
        return true;
    }

  private:
    static void ega16ToRgb(uchar colorIndex, unsigned char &r, unsigned char &g,
                           unsigned char &b) {
        // Standard 16-color EGA palette (RGB 0..255).
        // Values chosen to match the common IBM EGA palette.
        static const unsigned char palette[16][3] = {
            {0, 0, 0},         // 0: black
            {0, 0, 170},       // 1: blue
            {0, 170, 0},       // 2: green
            {0, 170, 170},     // 3: cyan
            {170, 0, 0},       // 4: red
            {170, 0, 170},     // 5: magenta
            {170, 85, 0},      // 6: brown
            {170, 170, 170},   // 7: light gray
            {85, 85, 85},      // 8: dark gray
            {85, 85, 255},     // 9: bright blue
            {85, 255, 85},     // 10: bright green
            {85, 255, 255},    // 11: bright cyan
            {255, 85, 85},     // 12: bright red
            {255, 85, 255},    // 13: bright magenta
            {255, 255, 85},    // 14: yellow
            {255, 255, 255}    // 15: white
        };

        const uchar idx = (uchar)(colorIndex & 0x0F);
        r = palette[idx][0];
        g = palette[idx][1];
        b = palette[idx][2];
    }
};

#endif
