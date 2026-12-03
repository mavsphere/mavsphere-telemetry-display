#pragma once
#include <Arduino.h>

// Firmware update over Wi-Fi. Chosen in the settings menu; the unit restarts
// into this mode, which does nothing else: it makes its own password-protected
// access point, serves an upload page and installs the file into the spare
// firmware slot. Any button press, or ten idle minutes, restarts normally.

#define UPDATE_AP_NAME "mavsphere-update"

// Set in flash to ask for update mode at the next start.
#define UPDATE_REQUEST_KEY "upd"

void updateModeBegin();
// Call from loop() instead of everything else.
void updateModeLoop();
bool updateModeActive();
// The password of the update access point (shown on the screen).
const char *updateModePassword();
// The marker compiled into this firmware.
const char *firmwareMarker();
