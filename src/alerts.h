#pragma once
#include "mavlink_link.h"
#include "settings.h"

// What is currently wrong, from the telemetry and the user's thresholds.
struct AlertState {
    bool overspeed = false;
    bool altitude = false;
    bool battery = false;
    bool linkLost = false;      // link was up earlier this session and has dropped
    bool linkEverSeen = false;
};

// Call at ~10 Hz. Each alert switches on at its threshold and off a little
// below it, so a value hovering at the limit doesn't flicker.
void alertsUpdate(AlertState &a, const TelemetrySnapshot &d, bool linkAlive, const Settings &s);
