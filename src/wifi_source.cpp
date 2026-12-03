#include "wifi_source.h"
#include "wifi_config.h"

static const char *password() { return sizeof(TELEMETRY_WIFI_PASS) > 1 ? TELEMETRY_WIFI_PASS : nullptr; }

void WifiSource::begin(const char *ssid, uint16_t port) {
    ssid_ = ssid;
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid_, password());
    udp_.begin(port);
}

void WifiSource::poll(TelemetryLink &link) {
    // Retry without blocking, so the display keeps drawing "NO LINK".
    if (WiFi.status() != WL_CONNECTED) {
        uint32_t now = millis();
        if (now - lastAttemptMs_ > 5000) {
            lastAttemptMs_ = now;
            WiFi.disconnect();
            WiFi.begin(ssid_, password());
        }
        return;
    }

    static uint8_t buf[512];
    while (udp_.parsePacket() > 0) {
        int len = udp_.read(buf, sizeof(buf));
        for (int i = 0; i < len; i++) link.feedByte(buf[i]);
    }
}
