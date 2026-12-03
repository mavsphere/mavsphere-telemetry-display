#pragma once
#include <Arduino.h>

// Decides when to ask the flight controller for a message the display needs.
// It only asks for what is not arriving, so stream rates already set up (by
// SRx_ parameters or a ground station) are left alone.
//
// Pure timing logic: the MAVLink framing is in parser_mavlink.cpp.
struct WantedStream {
    uint32_t msgId;
    uint32_t intervalUs; // the rate asked for
    const char *name;
};

class StreamAsker {
public:
    static constexpr int COUNT = 6;
    static const WantedStream WANTED[COUNT];

    // The autopilot's heartbeat, and any message from it.
    void heartbeat(uint32_t nowMs);
    void saw(uint32_t msgId, uint32_t nowMs);

    // The index into WANTED to ask for now, or -1.
    int due(uint32_t nowMs);

    // True while the autopilot's heartbeat is being heard.
    bool linked(uint32_t nowMs) const;
    // How many of WANTED[i] have arrived since the last call, for the log.
    uint32_t takeCount(int i);

private:
    bool linked_ = false;
    uint32_t heartbeatMs_ = 0;
    uint32_t sinceMs_ = 0;       // when the link came up
    uint32_t sentMs_ = 0;        // the last request of any kind
    bool sent_ = false;
    uint32_t seenMs_[COUNT] = {0};
    uint32_t askedMs_[COUNT] = {0};
    uint8_t tries_[COUNT] = {0}; // requests since it was last seen
    bool seen_[COUNT] = {false};
    uint32_t arrived_[COUNT] = {0};
};
