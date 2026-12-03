#include "parsers.h"
#include <string.h>

enum : uint8_t {
    CRSF_GPS = 0x02, CRSF_VARIO = 0x07, CRSF_BATTERY = 0x08, CRSF_BARO = 0x09, CRSF_AIRSPEED = 0x0A,
    CRSF_LINK = 0x14, CRSF_ATTITUDE = 0x1E, CRSF_MODE = 0x21,
};

uint8_t CrsfParser::crc8(const uint8_t *d, size_t n) {
    uint8_t crc = 0;
    while (n--) {
        crc ^= *d++;
        for (int i = 0; i < 8; i++) crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0xD5) : (uint8_t)(crc << 1);
    }
    return crc;
}

static bool isAddress(uint8_t c) { return c == 0xC8 || c == 0xEA || c == 0xEC || c == 0xEE; }

// `len` is the frame's length byte: type + payload + CRC.
static bool plausible(uint8_t type, uint8_t len) {
    uint8_t p = len - 2;
    switch (type) {
        case CRSF_GPS:      return p == 15;
        case CRSF_VARIO:    return p == 2;
        case CRSF_BATTERY:  return p == 8;
        case CRSF_BARO:     return p >= 2 && p <= 4;
        case CRSF_AIRSPEED: return p == 2;
        case CRSF_LINK:     return p == 10;
        case CRSF_ATTITUDE: return p == 6;
        case CRSF_MODE:     return p >= 1 && p <= 20;
        default:            return false;
    }
}

// Keeps a small window and slides it one byte at a time past anything that
// isn't a good frame, so a false start can't swallow a real one.
bool CrsfParser::feed(uint8_t c) {
    if (len_ == sizeof(buf_)) len_ = 0;
    buf_[len_++] = c;
    while (len_ > 0) {
        bool bad = !isAddress(buf_[0]);
        if (!bad && len_ >= 2) bad = buf_[1] < 3 || buf_[1] > 22;
        if (!bad && len_ >= 3) bad = !plausible(buf_[2], buf_[1]);
        if (!bad) {
            if (len_ < 2 || len_ < buf_[1] + 2) return false; // need more
            uint8_t total = buf_[1] + 2;
            if (crc8(buf_ + 2, buf_[1] - 1) == buf_[total - 1]) {
                frameLen_ = buf_[1] - 1;
                memcpy(frame_, buf_ + 2, frameLen_);
                len_ -= total;
                memmove(buf_, buf_ + total, len_);
                return true;
            }
        }
        memmove(buf_, buf_ + 1, --len_);
    }
    return false;
}

static uint16_t be16(const uint8_t *p) { return (uint16_t)((p[0] << 8) | p[1]); }
static int16_t bes16(const uint8_t *p) { return (int16_t)be16(p); }
static uint32_t be24(const uint8_t *p) { return ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2]; }
static int32_t be32(const uint8_t *p) { return (int32_t)(((uint32_t)be16(p) << 16) | be16(p + 2)); }

void CrsfParser::apply(TelemetryStore &store) {
    const uint8_t *p = frame_ + 1;
    uint8_t n = frameLen_ - 1;
    uint8_t type = frame_[0];

    // Link statistics come from the radio itself, so they don't show that the
    // vehicle's flight controller is talking.
    if (type != CRSF_LINK) store.alive(SRC_CRSF);

    switch (type) {
        case CRSF_GPS: {
            int32_t lat = be32(p), lon = be32(p + 4);
            float speed = be16(p + 8) / 36.0f;          // km/h * 10
            float course = be16(p + 10) / 100.0f;
            float alt = (float)be16(p + 12) - 1000.0f;  // metres, offset 1000
            uint8_t sats = p[14];
            bool fix = sats >= 5 && (lat != 0 || lon != 0); // the frame carries no fix type
            store.gps(PRI_RADIO, fix ? 3 : 1, sats, NAN);
            if (fix) {
                store.groundspeed(PRI_RADIO, speed);
                store.heading(course);
                store.position(PRI_RADIO, lat, lon);
                store.altitudeAbs(PRI_RADIO, alt);
            }
            break;
        }
        case CRSF_VARIO:
            store.climb(PRI_RADIO, bes16(p) / 100.0f);
            break;
        case CRSF_BATTERY:
            store.battery(PRI_RADIO, be16(p) / 10.0f, be16(p + 2) / 10.0f, p[7]);
            store.batteryUsed((float)be24(p + 4));
            break;
        case CRSF_BARO: {
            uint16_t raw = be16(p);
            // High bit: whole metres; otherwise decimetres offset by 1000 m.
            float alt = (raw & 0x8000) ? (float)(raw & 0x7FFF) : (raw - 10000) / 10.0f;
            store.altitudeRel(PRI_RADIO_BARO, alt);
            if (n == 4) store.climb(PRI_RADIO, bes16(p + 2) / 100.0f);
            break;
        }
        case CRSF_AIRSPEED:
            store.airspeed(PRI_RADIO, be16(p) / 36.0f); // km/h * 10
            break;
        case CRSF_LINK: {
            // uplink link quality (what the vehicle hears), then downlink quality
            int up = p[2], down = p[8];
            store.link(down, up);
            break;
        }
        case CRSF_ATTITUDE: {
            const float k = (float)(RAD_TO_DEG / 10000.0);
            store.attitude(PRI_RADIO, bes16(p + 2) * k, bes16(p) * k); // pitch, roll, yaw
            store.heading(fmodf(bes16(p + 4) * k + 360.0f, 360.0f));
            break;
        }
        case CRSF_MODE: {
            char text[24];
            size_t len = n < sizeof(text) - 1 ? n : sizeof(text) - 1;
            memcpy(text, p, len);
            text[len] = 0;
            len = strlen(text);
            // Convention used by Betaflight, iNav and ArduPilot: a trailing '*'
            // (or OK / WAIT / !ERR on iNav) means disarmed.
            bool disarmed = (len > 0 && text[len - 1] == '*') || !strcmp(text, "OK") ||
                            !strcmp(text, "WAIT") || !strcmp(text, "!ERR");
            if (len > 0 && text[len - 1] == '*') text[len - 1] = 0;
            store.mode(text);
            store.armed(!disarmed);
            break;
        }
    }
}
