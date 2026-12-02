#pragma once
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

    // Forget the recorded maximums.
    void resetMax();

    const TelemetrySnapshot &data(uint32_t staleAfterMs = 2000);

    // True if we've heard the autopilot's heartbeat recently. Use this to grey
    // out / flag the display rather than showing stale numbers as if live.
    bool isLinkAlive(uint32_t staleAfterMs = 2000) const;

private:
    HardwareSerial *uart_ = nullptr;
    TelemetrySnapshot snapshot_;
    ByteTap tap_ = nullptr;
};
