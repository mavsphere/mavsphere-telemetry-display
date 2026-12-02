#include "relay.h"

// The access point's default network is 192.168.4.0/24.
static const IPAddress BROADCAST_IP(192, 168, 4, 255);

void Relay::begin(const char *ssid, const char *password, uint16_t port) {
    port_ = port;
    WiFi.mode(WIFI_AP);
    bool ok = WiFi.softAP(ssid, password, 6);  // fixed channel 6, 2.4 GHz
    Serial.printf("[relay] softAP '%s' %s, IP %s\n", ssid, ok ? "started" : "FAILED (password must be 8-63 chars)",
                  WiFi.softAPIP().toString().c_str());
    udp_.begin(port_);
}

void Relay::flush() {
    if (len_ == 0) return;
    udp_.beginPacket(BROADCAST_IP, port_);
    udp_.write(buf_, len_);
    udp_.endPacket();
    len_ = 0;
}

void Relay::send(const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        if (len_ == sizeof(buf_)) flush();
        buf_[len_++] = data[i];
    }
}

void Relay::poll() {
    uint32_t now = millis();
    if (now - lastFlushMs_ >= 20) {
        lastFlushMs_ = now;
        flush();
    }
}
