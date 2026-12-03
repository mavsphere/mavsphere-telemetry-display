#pragma once
#include "gauge_ui.h"
#include "telemetry.h"
#include "settings.h"
#include "ranges.h"

// Getters: the only per-instrument "logic". They return SI values (m/s, m);
// the gauge multiplies by the unit scale. Dial ranges come from ranges.cpp and
// the settings.

inline float getAirspeed(const TelemetrySnapshot &d) { return d.airspeedMps; }
inline float getGroundspeed(const TelemetrySnapshot &d) { return d.groundspeedMps; }
inline float getAltitude(const TelemetrySnapshot &d) { return d.altRelM; } // height above arm point

inline float getMaxAirspeed(const TelemetrySnapshot &d) { return d.maxAirspeedMps; }
inline float getMaxGroundspeed(const TelemetrySnapshot &d) { return d.maxGroundspeedMps; }
inline float getMaxAltitude(const TelemetrySnapshot &d) { return d.maxAltRelM; }

inline bool airspeedValid(const TelemetrySnapshot &d) { return d.airspeedOk; }
inline bool altitudeValid(const TelemetrySnapshot &d) { return d.altitudeOk; }
inline bool groundspeedValid(const TelemetrySnapshot &d) { return d.groundspeedOk; }

inline GaugeConfig airspeedConfig(const Settings &s, const TelemetrySnapshot &d) {
    DialRange r = speedDialRange(s, d.maxAirspeedMps);
    return GaugeConfig{"AIRSPEED", speedUnitName(s.speedUnit), 0.0f, r.max, r.tick, r.majorEvery,
                       speedScale(s.speedUnit), getAirspeed, airspeedValid, getMaxAirspeed};
}

inline GaugeConfig groundspeedConfig(const Settings &s, const TelemetrySnapshot &d) {
    DialRange r = speedDialRange(s, d.maxGroundspeedMps);
    return GaugeConfig{"GND SPEED", speedUnitName(s.speedUnit), 0.0f, r.max, r.tick, r.majorEvery,
                       speedScale(s.speedUnit), getGroundspeed, groundspeedValid, getMaxGroundspeed};
}

inline GaugeConfig altitudeConfig(const Settings &s, const TelemetrySnapshot &d) {
    DialRange r = altDialRange(s, d.maxAltRelM);
    return GaugeConfig{"ALTITUDE", altUnitName(s.altUnit), 0.0f, r.max, r.tick, r.majorEvery,
                       altScale(s.altUnit), getAltitude, altitudeValid, getMaxAltitude};
}
