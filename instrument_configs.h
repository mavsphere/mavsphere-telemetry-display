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

inline GaugeConfig airspeedConfig() {
    return GaugeConfig{
        "AIRSPEED", "m/s",
        0.0f, 40.0f,     // PLACEHOLDER range — tune to your stall/cruise/Vne
        10,               // major tick every 10 m/s
        40,               // 40 minor ticks total (1 per unit across the range)
        getAirspeed
    };
}

inline GaugeConfig groundspeedConfig() {
    return GaugeConfig{
        "GND SPEED", "m/s",
        0.0f, 40.0f,      // PLACEHOLDER range
        10,
        40,
        getGroundspeed
    };
}

inline GaugeConfig altitudeConfig() {
    return GaugeConfig{
        "ALTITUDE", "m",
        0.0f, 300.0f,     // PLACEHOLDER range — tune to your site's realistic ceiling
        50,
        30,
        getAltitude
    };
}
