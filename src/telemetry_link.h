#pragma once
#include <Arduino.h>
#include "parsers.h"

// Takes raw bytes (from the radio's UART, or from Wi-Fi), runs the protocol
// parsers over them and keeps the vehicle state.
//
// In Auto mode every protocol is decoded all the time. MAVLink (16-bit CRC)
// and NMEA are believed immediately. CRSF, LTM and S.Port only have 8-bit
// checks, so they must deliver several good frames first, and are ignored
// while MAVLink or NMEA is arriving. Choosing a protocol in the settings
// skips all that and listens to it alone.
class TelemetryLink {
public:
    // uartPort: the HardwareSerial wired to the radio.
    void begin(HardwareSerial &uartPort, uint32_t baud, int rxPin, int txPin);
    // Change speed, or the signal's inversion (S.Port), without restarting.
    void configure(uint32_t baud, uint8_t protocol);
    // SRC_NONE = detect automatically.
    void setProtocol(uint8_t protocol);

    // Call every loop() iteration. Non-blocking.
    void poll();

    // Opt-in: ask a MAVLink flight controller, over the UART's TX pin, for any
    // message the display needs that is not arriving. Off, nothing is ever sent.
    void setAskStreams(bool on) { askStreams_ = on; }
    uint32_t requestsSent() const { return mavlink_.requestsSent(); }
    uint32_t requestsAccepted() const { return mavlink_.requestsAccepted(); }

    // Where to write MAVLink stream diagnostics; nullptr (the default) is silent.
    void setLog(MavlinkParser::LogLine log) { mavlink_.setLog(log); }

    // Called with each chunk of raw bytes from the UART, before parsing, so a
    // relay can forward them unchanged.
    using ByteTap = void (*)(const uint8_t *data, size_t len);
    void setTap(ByteTap tap) { tap_ = tap; }

    void feedByte(uint8_t c);

    void resetMax() { store_.resetMax(); }
    const TelemetrySnapshot &data(uint32_t staleAfterMs = 2000) { return store_.data(staleAfterMs); }
    // True if the vehicle has been heard recently. Grey out the display if not.
    bool isLinkAlive(uint32_t staleAfterMs = 2000) const { return store_.isLinkAlive(staleAfterMs); }

private:
    bool accept(uint8_t src);
    void startUart(uint32_t baud, bool invert);

    HardwareSerial *uart_ = nullptr;
    int rxPin_ = -1, txPin_ = -1;
    uint32_t baud_ = 0;
    bool invert_ = false;
    ByteTap tap_ = nullptr;
    uint8_t protocol_ = SRC_NONE;
    bool askStreams_ = false;

    TelemetryStore store_;
    MavlinkParser mavlink_;
    NmeaSource nmea_;
    CrsfParser crsf_;
    LtmParser ltm_;
    SportParser sport_;

    uint32_t strongMs_ = 0;      // last MAVLink or NMEA
    bool strongSeen_ = false;
    uint8_t locked_ = SRC_NONE;  // the weak protocol being believed
    uint32_t lockedMs_ = 0;
    uint8_t count_[SRC_COUNT] = {0};
    uint32_t countMs_[SRC_COUNT] = {0}; // start of each candidate's window
};
