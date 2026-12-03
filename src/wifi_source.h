#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include "telemetry_link.h"

// Receives the relay's MAVLink stream over Wi-Fi and feeds it to the same
// parser the wired radio uses, so the instruments can't tell the difference.
class WifiSource {
public:
    void begin(const char *ssid, uint16_t port); // joins an open network
    void poll(TelemetryLink &link);

private:
    WiFiUDP udp_;
    const char *ssid_ = nullptr;
    uint32_t lastAttemptMs_ = 0;
};
