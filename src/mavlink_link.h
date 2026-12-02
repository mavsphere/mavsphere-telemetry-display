#pragma once
#include "nmea.h"
#include <Arduino.h>

// Live telemetry snapshot, updated as MAVLink packets arrive.
// Mirrors the fields mavsphere-mav-agent already tracks (see
// pkg/mavlink/mavlink.go: Attitude, GroundSpeed, GPS.Alt) so this
// instrument reads consistently with the rest of MavSphere.
struct TelemetrySnapshot {
    float rollDeg   = 0;
    float pitchDeg  = 0;
    float airspeedMps  = 0;   // VFR_HUD.airspeed
    float groundspeedMps = 0; // VFR_HUD.groundspeed
    float altMslM   = 0;      // GLOBAL_POSITION_INT.alt (mm -> m)
    float altRelM   = 0;      // GLOBAL_POSITION_INT.relative_alt (mm -> m) — height above home/arm point
    float climbMps  = 0;      // VFR_HUD.climb

    // Highest values since power-up or the last resetMax(). NAN until seen.
    float maxAirspeedMps    = NAN;
    float maxGroundspeedMps = NAN;
    float maxAltRelM        = NAN;

    uint32_t lastAttitudeMs = 0;
    uint32_t lastVfrHudMs   = 0;
    uint32_t lastPosMs      = 0;

    // False until that message has arrived, and again once it stops arriving.
    // Set by MavlinkLink::data().
    bool attitudeOk = false;
    bool vfrHudOk   = false;
    bool positionOk = false;

    bool heartbeatSeen = false;
    uint32_t lastHeartbeatMs = 0;
    bool heartbeatOk = false;   // autopilot heartbeat arriving now

    // ---- Raw NMEA GPS (a GPS module's serial output passed through the radio) ----
    // For aircraft with no flight controller. Gives ground speed, altitude
    // above the starting point, position and climb rate, but no airspeed
    // or attitude.
    uint32_t lastNmeaMs = 0;      // any valid sentence
    uint32_t lastNmeaSpeedMs = 0;
    uint32_t lastNmeaAltMs = 0;
    bool nmeaOk = false;          // GPS sentences arriving now

    // What each instrument can show, whichever source it came from.
    bool groundspeedOk = false;   // VFR_HUD or NMEA speed
    bool altitudeOk = false;      // MAVLink position or NMEA altitude
    bool climbOk = false;

    // ---- Vehicle state (HEARTBEAT) ----
    uint8_t mavType = 0;        // MAV_TYPE: plane, copter, rover...
    uint32_t customMode = 0;    // ArduPilot flight mode number
    bool armed = false;
    uint32_t armedAtMs = 0;
    uint32_t flightTimeS = 0;   // since arming; frozen at disarm

    // ---- Battery (SYS_STATUS; needs the FC's SRx_EXT_STAT stream) ----
    float battV = NAN;          // volts
    float battA = NAN;          // amps
    int8_t battPct = -1;        // -1 = unknown
    uint32_t lastSysMs = 0;
    bool sysOk = false;

    // ---- GPS (GPS_RAW_INT; also SRx_EXT_STAT) ----
    uint8_t gpsFix = 0;         // 0 none, 1 no fix, 2 2D, 3 3D, 4 DGPS, 5/6 RTK
    uint8_t sats = 255;         // 255 = unknown
    float hdop = NAN;
    uint32_t lastGpsMs = 0;
    bool gpsOk = false;

    // ---- Radio link quality (RADIO_STATUS from the telemetry radio) ----
    uint8_t rssi = 0;           // local, 0..254
    uint8_t remRssi = 0;        // remote, 0..254
    uint32_t lastRadioMs = 0;
    bool radioOk = false;

    // ---- Position and home ----
    int32_t latE7 = 0, lonE7 = 0;
    uint16_t hdgCdeg = 65535;   // heading, centidegrees; 65535 = unknown
    bool havePos = false;
    bool homeSet = false;       // home = where it armed (or the first 3D fix before that)
    int32_t homeLatE7 = 0, homeLonE7 = 0;
    float homeDistM = NAN;      // aircraft to home
    float homeBearingDeg = NAN; // direction from the aircraft to home, 0..360 true
};

class MavlinkLink {
public:
    // uartPort: the HardwareSerial instance wired to the ground LoRa radio's
    // UART pins (NOT the USB/CP2102 side — wire GPIO-to-GPIO direct to the
    // radio's JST-GH UART pins). baud must match the radio's configured
    // UART baud rate (module default 57600) AND the FC's SERIALx_BAUD param.
    void begin(HardwareSerial &uartPort, uint32_t baud, int rxPin, int txPin);

    // Call every loop() iteration. Non-blocking — drains whatever bytes
    // are waiting and updates `data` as complete MAVLink messages parse.
    void poll();

    // Called with each chunk of raw bytes read from the UART, before parsing,
    // so a relay can forward them unchanged.
    using ByteTap = void (*)(const uint8_t *data, size_t len);
    void setTap(ByteTap tap) { tap_ = tap; }

    // Feed one raw byte to the parser (used by poll() and the Wi-Fi source).
    void feedByte(uint8_t c);

    // Forget the recorded maximums. For a raw NMEA GPS this also zeroes the
    // altitude at the current height and moves home to the current position.
    void resetMax();

    // Change the serial speed without restarting.
    void setBaud(uint32_t baud);

    const TelemetrySnapshot &data(uint32_t staleAfterMs = 2000);

    // True if we've heard the autopilot's heartbeat, or valid NMEA GPS
    // sentences, recently. Use this to grey out / flag the display rather than
    // showing stale numbers as if live.
    bool isLinkAlive(uint32_t staleAfterMs = 2000) const;

private:
    void setHome();
    void updateHomeVector();
    void handleNmea(NmeaEvent e);

    HardwareSerial *uart_ = nullptr;
    TelemetrySnapshot snapshot_;
    ByteTap tap_ = nullptr;

    NmeaParser nmea_;
    bool nmeaBaselineSet_ = false;
    double nmeaBaselineM_ = 0;     // altitude above sea level that counts as zero
    double nmeaAltMslM_ = 0;       // latest altitude above sea level
    double nmeaPrevAltM_ = 0;
    uint32_t nmeaPrevAltMs_ = 0;
    bool nmeaClimbPrimed_ = false;
};
