#pragma once
#include <Arduino.h>
#include "alerts.h"

// Addressable LED strip (WS2812 / NeoPixel) for alerts you can see from the
// corner of your eye. Enabled when the build defines LED_PIN (the T-Display
// builds do: GPIO27, 8 LEDs); otherwise every call does nothing.
//
//   overspeed        all red, fast flash
//   minimum height   all blue, fast flash
//   altitude         all magenta, flash
//   low battery      all yellow, slow flash
//   GPS lost         all cyan, slow flash
//   weak signal      all white, slow flash
//   link lost        amber, alternating halves (only after the link was up)
void ledsBegin(uint8_t level);
void ledsSetLevel(uint8_t level);       // 0 = off, 1..5
void ledsPreview(uint32_t ms);          // all green for a moment (brightness check)
void ledsUpdate(const AlertState &a);   // call every loop; never blocks
