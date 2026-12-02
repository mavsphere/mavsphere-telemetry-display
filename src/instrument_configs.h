#pragma once
#include "gauge_ui.h"
#include "mavlink_link.h"
#include "settings.h"

// Getters: the only per-instrument "logic". They return SI values (m/s, m);
// the gauge multiplies by the unit scale. Ranges are starting points - tune
// them to your aircraft's real flight envelope.

inline float getAirspeed(const TelemetrySnapshot &d) { return d.airspeedMps; }
inline float getGroundspeed(const TelemetrySnapshot &d) { return d.groundspeedMps; }
inline float getAltitude(const TelemetrySnapshot &d) { return d.altRelM; } // height above arm point

inline float getMaxAirspeed(const TelemetrySnapshot &d) { return d.maxAirspeedMps; }
inline float getMaxGroundspeed(const TelemetrySnapshot &d) { return d.maxGroundspeedMps; }
inline float getMaxAltitude(const TelemetrySnapshot &d) { return d.maxAltRelM; }

inline bool vfrValid(const TelemetrySnapshot &d) { return d.vfrHudOk; }
inline bool positionValid(const TelemetrySnapshot &d) { return d.altitudeOk; }  // MAVLink or raw GPS
inline bool groundspeedValid(const TelemetrySnapshot &d) { return d.groundspeedOk; }

// Dial layout per unit: {tickStep, majorEvery}. Labels fall every
// tickStep * majorEvery units, which is why they differ by unit.
inline void speedDial(uint8_t u, int &tick, int &major) {
    switch (u) {
        case SPD_MPH: tick = 2;  major = 10; break; // labels every 20, 0..80
        case SPD_KMH: tick = 5;  major = 4;  break; // every 20, 0..140
        case SPD_KT:  tick = 2;  major = 5;  break; // every 10, 0..70
        default:      tick = 1;  major = 10; break; // every 10, 0..40
    }
}

inline GaugeConfig airspeedConfig(const Settings &s) {
    int t, m; speedDial(s.speedUnit, t, m);
    return GaugeConfig{"AIRSPEED", speedUnitName(s.speedUnit), 0.0f, speedGaugeMax(s.speedUnit),
                       t, m, speedScale(s.speedUnit), getAirspeed, vfrValid, getMaxAirspeed};
}

inline GaugeConfig groundspeedConfig(const Settings &s) {
    int t, m; speedDial(s.speedUnit, t, m);
    return GaugeConfig{"GND SPEED", speedUnitName(s.speedUnit), 0.0f, speedGaugeMax(s.speedUnit),
                       t, m, speedScale(s.speedUnit), getGroundspeed, groundspeedValid, getMaxGroundspeed};
}

inline GaugeConfig altitudeConfig(const Settings &s) {
    bool ft = s.altUnit == ALT_FT;
    return GaugeConfig{"ALTITUDE", altUnitName(s.altUnit), 0.0f, altGaugeMax(s.altUnit),
                       ft ? 50 : 10, ft ? 4 : 5,        // labels every 200 ft / 50 m
                       altScale(s.altUnit), getAltitude, positionValid, getMaxAltitude};
}
