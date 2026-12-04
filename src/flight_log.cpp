#include "flight_log.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

FlightLog flightLog;

namespace {

constexpr size_t SLOTS = FlightLog::SECTOR / FlightLog::RECORD; // slot 0 is the header
constexpr size_t MAX_SECTORS = 64;
constexpr uint8_t VERSION = 1;
enum : uint8_t { R_SAMPLE = 1, R_START = 2, R_MODE = 3 };
enum : uint8_t { F_LINK = 1, F_ARMED = 2, F_ARM_KNOWN = 4, F_ATT = 8, F_ASP = 16, F_GSP = 32, F_ALT = 64, F_POS = 128 };

// When a recording ends, once the reason for it has gone.
constexpr uint32_t DISARMED_MS = 5000;     // disarmed
constexpr uint32_t STILL_MS = 30000;       // arming unknown, and stopped moving
constexpr uint32_t LINK_LOST_MS = 60000;   // keeps a dropout inside the flight

// Records are read and written byte by byte (little-endian):
//   0 type, 1 flags, 2 time (ms since power-up, 4 bytes), ..., 39 checksum
//   sample: 6 lat, 10 lon (degrees e7), 14 height (0.2 m), 16 airspeed,
//           18 groundspeed, 20 climb (cm/s), 22 roll, 24 pitch (0.1 deg),
//           26 heading (0.1 deg), 28 battery (0.01 V), 30 current (0.1 A),
//           32 used mAh, 34 battery %, 35 satellites, 36 fix, 37 link %
//   start:  6 flight number
//   mode:   6 name (16 bytes)
//   sector header: 0 "MVFL", 4 version, 6 flight number, 8 sequence (4)
void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
void put32(uint8_t *p, uint32_t v) { put16(p, (uint16_t)v); put16(p + 2, (uint16_t)(v >> 16)); }
uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
uint32_t get32(const uint8_t *p) { return get16(p) | ((uint32_t)get16(p + 2) << 16); }

uint8_t checksum(const uint8_t *r) { // CRC-8, polynomial 0x07
    uint8_t crc = 0x5A;
    for (size_t i = 0; i + 1 < FlightLog::RECORD; i++) {
        crc ^= r[i];
        for (int b = 0; b < 8; b++) crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
    }
    return crc;
}
bool intact(const uint8_t *r) { return r[FlightLog::RECORD - 1] == checksum(r); }
bool blank(const uint8_t *r) {
    for (size_t i = 0; i < FlightLog::RECORD; i++) if (r[i] != 0xFF) return false;
    return true;
}
bool isHeader(const uint8_t *r) { return intact(r) && !memcmp(r, "MVFL", 4) && r[4] == VERSION; }

bool readSlot(const esp_partition_t *p, size_t sector, size_t slot, uint8_t *r) {
    return esp_partition_read(p, sector * FlightLog::SECTOR + slot * FlightLog::RECORD, r, FlightLog::RECORD) == ESP_OK;
}

// A value scaled into a signed 16 bits, pinned at the ends. The store has
// already refused NaN, but "unknown" (NAN) is allowed for some.
int16_t scaled(float v, float k) {
    float x = v * k;
    if (!(x > -32767)) return -32767; // also NaN
    if (x > 32767) return 32767;
    return (int16_t)lroundf(x);
}
uint16_t scaledOr(float v, float k) { // unsigned, 0xFFFF = unknown
    float x = v * k;
    if (!(x >= 0)) return 0xFFFF;
    return x > 65534 ? 65534 : (uint16_t)lroundf(x);
}

} // namespace

bool FlightLog::begin() {
    recording_ = false;
    mode_[0] = 0;
    part_ = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
    sectors_ = 0;
    if (part_) {
        size_t n = part_->size / SECTOR;
        sectors_ = (uint16_t)(n > MAX_SECTORS ? MAX_SECTORS : n);
        if (sectors_ < 2) part_ = nullptr;
    }
    findEnd();
    return part_ != nullptr;
}

void FlightLog::findEnd() {
    sector_ = -1;
    slot_ = 0;
    seq_ = 0;
    flight_ = 0;
    if (!part_) return;
    uint8_t r[RECORD];
    for (uint16_t i = 0; i < sectors_; i++) {
        if (!readSlot(part_, i, 0, r) || !isHeader(r)) continue;
        if (sector_ >= 0 && get32(r + 8) <= seq_) continue;
        sector_ = i;
        seq_ = get32(r + 8);
        flight_ = get16(r + 6);
    }
    if (sector_ < 0) return;
    slot_ = 1;
    for (uint16_t s = 1; s < SLOTS; s++) {
        if (!readSlot(part_, sector_, s, r) || blank(r)) continue;
        slot_ = s + 1; // after the last thing written, even if it was cut short
        if (intact(r) && r[0] == R_START) flight_ = get16(r + 6);
    }
}

