#pragma once
#include <Arduino.h>

// What every screen, alert and the web page reads. It knows nothing about any
// protocol: parsers hand values to TelemetryStore, which fills this in.

// Where data comes from. Also the choices of the "Protocol" setting (SRC_NONE
// there means "detect automatically").
enum TelemetrySourceId : uint8_t { SRC_NONE, SRC_MAVLINK, SRC_NMEA, SRC_CRSF, SRC_LTM, SRC_SPORT, SRC_COUNT };

inline const char *sourceName(uint8_t s) {
    static const char *n[SRC_COUNT] = {"Auto", "MAVLink", "NMEA GPS", "CRSF/ELRS", "LTM", "FrSky S.Port"};
    return n[s < SRC_COUNT ? s : 0];
}

constexpr size_t MODE_TEXT_MAX = 16;

struct TelemetrySnapshot {
    uint8_t source = SRC_NONE;  // the protocol keeping the link alive

    float rollDeg = 0;
    float pitchDeg = 0;
    float airspeedMps = 0;
    float groundspeedMps = 0;
    float altMslM = 0;          // above sea level
    float altRelM = 0;          // height above the arm (or start) point
    float climbMps = 0;

    // Highest values since power-up or the last reset. NAN until seen.
    float maxAirspeedMps = NAN;
    float maxGroundspeedMps = NAN;
    float maxAltRelM = NAN;

    // True while that value is arriving.
    bool attitudeOk = false;
    bool airspeedOk = false;
    bool groundspeedOk = false;
    bool altitudeOk = false;
    bool climbOk = false;

    // ---- Vehicle state ----
    bool heartbeatSeen = false; // MAVLink autopilot heartbeat
    bool heartbeatOk = false;
    char modeText[MODE_TEXT_MAX] = {0}; // flight mode name, "" if unknown
    bool armedKnown = false;    // some sources (bare GPS, S.Port) can't tell
    bool armed = false;
    uint32_t flightTimeS = 0;   // time armed; if arming is unknown, time spent moving

    // ---- Battery ----
    float battV = NAN;
    float battA = NAN;
    int8_t battPct = -1;        // -1 = unknown
    float battUsedMah = NAN;
    float battMinV = NAN;       // lowest voltage seen
    uint8_t cellCount = 0;      // 0 = no per-cell data
    float cellMinV = NAN;       // weakest cell now
    float battTempC = NAN;
    bool sysOk = false;         // battery data arriving

    // ---- GPS ----
    uint8_t gpsFix = 0;         // 0 none, 1 no fix, 2 2D, 3 3D, 4 DGPS, 5/6 RTK
    uint8_t sats = 255;         // 255 = unknown
    float hdop = NAN;
    bool haveGps = false;       // any GPS status ever seen
    bool gpsOk = false;

    // ---- Radio link ----
    int8_t linkPct = -1;        // weakest direction, 0..100, -1 = unknown
    int8_t rssiPct = -1;        // local
    int8_t remRssiPct = -1;     // remote, -1 if the protocol has one figure only
    bool radioOk = false;

    // ---- Position and home ----
    int32_t latE7 = 0, lonE7 = 0;
    float hdgDeg = NAN;
    bool havePos = false;
    bool posOk = false;         // position arriving
    bool homeSet = false;       // home = where it armed (or the first 3D fix before that)
    int32_t homeLatE7 = 0, homeLonE7 = 0;
    float homeDistM = NAN;      // aircraft to home
    float homeBearingDeg = NAN; // direction from the aircraft to home, 0..360 true

    // ---- Flight totals (cleared by "Reset max values") ----
    float tripM = 0;            // distance travelled
    float maxHomeDistM = NAN;
    float maxClimbMps = NAN;
    float maxSinkMps = NAN;     // fastest descent, positive number
};
