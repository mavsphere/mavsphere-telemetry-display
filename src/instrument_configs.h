#pragma once
#include "gauge_ui.h"
#include "mavlink_link.h"

// Getters: the only per-instrument "logic". Ranges (min/max/ticks) are
// starting points - tune them to your aircraft's real flight envelope.

inline float getAirspeed(const TelemetrySnapshot &d) { return d.airspeedMps; }
inline float getGroundspeed(const TelemetrySnapshot &d) { return d.groundspeedMps; }
inline float getAltitude(const TelemetrySnapshot &d) { return d.altRelM; } // height above arm point

inline float getMaxAirspeed(const TelemetrySnapshot &d) { return d.maxAirspeedMps; }
inline float getMaxGroundspeed(const TelemetrySnapshot &d) { return d.maxGroundspeedMps; }
inline float getMaxAltitude(const TelemetrySnapshot &d) { return d.maxAltRelM; }

inline bool vfrValid(const TelemetrySnapshot &d) { return d.vfrHudOk; }
inline bool positionValid(const TelemetrySnapshot &d) { return d.positionOk; }

inline GaugeConfig airspeedConfig() {
    return GaugeConfig{"AIRSPEED", "m/s", 0.0f, 40.0f,   // PLACEHOLDER range
                       1, 10,                            // tick every 1, label every 10
                       getAirspeed, vfrValid, getMaxAirspeed};
}

inline GaugeConfig groundspeedConfig() {
    return GaugeConfig{"GND SPEED", "m/s", 0.0f, 40.0f,  // PLACEHOLDER range
                       1, 10,
                       getGroundspeed, vfrValid, getMaxGroundspeed};
}

inline GaugeConfig altitudeConfig() {
    return GaugeConfig{"ALTITUDE", "m", 0.0f, 300.0f,    // PLACEHOLDER range
                       10, 5,                            // tick every 10, label every 50
                       getAltitude, positionValid, getMaxAltitude};
}
