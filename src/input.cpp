#include "input.h"
#include "display_config.h"
#include "touch_tracker.h"

#if !defined(DISPLAY_TDISPLAY)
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

#if !defined(DISPLAY_TDISPLAY)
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
#if !defined(DISPLAY_TDISPLAY)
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
