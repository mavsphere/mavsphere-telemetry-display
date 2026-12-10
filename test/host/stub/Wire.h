#pragma once
#include <stdint.h>
// A fake touch controller for the host tests. The test sets these:
//   fake_touch_present  the chip answers on the bus (0 = nothing there)
//   fake_touch_down     a finger is on the panel
//   fake_touch_x/_y     where it is: screen pixels (round board), or pixels of
//                       the whole 320x240 panel (-DDISPLAY_S032)
// The round board has a CST816D (one-byte registers); the S032 a GT911
// (two-byte registers, and the panel's own portrait X and Y).
extern int fake_touch_present, fake_touch_down, fake_touch_x, fake_touch_y;
struct TwoWire {
    int w[3] = {0, 0, 0}, nw = 0, pos = 0;
    uint8_t buf[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    void begin(int, int) {}
    void beginTransmission(int) { nw = 0; }
    void write(int v) { if (nw < 3) w[nw] = v; nw++; }
    int endTransmission() { return fake_touch_present ? 0 : 2; }
    int requestFrom(uint8_t, uint8_t n) {
        if (!fake_touch_present) return 0;
        pos = 0;
#if defined(DISPLAY_S032)
        if (nw != 2) return 0;
        int reg = (w[0] << 8) | w[1];
        if (reg == 0x814E && n == 1) { buf[0] = (uint8_t)(0x80 | (fake_touch_down ? 1 : 0)); return n; }  // always new data
        if (reg == 0x814F && n == 7) {
            int rawX = fake_touch_y, rawY = 319 - fake_touch_x;     // the panel's own axes
            buf[0] = 0; buf[1] = (uint8_t)(rawX & 0xFF); buf[2] = (uint8_t)(rawX >> 8);
            buf[3] = (uint8_t)(rawY & 0xFF); buf[4] = (uint8_t)(rawY >> 8); buf[5] = 10; buf[6] = 0;
            return n;
        }
        return 0;
#else
        if (nw != 1 || w[0] != 0x02 || n != 5) return 0;
        buf[0] = fake_touch_down ? 1 : 0;
        buf[1] = (uint8_t)((fake_touch_x >> 8) & 0x0F); buf[2] = (uint8_t)(fake_touch_x & 0xFF);
        buf[3] = (uint8_t)((fake_touch_y >> 8) & 0x0F); buf[4] = (uint8_t)(fake_touch_y & 0xFF);
        return n;
#endif
    }
    int read() { return pos < 8 ? buf[pos++] : 0; }
};
static TwoWire Wire;