bool FlightLog::nextSector() {
    int next = (sector_ + 1) % sectors_;
    if (esp_partition_erase_range(part_, next * SECTOR, SECTOR) != ESP_OK) return false;
    uint8_t h[RECORD] = {'M', 'V', 'F', 'L', VERSION};
    put16(h + 6, flight_);
    put32(h + 8, seq_ + 1);
    h[RECORD - 1] = checksum(h);
    if (esp_partition_write(part_, next * SECTOR, h, RECORD) != ESP_OK) return false;
    sector_ = next;
    seq_++;
    slot_ = 1;
    return true;
}

bool FlightLog::append(uint8_t *r) {
    if (!part_) return false;
    if ((sector_ < 0 || slot_ >= SLOTS) && !nextSector()) return false;
    r[RECORD - 1] = checksum(r);
    bool ok = esp_partition_write(part_, sector_ * SECTOR + slot_ * RECORD, r, RECORD) == ESP_OK;
    slot_++;
    return ok;
}

bool FlightLog::writeStart(uint32_t nowMs) {
    uint8_t r[RECORD] = {R_START};
    put32(r + 2, nowMs);
    flight_++;
    put16(r + 6, flight_);
    return append(r);
}

void FlightLog::writeMode(const char *text, uint32_t nowMs) {
    uint8_t r[RECORD] = {R_MODE};
    put32(r + 2, nowMs);
    strncpy((char *)r + 6, text, MODE_TEXT_MAX - 1);
    append(r);
}

void FlightLog::writeSample(const TelemetrySnapshot &d, bool linkAlive, uint32_t nowMs) {
    uint8_t r[RECORD] = {R_SAMPLE};
    uint8_t f = 0;
    if (linkAlive) f |= F_LINK;
    if (d.armed) f |= F_ARMED;
    if (d.armedKnown) f |= F_ARM_KNOWN;
    if (linkAlive && d.attitudeOk) f |= F_ATT;
    if (linkAlive && d.airspeedOk) f |= F_ASP;
    if (linkAlive && d.groundspeedOk) f |= F_GSP;
    if (linkAlive && d.altitudeOk) f |= F_ALT;
    if (linkAlive && d.havePos && d.posOk) f |= F_POS;
    r[1] = f;
    put32(r + 2, nowMs);
    put32(r + 6, (uint32_t)d.latE7);
    put32(r + 10, (uint32_t)d.lonE7);
    put16(r + 14, (uint16_t)scaled(d.altRelM, 5));
    put16(r + 16, (uint16_t)scaled(d.airspeedMps, 100));
    put16(r + 18, (uint16_t)scaled(d.groundspeedMps, 100));
    put16(r + 20, (uint16_t)scaled(d.climbMps, 100));
    put16(r + 22, (uint16_t)scaled(d.rollDeg, 10));
    put16(r + 24, (uint16_t)scaled(d.pitchDeg, 10));
    put16(r + 26, scaledOr(d.hdgDeg, 10));
    put16(r + 28, scaledOr(d.sysOk ? d.battV : NAN, 100));
    put16(r + 30, scaledOr(d.sysOk ? d.battA : NAN, 10));
    put16(r + 32, scaledOr(d.battUsedMah, 1));
    r[34] = d.sysOk && d.battPct >= 0 ? (uint8_t)d.battPct : 255;
    r[35] = d.gpsOk ? d.sats : 255;
    r[36] = d.gpsOk ? d.gpsFix : 0;
    r[37] = d.radioOk && d.linkPct >= 0 ? (uint8_t)d.linkPct : 255;
    append(r);
}

void FlightLog::update(const TelemetrySnapshot &d, bool linkAlive, uint8_t mode, uint32_t nowMs) {
    if (!part_ || mode == LOG_OFF || mode >= LOG_MODE_COUNT) {
        recording_ = false;
        return;
    }
    bool flying = d.armedKnown ? d.armed
                               : (d.groundspeedOk && d.groundspeedMps > 3.0f) || (d.airspeedOk && d.airspeedMps > 5.0f);
    bool wanted = linkAlive && (mode == LOG_ALWAYS || flying);
    if (wanted) {
        activeMs_ = nowMs;
    } else if (recording_) {
        uint32_t grace = !linkAlive ? LINK_LOST_MS : d.armedKnown ? DISARMED_MS : STILL_MS;
        if (nowMs - activeMs_ >= grace) recording_ = false;
    }
    if (!recording_) {
        if (!wanted || !writeStart(nowMs)) return;
        recording_ = true;
        mode_[0] = 0;
        sampleMs_ = nowMs - SAMPLE_MS;
    }
    if (strncmp(mode_, d.modeText, MODE_TEXT_MAX) != 0) {
        memcpy(mode_, d.modeText, MODE_TEXT_MAX);
        mode_[MODE_TEXT_MAX - 1] = 0;
        writeMode(mode_, nowMs);
    }
    if (nowMs - sampleMs_ >= SAMPLE_MS) {
        sampleMs_ = nowMs;
        writeSample(d, linkAlive, nowMs);
    }
}

