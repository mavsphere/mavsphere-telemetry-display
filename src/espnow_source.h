#pragma once
#include <Arduino.h>
#include "telemetry_link.h"
#include "espnow_packet.h"

// Receives the relay's ESP-NOW broadcast and feeds it to the same parsers the
// wired radio uses. Nothing to join: it listens on the relay's channel for
// packets carrying the relay's name.
class EspNowSource {
public:
    void begin(const char *relayName);
    void poll(TelemetryLink &link);
    uint32_t packets() const;
    uint32_t lost() const;
};
