#pragma once
#include "telemetry.h"
#include "settings.h"

// What is currently wrong, from the telemetry and the user's thresholds.
struct AlertState {
    bool overspeed = false;
    bool altitude = false;      // above the ceiling
    bool minHeight = false;     // below the floor, having been above it
    bool battery = false;       // any of the three below
    bool battPct = false;
    bool battVolt = false;
    bool battMah = false;
    bool gpsLost = false;       // had a 3D fix, doesn't now
    bool linkWeak = false;      // radio signal below the threshold
    bool linkLost = false;      // link was up earlier this session and has dropped
    bool linkEverSeen = false;

    // memory
    bool heightPrimed = false;  // has climbed above the floor
    bool hadFix = false;
    uint32_t lowVoltSinceMs = 0;
};

// Call at ~10 Hz. Each alert switches on at its threshold and off a little
// the other side of it, so a value hovering at the limit doesn't flicker.
void alertsUpdate(AlertState &a, const TelemetrySnapshot &d, bool linkAlive, const Settings &s);

// The most urgent alert as a short banner ("MIN HEIGHT"), or nullptr.
const char *alertText(const AlertState &a);
