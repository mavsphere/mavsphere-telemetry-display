#pragma once
#include <Arduino.h>
#include "alerts.h"
#include "telemetry.h"
#include "settings.h"

// An ACTIVE buzzer or a vibration motor (through a transistor) on one pin, so
// alerts reach you while your eyes are on the aircraft. Enabled when the build
// defines BUZZER_PIN (the T-Display builds do: GPIO32); otherwise every call
// does nothing.
//
// Patterns (one beep unit is 100 ms):
//   overspeed       rapid beeps
//   minimum height  long-short, fast
//   altitude        two beeps every 1.5 s
//   low battery     three beeps every 4 s
//   GPS lost        one long beep every 3 s
//   weak signal     one short beep every 3 s
//   link lost       two long beeps every 5 s
// Vario (optional): short beeps that quicken with climb rate; a long tone in
// strong sink. Alerts take priority.
void buzzerBegin();
void buzzerUpdate(const AlertState &a, const TelemetrySnapshot &d, bool linkAlive, const Settings &s);

// The pattern logic on its own (also used by the tests): should the output be on?
bool buzzerOutput(const AlertState &a, const TelemetrySnapshot &d, bool linkAlive, const Settings &s, uint32_t nowMs);
