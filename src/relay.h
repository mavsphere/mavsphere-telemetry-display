#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include "espnow_packet.h"

// Turns this board into the field's telemetry relay: it starts a Wi-Fi access
// point and forwards the raw radio bytes it is given, unparsed, two ways:
//   - UDP broadcast on the access point's network (displays, laptops, phones)
//   - ESP-NOW broadcast (any number of displays, with nothing to join)
class Relay {
public:
    // Starts an access point called ssid: open unless a password is given.
    void begin(const char *ssid, uint16_t port, const char *pass = "");
    // Restart the access point with a new name or password (clients rejoin).
    // The ESP-NOW broadcast is not affected by the password.
    void rename(const char *ssid, const char *pass = "");

    // Queue bytes for sending. Sent when the buffer fills or poll() sees 20 ms pass.
    void send(const uint8_t *data, size_t len);
    void poll();

private:
    void flush();
    void beginEspNow();

    WiFiUDP udp_;
    uint16_t port_ = 0;
    uint8_t packet_[ESPNOW_HEADER + ESPNOW_PAYLOAD];
    size_t len_ = 0;            // payload bytes queued after the header
    uint16_t nameHash_ = 0;
    uint8_t seq_ = 0;
    bool espNow_ = false;
    uint32_t lastFlushMs_ = 0;
};
