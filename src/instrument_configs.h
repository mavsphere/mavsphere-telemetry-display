#pragma once
#include "gauge_ui.h"
#include "mavlink_link.h"

// Value-getter functions — the only per-instrument "logic". Adjust units
// here if you'd rather see km/h instead of m/s, feet instead of metres,
// etc. Ranges (min/max/ticks) are starting points — tune to whatever's
// realistic for RoadRunner's actual flight envelope once you've flown it
// a bit and know real numbers.

inline float getAirspeed(const TelemetrySnapshot &d) { return d.airspeedMps; }
inline float getGroundspeed(const TelemetrySnapshot &d) { return d.groundspeedMps; }
inline float getAltitude(const TelemetrySnapshot &d) { return d.altRelM; } // height above arm point

inline bool vfrValid(const TelemetrySnapshot &d) { return d.vfrHudOk; }
inline bool positionValid(const TelemetrySnapshot &d) { return d.positionOk; }

inline GaugeConfig airspeedConfig() {
    return GaugeConfig{
        "AIRSPEED", "m/s",
        0.0f, 40.0f,    // PLACEHOLDER range - tune to your stall/cruise/Vne
        1, 10,            // tick every 1, label every 10
        getAirspeed,
        vfrValid
    };
}

inline GaugeConfig groundspeedConfig() {
    return GaugeConfig{
        "GND SPEED", "m/s",
        0.0f, 40.0f,    // PLACEHOLDER range
        1, 10,            // tick every 1, label every 10
        getGroundspeed,
        vfrValid
    };
}

inline GaugeConfig altitudeConfig() {
    return GaugeConfig{
        "ALTITUDE", "m",
        0.0f, 300.0f,    // PLACEHOLDER range - tune to your site
        10, 5,            // tick every 10, label every 50
        getAltitude,
        positionValid
    };
}
