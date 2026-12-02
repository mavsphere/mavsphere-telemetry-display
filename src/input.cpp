#include "input.h"
#include "display_config.h"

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
  static constexpr int BUTTON_PINS[] = {0, 35};
  static constexpr int BUTTON_COUNT = 2;
#endif

static constexpr uint32_t POLL_MS = 20;
static constexpr uint32_t RELEASE_MS = 80;  // must be up this long to count as released
static constexpr uint32_t HOLD_MS = 1500;

#if !defined(DISPLAY_TDISPLAY)
static void touchWrite(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(CST816_ADDR);
    Wire.write(reg);
    Wire.write(value);
    Wire.endTransmission();
}

// False if there is no touch controller or it doesn't answer.
static bool touched() {
    Wire.beginTransmission(CST816_ADDR);
    Wire.write(0x02); // number of fingers
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom(CST816_ADDR, (uint8_t)1) != 1) return false;
    uint8_t fingers = Wire.read();
    return fingers > 0 && fingers < 3;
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

static bool anyDown() {
    for (int i = 0; i < BUTTON_COUNT; i++) {
        if (digitalRead(BUTTON_PINS[i]) == LOW) return true;
    }
#if !defined(DISPLAY_TDISPLAY)
    if (touched()) return true;
#endif
    return false;
}

InputEvent inputPoll() {
    static uint32_t lastPoll = 0, downSince = 0, lastDown = 0;
    static bool held = false, holdHandled = false;

    uint32_t now = millis();
    if (now - lastPoll < POLL_MS) return InputEvent::NONE;
    lastPoll = now;

    if (anyDown()) {
        lastDown = now;
        if (!held) {
            held = true;
            holdHandled = false;
            downSince = now;
        } else if (!holdHandled && now - downSince >= HOLD_MS) {
            holdHandled = true;
            return InputEvent::RESET_MAX;
        }
    } else if (held && now - lastDown >= RELEASE_MS) {
        held = false;
        if (!holdHandled) return InputEvent::NEXT; // a short press, on release
    }
    return InputEvent::NONE;
}
