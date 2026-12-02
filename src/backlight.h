#pragma once
#include <Arduino.h>

// Screen brightness 1..5 through a PWM on the backlight pin.
void backlightBegin(uint8_t level);
void backlightSet(uint8_t level);
