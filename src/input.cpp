#include "input.h"
#include <Wire.h>

// ESP32-2424S012 wiring.
static constexpr int TOUCH_SDA = 4;
static constexpr int TOUCH_SCL = 5;
static constexpr int TOUCH_RST = 1;
static constexpr int BOOT_PIN  = 9; // don't hold during power-up: enters download mode
static constexpr uint8_t CST816_ADDR = 0x15;

static constexpr uint32_t POLL_MS = 20;
static constexpr uint32_t RELEASE_MS = 80; // must be released this long to re-arm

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

void inputBegin() {
    pinMode(BOOT_PIN, INPUT_PULLUP);

    pinMode(TOUCH_RST, OUTPUT);
    digitalWrite(TOUCH_RST, LOW);
    delay(10);
    digitalWrite(TOUCH_RST, HIGH);
    delay(60);

    Wire.begin(TOUCH_SDA, TOUCH_SCL);
    touchWrite(0xFE, 0x01); // disable auto-sleep so polling keeps working
}

bool inputNextPressed() {
    static uint32_t lastPoll = 0;
    static uint32_t lastDown = 0;
    static bool held = false;

    uint32_t now = millis();
    if (now - lastPoll < POLL_MS) return false;
    lastPoll = now;

    bool down = digitalRead(BOOT_PIN) == LOW || touched();
    if (down) {
        lastDown = now;
        if (!held) {
            held = true;
            return true;
        }
    } else if (held && now - lastDown >= RELEASE_MS) {
        held = false;
    }
    return false;
}
