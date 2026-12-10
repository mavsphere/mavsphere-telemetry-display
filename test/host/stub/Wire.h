#pragma once
#include <stdint.h>
// A fake CST816 touch controller for the host tests. The test sets these:
//   fake_touch_present  the chip answers on the bus (0 = nothing there)
//   fake_touch_down     a finger is on the panel
//   fake_touch_x/_y     where it is, in screen pixels
extern int fake_touch_present, fake_touch_down, fake_touch_x, fake_touch_y;
struct TwoWire {
    int reg = 0, writes = 0, pos = 0;
    uint8_t buf[5] = {0, 0, 0, 0, 0};
    void begin(int, int) {}
    void beginTransmission(int) { writes = 0; }
    void write(int v) { if (writes++ == 0) reg = v; }
    int endTransmission() { return fake_touch_present ? 0 : 2; }
    int requestFrom(uint8_t, uint8_t n) {
        if (!fake_touch_present || reg != 0x02 || n != 5) return 0;
        buf[0] = fake_touch_down ? 1 : 0;
        buf[1] = (uint8_t)((fake_touch_x >> 8) & 0x0F); buf[2] = (uint8_t)(fake_touch_x & 0xFF);
        buf[3] = (uint8_t)((fake_touch_y >> 8) & 0x0F); buf[4] = (uint8_t)(fake_touch_y & 0xFF);
        pos = 0;
        return n;
    }
    int read() { return pos < 5 ? buf[pos++] : 0; }
};
static TwoWire Wire;
