#pragma once
#include <Arduino.h>
#include "telemetry.h"
#include "settings.h"
#include "alerts.h"
#include "lost.h"

// Web page on the relay unit's own Wi-Fi network (http://mavsphere.local/ or
// http://192.168.4.1/, and it pops up by itself on most phones):
// live instruments, status and settings in any browser.
//
// The web server runs in its own task, because a browser can leave a
// connection half-open and block a web server for seconds; the display and
// the radio must not wait for that. The two sides exchange data through
// small copies guarded by a lock.
//
// Only built into the *_relay environments (RELAY_WIFI).

void webBegin();

// Main loop -> web: call ~10 times a second with the latest state.
void webPublish(const TelemetrySnapshot &d, bool linkAlive, const Settings &s, const AlertState &a, const LastSeen &last);

// Web -> main loop: true once if the page changed the settings (copied to `s`).
bool webTakeSettings(Settings &s);
// True once if the page asked for the maximums to be reset.
bool webTakeResetMax();
