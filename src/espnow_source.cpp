#include "espnow_source.h"

#if defined(TELEMETRY_VIA_ESPNOW)
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <atomic>

// The receive callback runs in the Wi-Fi task: it only copies into this ring,
// which loop() drains. One writer, one reader.
static constexpr size_t RING = 2048;
static uint8_t ring[RING];
static std::atomic<size_t> head(0), tail(0);
static EspNowFilter filter;

static void onReceive(const uint8_t *mac, const uint8_t *data, int len) {
    const uint8_t *payload;
    size_t n = filter.accept(mac, data, len < 0 ? 0 : (size_t)len, millis(), payload);
    if (!n) return;
    size_t h = head.load(), used = (h + RING - tail.load()) % RING;
    if (n > RING - 1 - used) return; // full: drop the whole packet
    for (size_t i = 0; i < n; i++) ring[(h + i) % RING] = payload[i];
    head.store((h + n) % RING);
}

void EspNowSource::begin(const char *relayName) {
    filter.begin(relayName);
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    esp_wifi_set_channel(ESPNOW_CHANNEL, WIFI_SECOND_CHAN_NONE);
    if (esp_now_init() != ESP_OK) {
        Serial.println("[espnow] failed to start");
        return;
    }
    esp_now_register_recv_cb(onReceive);
}

void EspNowSource::poll(TelemetryLink &link) {
    size_t t = tail.load(), h = head.load();
    while (t != h) {
        link.feedByte(ring[t]);
        t = (t + 1) % RING;
    }
    tail.store(t);
}

uint32_t EspNowSource::packets() const { return filter.packets(); }
uint32_t EspNowSource::lost() const { return filter.lost(); }
#endif
