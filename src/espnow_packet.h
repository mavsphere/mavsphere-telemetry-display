#pragma once
#include <Arduino.h>

// The relay's ESP-NOW broadcast: the same raw radio bytes as the Wi-Fi stream,
// in packets with a small header so receivers can ignore other ESP-NOW traffic
// and other relays on the field.
//
//   'M' 'V' version sequence name-hash(2, LE) then up to 244 bytes
constexpr uint8_t ESPNOW_CHANNEL = 6; // the relay's access point channel
constexpr size_t ESPNOW_HEADER = 6;
constexpr size_t ESPNOW_PAYLOAD = 250 - ESPNOW_HEADER;
constexpr uint8_t ESPNOW_VERSION = 1;

inline uint16_t espnowNameHash(const char *name) { // FNV-1a, folded to 16 bits
    uint32_t h = 2166136261u;
    for (; *name; name++) { h ^= (uint8_t)*name; h *= 16777619u; }
    return (uint16_t)(h ^ (h >> 16));
}

inline void espnowHeader(uint8_t *p, uint8_t seq, uint16_t hash) {
    p[0] = 'M'; p[1] = 'V'; p[2] = ESPNOW_VERSION; p[3] = seq;
    p[4] = (uint8_t)hash; p[5] = (uint8_t)(hash >> 8);
}

// Receiver side: accepts packets for one relay name, and sticks to one sender
// (two relays with the same name must not be mixed) until it goes quiet.
class EspNowFilter {
public:
    void begin(const char *name) { hash_ = espnowNameHash(name); }
    // Returns the payload length (and sets `payload`), or 0 to ignore.
    size_t accept(const uint8_t *mac, const uint8_t *data, size_t len, uint32_t nowMs, const uint8_t *&payload) {
        if (len <= ESPNOW_HEADER || data[0] != 'M' || data[1] != 'V' || data[2] != ESPNOW_VERSION) return 0;
        if ((uint16_t)(data[4] | (data[5] << 8)) != hash_) return 0;
        bool same = have_ && memcmp(mac, mac_, 6) == 0;
        if (have_ && !same && nowMs - lastMs_ < 3000) return 0;
        if (same && nowMs - lastMs_ < 3000) lost_ += (uint8_t)(data[3] - seq_ - 1);
        memcpy(mac_, mac, 6);
        have_ = true;
        lastMs_ = nowMs;
        seq_ = data[3];
        packets_++;
        payload = data + ESPNOW_HEADER;
        return len - ESPNOW_HEADER;
    }
    uint32_t packets() const { return packets_; }
    uint32_t lost() const { return lost_; }

private:
    uint16_t hash_ = 0;
    uint8_t mac_[6] = {0};
    bool have_ = false;
    uint8_t seq_ = 0;
    uint32_t lastMs_ = 0, packets_ = 0, lost_ = 0;
};
