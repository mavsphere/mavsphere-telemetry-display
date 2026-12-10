// Prints the voltage on every ADC-capable pin of the ESP32-C3 (GPIO0..GPIO5)
// once a second. Nothing else is started, so the display stays dark.
//
// A pin wired to the battery through a divider reads roughly half to a third
// of the battery voltage (about 1.3-2.1 V for a 3.2-4.2 V cell) and moves when
// you plug and unplug the battery or USB. Pins that are idle outputs or
// floating read 0, ~3300 or noise.
#include <Arduino.h>

static const uint8_t PINS[] = {0, 1, 2, 3, 4, 5};

void setup() {
    Serial.begin(115200);
    delay(1500);
    for (uint8_t p : PINS) analogSetPinAttenuation(p, ADC_11db);
    Serial.println("pin voltages in mV (GPIO0..GPIO5)");
}

void loop() {
    static uint32_t n = 0;
    Serial.printf("#%lu", (unsigned long)n++);
    for (uint8_t p : PINS) {
        uint32_t sum = 0;
        for (int i = 0; i < 16; i++) sum += analogReadMilliVolts(p);
        Serial.printf("  IO%u=%4lu", p, (unsigned long)(sum / 16));
    }
    Serial.println();
    delay(1000);
}