bool FlightLog::erase() {
    if (!part_) return false;
    recording_ = false;
    bool ok = esp_partition_erase_range(part_, 0, sectors_ * SECTOR) == ESP_OK;
    findEnd();
    return ok;
}

// ---- Export -------------------------------------------------------------------

namespace {

struct Line {
    char text[200];
    size_t n = 0;
    void add(const char *fmt, ...) __attribute__((format(printf, 2, 3))) {
        if (n >= sizeof(text) - 1) return;
        va_list ap;
        va_start(ap, fmt);
        int w = vsnprintf(text + n, sizeof(text) - n, fmt, ap);
        va_end(ap);
        if (w > 0) n += (size_t)w;
        if (n >= sizeof(text)) n = sizeof(text) - 1;
    }
    void value(bool known, double v, int places) { // an empty cell when unknown
        if (known) add(",%.*f", places, v);
        else add(",");
    }
};

void sampleLine(Line &l, const uint8_t *r, unsigned flight, const char *mode) {
    uint8_t f = r[1];
    auto s16 = [&](int at) { return (int16_t)get16(r + at); };
    auto u16 = [&](int at) { return get16(r + at); };
    l.add("%u,%.1f,%s,", flight, get32(r + 2) / 1000.0, mode);
    if (f & F_ARM_KNOWN) l.add("%d", (f & F_ARMED) ? 1 : 0);
    l.value(f & F_ASP, s16(16) / 100.0, 2);
    l.value(f & F_GSP, s16(18) / 100.0, 2);
    l.value(f & F_ALT, s16(14) / 5.0, 1);
    l.value(f & F_ALT, s16(20) / 100.0, 2);
    l.value(f & F_ATT, s16(22) / 10.0, 1);
    l.value(f & F_ATT, s16(24) / 10.0, 1);
    l.value((f & F_LINK) && u16(26) != 0xFFFF, u16(26) / 10.0, 1);
    l.value(f & F_POS, (int32_t)get32(r + 6) * 1e-7, 7);
    l.value(f & F_POS, (int32_t)get32(r + 10) * 1e-7, 7);
    l.value(u16(28) != 0xFFFF, u16(28) / 100.0, 2);
    l.value(u16(30) != 0xFFFF, u16(30) / 10.0, 1);
    l.value(r[34] != 255, r[34], 0);
    l.value(u16(32) != 0xFFFF, u16(32), 0);
    l.value(r[35] != 255, r[35], 0);
    l.value(r[36] != 0, r[36], 0);
    l.value(r[37] != 255, r[37], 0);
    l.add(",%d\n", (f & F_LINK) ? 1 : 0);
}

} // namespace

void FlightLog::exportCsv(Sink sink, void *context) const {
    static const char HEAD[] = "flight,time_s,mode,armed,airspeed_mps,groundspeed_mps,height_m,climb_mps,"
                               "roll_deg,pitch_deg,heading_deg,lat,lon,batt_v,batt_a,batt_pct,used_mah,"
                               "sats,fix,link_pct,link_ok\n";
    sink(context, HEAD, sizeof(HEAD) - 1);
    if (!part_) return;

    // The sectors in the order they were written.
    struct Sec { uint32_t seq; uint16_t index, flight; } order[MAX_SECTORS];
    int count = 0;
    uint8_t r[RECORD];
    for (uint16_t i = 0; i < sectors_; i++) {
        if (!readSlot(part_, i, 0, r) || !isHeader(r)) continue;
        Sec s = {get32(r + 8), i, get16(r + 6)};
        int at = count++;
        while (at > 0 && order[at - 1].seq > s.seq) {
            order[at] = order[at - 1];
            at--;
        }
        order[at] = s;
    }

    unsigned flight = 0;
    char mode[MODE_TEXT_MAX] = {0};
    for (int i = 0; i < count; i++) {
        if (i == 0) flight = order[i].flight; // its start may have been overwritten
        for (size_t slot = 1; slot < SLOTS; slot++) {
            if (!readSlot(part_, order[i].index, slot, r) || !intact(r)) continue;
            if (r[0] == R_START) {
                flight = get16(r + 6);
                mode[0] = 0;
            } else if (r[0] == R_MODE) {
                size_t n = 0; // nothing that would upset a CSV file
                for (size_t k = 0; k < MODE_TEXT_MAX - 1 && r[6 + k]; k++) {
                    char c = (char)r[6 + k];
                    if (c >= 0x20 && c <= 0x7E && c != ',' && c != '"') mode[n++] = c;
                }
                mode[n] = 0;
            } else if (r[0] == R_SAMPLE) {
                Line l;
                sampleLine(l, r, flight, mode);
                sink(context, l.text, l.n);
            }
        }
    }
}
