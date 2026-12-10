#include "input.h"
#include "display_config.h"
#include "touch_tracker.h"

#if defined(DISPLAY_S032)
  #include <Wire.h>
  // ESP32-2432S032 (capacitive "C" version): GT911 touch panel and the BOOT button.
  // The resistive "R" version has an XPT2046 instead and is not supported yet.
  static constexpr int TOUCH_SDA = 33;
  static constexpr int TOUCH_SCL = 32;
  static constexpr int BUTTON_PINS[] = {0}; // BOOT: don't hold during power-up (download mode)
  static constexpr int BUTTON_COUNT = 1;
#elif !defined(DISPLAY_TDISPLAY)
  #include <Wire.h>
  // ESP32-2424S012: CST816D touch panel and the BOOT button.
  static constexpr int TOUCH_SDA = 4;
  static constexpr int TOUCH_SCL = 5;
  static constexpr int TOUCH_RST = 1;
  static constexpr uint8_t CST816_ADDR = 0x15;
  static constexpr int BUTTON_PINS[] = {9}; // don't hold during power-up: enters download mode
  static constexpr int BUTTON_COUNT = 1;
#else
  // T-Display: its two side buttons (GPIO35 has an external pull-up).
  // Logical button 0 is GPIO35 ("B"), logical button 1 is GPIO0 ("A").
  static constexpr int BUTTON_PINS[] = {35, 0};
  static constexpr int BUTTON_COUNT = 2;
#endif

static constexpr uint32_t POLL_MS = 20;
static constexpr uint32_t RELEASE_MS = TOUCH_RELEASE_MS;  // must be up this long to count as released
static constexpr uint32_t HOLD_MS = TOUCH_HOLD_MS;
static constexpr uint32_t VHOLD_MS = TOUCH_VHOLD_MS;

#if defined(DISPLAY_S032)
// GT911. Its registers have 16-bit addresses. The panel is 240 wide and 320
// tall in its own orientation; the screen runs landscape (rotation 3), so, as
// in the maker's demo, screen x = 319 - raw y and screen y = raw x.
static uint8_t gtAddr = 0x5D; // 0x14 on some units; inputBegin() looks for the one that answers
static constexpr uint16_t GT_STATUS = 0x814E;   // bit 7: new data, low 4 bits: finger count
static constexpr uint16_t GT_POINT1 = 0x814F;   // id, x lo, x hi, y lo, y hi, size lo, size hi

static bool gtRead(uint16_t reg, uint8_t *buf, uint8_t n) {
    Wire.beginTransmission(gtAddr);
    Wire.write((int)(reg >> 8));
    Wire.write((int)(reg & 0xFF));
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom(gtAddr, n) != n) return false;
    for (uint8_t i = 0; i < n; i++) buf[i] = (uint8_t)Wire.read();
    return true;
}

static void gtClear() {
    Wire.beginTransmission(gtAddr);
    Wire.write((int)(GT_STATUS >> 8));
    Wire.write((int)(GT_STATUS & 0xFF));
    Wire.write(0); // tell the chip the frame was read
    Wire.endTransmission();
}

// One finger, in coordinates of the whole 320x240 panel (0..319, 0..239).
// The chip reports at its own pace (about 100 Hz): between reports there is no
// new data, and the last answer stands.
static bool gtPanelPoint(int &px, int &py) {
    static bool touching = false;
    static int lastX = 0, lastY = 0;
    uint8_t status;
    if (!gtRead(GT_STATUS, &status, 1)) { touching = false; return false; }
    if (status & 0x80) {
        uint8_t fingers = status & 0x0F;
        touching = false;
        if (fingers >= 1 && fingers <= 2) {
            uint8_t d[7];
            if (gtRead(GT_POINT1, d, 7)) {
                int rawX = d[1] | (d[2] << 8);
                int rawY = d[3] | (d[4] << 8);
                lastX = PANEL_W - 1 - rawY;
                lastY = rawX;
                touching = true;
            }
        }
        gtClear();
    }
    px = lastX;
    py = lastY;
    return touching;
}

// One finger, in screen pixels of the 240x240 area the screens use. A touch on
// the black bars either side counts as the nearest edge.
//
// If a swipe goes the wrong way on a unit, build with -D TOUCH_FLIP_X=1,
// -D TOUCH_FLIP_Y=1 and/or -D TOUCH_SWAP_XY=1 (applied to the panel
// coordinates, before the bars are taken off). -D TOUCH_DEBUG=1 prints samples.
static bool readTouch(int16_t &x, int16_t &y) {
    int px, py;
    if (!gtPanelPoint(px, py)) return false;
#if defined(TOUCH_DEBUG)
    Serial.printf("[touch] panel x=%d y=%d\n", px, py);
#endif
#if defined(TOUCH_SWAP_XY)
    { int t = px; px = py; py = t; }
#endif
#if defined(TOUCH_FLIP_X)
    px = PANEL_W - 1 - px;
#endif
#if defined(TOUCH_FLIP_Y)
    py = SCREEN_H - 1 - py;
#endif
    px -= DISPLAY_OFFSET_X;
    if (px < 0) px = 0;
    if (py < 0) py = 0;
    if (px > SCREEN_W - 1) px = SCREEN_W - 1;
    if (py > SCREEN_H - 1) py = SCREEN_H - 1;
    x = (int16_t)px;
    y = (int16_t)py;
    return true;
}
#elif !defined(DISPLAY_TDISPLAY)
static void touchWrite(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(CST816_ADDR);
    Wire.write(reg);
    Wire.write(value);
    Wire.endTransmission();
}

