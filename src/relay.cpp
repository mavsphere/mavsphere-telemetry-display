#include "relay.h"
#include <esp_now.h>
#include <esp_wifi.h>

// The access point's default network is 192.168.4.0/24.
static const IPAddress BROADCAST_IP(192, 168, 4, 255);
static const uint8_t BROADCAST_MAC[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

void Relay::begin(const char *ssid, uint16_t port, const char *pass) {
    port_ = port;
    WiFi.mode(WIFI_AP);
    rename(ssid, pass);
    udp_.begin(port_);
    beginEspNow();
}

void Relay::beginEspNow() {
    if (esp_now_init() != ESP_OK) {
        Serial.println("[relay] ESP-NOW failed to start");
        return;
    }
    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, BROADCAST_MAC, 6);
    peer.channel = 0; // whatever the access point is on
    peer.ifidx = WIFI_IF_AP;
    peer.encrypt = false;
    espNow_ = esp_now_add_peer(&peer) == ESP_OK;
    Serial.printf("[relay] ESP-NOW broadcast %s\n", espNow_ ? "on" : "FAILED");
}

void Relay::rename(const char *ssid, const char *pass) {
    nameHash_ = espnowNameHash(ssid);
    bool secured = pass && pass[0];
    bool ok = WiFi.softAP(ssid, secured ? pass : nullptr, ESPNOW_CHANNEL); // fixed 2.4 GHz channel
    Serial.printf("[relay] %s softAP '%s' %s, IP %s\n", secured ? "WPA2" : "open", ssid, ok ? "started" : "FAILED",
                  WiFi.softAPIP().toString().c_str());
}

void Relay::flush() {
    if (len_ == 0) return;
    udp_.beginPacket(BROADCAST_IP, port_);
    udp_.write(packet_ + ESPNOW_HEADER, len_);
    udp_.endPacket();
    if (espNow_) {
        espnowHeader(packet_, seq_++, nameHash_);
        esp_now_send(BROADCAST_MAC, packet_, ESPNOW_HEADER + len_); // if the queue is full, drop it
    }
    len_ = 0;
}

void Relay::send(const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        if (len_ == ESPNOW_PAYLOAD) flush();
        packet_[ESPNOW_HEADER + len_++] = data[i];
    }
}

void Relay::poll() {
    uint32_t now = millis();
    if (now - lastFlushMs_ >= 20) {
        lastFlushMs_ = now;
        flush();
    }
}
