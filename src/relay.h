#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>

// Turns this board into the field's telemetry relay: it starts a Wi-Fi access
// point and forwards the raw MAVLink bytes it is given over UDP, unparsed.
// Instruments, a laptop or a ground station join the network and listen.
class Relay {
public:
    // Starts an open (no password) access point called ssid.
    void begin(const char *ssid, uint16_t port);
    // Restart the access point under a new name (clients rejoin by name).
    void rename(const char *ssid);

    // Queue bytes for sending. Sent when the buffer fills or poll() sees 20 ms pass.
    void send(const uint8_t *data, size_t len);
    void poll();

private:
    void flush();

    WiFiUDP udp_;
    uint16_t port_ = 0;
    uint8_t buf_[256];
    size_t len_ = 0;
    uint32_t lastFlushMs_ = 0;
};