// One finger on the panel, in screen pixels. False if nothing is touching, or
// there is no touch controller / it doesn't answer.
//
// If a swipe goes the wrong way on a unit, the panel is mounted differently:
// build with -D TOUCH_FLIP_X=1, -D TOUCH_FLIP_Y=1 and/or -D TOUCH_SWAP_XY=1.
// -D TOUCH_DEBUG=1 prints every sample on the USB serial port.
static bool readTouch(int16_t &x, int16_t &y) {
    Wire.beginTransmission(CST816_ADDR);
    Wire.write(0x02); // finger count, then X high/low and Y high/low
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom(CST816_ADDR, (uint8_t)5) != 5) return false;
    uint8_t fingers = Wire.read();
    uint8_t xh = Wire.read(), xl = Wire.read(), yh = Wire.read(), yl = Wire.read();
    if (fingers == 0 || fingers > 2) return false;
    int px = ((xh & 0x0F) << 8) | xl;
    int py = ((yh & 0x0F) << 8) | yl;
#if defined(TOUCH_SWAP_XY)
    { int t = px; px = py; py = t; }
#endif
#if defined(TOUCH_FLIP_X)
    px = SCREEN_W - 1 - px;
#endif
#if defined(TOUCH_FLIP_Y)
    py = SCREEN_H - 1 - py;
#endif
    if (px < 0) px = 0;
    if (py < 0) py = 0;
    if (px > SCREEN_W - 1) px = SCREEN_W - 1;
    if (py > SCREEN_H - 1) py = SCREEN_H - 1;
    x = (int16_t)px;
    y = (int16_t)py;
#if defined(TOUCH_DEBUG)
    Serial.printf("[touch] x=%d y=%d\n", px, py);
#endif
    return true;
}
#endif

void inputBegin() {
    for (int i = 0; i < BUTTON_COUNT; i++) {
        pinMode(BUTTON_PINS[i], BUTTON_PINS[i] >= 34 ? INPUT : INPUT_PULLUP);
    }
#if defined(DISPLAY_S032)
    // The chip is already running; its reset and interrupt pins are left alone
    // (the maker's demo does the same). It answers on 0x5D, or on 0x14.
    Wire.begin(TOUCH_SDA, TOUCH_SCL);
    uint8_t probe;
    if (!gtRead(GT_STATUS, &probe, 1)) {
        gtAddr = 0x14;
        if (!gtRead(GT_STATUS, &probe, 1)) gtAddr = 0x5D;
    }
    Serial.printf("[touch] GT911 at 0x%02X\n", gtAddr);
#elif !defined(DISPLAY_TDISPLAY)
    pinMode(TOUCH_RST, OUTPUT);
    digitalWrite(TOUCH_RST, LOW);
    delay(10);
    digitalWrite(TOUCH_RST, HIGH);
    delay(60);

    Wire.begin(TOUCH_SDA, TOUCH_SCL);
    touchWrite(0xFE, 0x01); // disable auto-sleep so polling keeps working
#endif
}

static bool buttonDown(int index) {
    return digitalRead(BUTTON_PINS[index]) == LOW;
}

InputEvent inputPoll() {
    static uint32_t lastPoll = 0;
    static uint32_t downSince[BUTTON_COUNT] = {};
    static uint32_t lastDown[BUTTON_COUNT] = {};
    static bool held[BUTTON_COUNT] = {};
    static bool vlongSent[BUTTON_COUNT] = {};

    InputEvent ev;
    uint32_t now = millis();
    if (now - lastPoll < POLL_MS) return ev;
    lastPoll = now;

#if !defined(DISPLAY_TDISPLAY)
    // The touch panel: taps, holds and swipes, with positions.
    static TouchTracker tracker;
    int16_t tx = 0, ty = 0;
    bool touching = readTouch(tx, ty);
    ev = tracker.update(touching, tx, ty, now);
    if (ev.type != PressType::NONE) return ev;
#endif

    for (int i = 0; i < BUTTON_COUNT; i++) {
        if (buttonDown(i)) {
            lastDown[i] = now;
            if (!held[i]) {
                held[i] = true;
                vlongSent[i] = false;
                downSince[i] = now;
            } else if (!vlongSent[i] && now - downSince[i] >= VHOLD_MS) {
                vlongSent[i] = true;
                ev.type = PressType::VLONG;
                ev.button = (uint8_t)i;
                return ev;
            }
        } else if (held[i] && now - lastDown[i] >= RELEASE_MS) {
            held[i] = false;
            if (!vlongSent[i]) { // a hold that reached 3 s was already reported
                ev.type = (lastDown[i] - downSince[i] >= HOLD_MS) ? PressType::LONG : PressType::SHORT;
                ev.button = (uint8_t)i;
                return ev;
            }
        }
    }
    return ev;
}
