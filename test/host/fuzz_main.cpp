// Fuzz test for everything that reads bytes it didn't write: the five protocol
// parsers, the ESP-NOW packet filter, the update file check and the web page's
// settings. Built with AddressSanitizer and UndefinedBehaviorSanitizer by
// fuzz.sh, so a bad read, an overflow or an impossible float conversion stops
// the run. It also checks that whatever the parsers believe is a sane value.
//
// Usage: fuzz [rounds] [seed]      The same seed gives the same input.
#include <Arduino.h>
#include <common/mavlink.h>
#include <math.h>
#include <vector>
#include <string>
#include "telemetry_link.h"
#include "settings.h"
#include "alerts.h"
#include "lost.h"
#include "state_json.h"
#include "ota_image.h"
#include "espnow_packet.h"
#include "fw_id.h"
#include "flight_log.h"

uint32_t fake_ms = 1; int fake_pin[40]; int bl_duty = -1; int out_pin[40], out_edges[40]; int restarts = 0;
std::map<std::string, double> nvs; std::map<std::string, std::string> strs;
HardwareSerial Serial, Serial1, Serial2;

typedef std::vector<uint8_t> Bytes;

static uint32_t rngState = 1;
static uint32_t rnd() { rngState ^= rngState << 13; rngState ^= rngState >> 17; rngState ^= rngState << 5; return rngState; }
static uint32_t below(uint32_t n) { return rnd() % n; }
static void randomBytes(Bytes &v, size_t n) { while (n--) v.push_back((uint8_t)rnd()); }

// ---- frames with correct checksums around random contents -------------------

static void mavlinkFrame(Bytes &v) {
    static const struct { uint32_t id; uint8_t min, len, extra; } M[] = {
        {0, 9, 9, 50},      {1, 31, 43, 124},  {24, 30, 52, 24},  {30, 28, 28, 39},  {33, 28, 28, 104},
        {74, 20, 20, 20},   {77, 3, 10, 143},  {109, 9, 9, 185},  {147, 36, 54, 154},
    };
    const auto &m = M[below(sizeof(M) / sizeof(M[0]))];
    uint8_t payload[255];
    uint8_t len = below(5) ? m.len : (uint8_t)(1 + below(m.len));
    // Mostly noise, with runs of the values that break arithmetic.
    for (int i = 0; i < len; i++) payload[i] = (uint8_t)rnd();
    for (int i = 0; i + 4 <= len; i += 4) {
        static const uint32_t NASTY[] = {0x7FC00000u, 0x7F800000u, 0xFF800000u, 0x7F7FFFFFu, 0xFFFFFFFFu, 0x80000000u, 0x7FFFFFFFu, 0};
        if (!below(6)) { uint32_t x = NASTY[below(8)]; memcpy(payload + i, &x, 4); }
    }
    if (m.id == 0 && len >= 6) payload[5] = 3; // an autopilot heartbeat
    Bytes f = {0xFD, len, 0, 0, (uint8_t)rnd(), 1, (uint8_t)(below(8) ? 1 : rnd()),
               (uint8_t)m.id, (uint8_t)(m.id >> 8), (uint8_t)(m.id >> 16)};
    f.insert(f.end(), payload, payload + len);
    uint16_t crc;
    crc_init(&crc);
    for (size_t i = 1; i < f.size(); i++) crc_accumulate(f[i], &crc);
    crc_accumulate(m.extra, &crc);
    f.push_back((uint8_t)crc);
    f.push_back((uint8_t)(crc >> 8));
    v.insert(v.end(), f.begin(), f.end());
}

static std::string nmeaField() {
    static const char *ODD[] = {"", "nan", "inf", "-inf", "1e999", "-1e999", "99999999999999999999", "-0",
                                "A", "N", "S", "E", "W", "V", ".", "-", "0x1p99", "4294967296", "5451.0000",
                                "00149.8000", "18000.0000", "1", "12", "0.8"};
    if (below(2)) return ODD[below(sizeof(ODD) / sizeof(ODD[0]))];
    std::string s;
    for (uint32_t n = below(14); n; n--) s += "0123456789.-+e"[below(14)];
    return s;
}

static void nmeaSentence(Bytes &v) {
    static const char *ID[] = {"GNGGA", "GPRMC", "GNVTG", "GPGSV", "GGA", "X"};
    std::string body = ID[below(6)];
    for (uint32_t n = below(24); n; n--) body += "," + nmeaField();
    if (body.size() > 120) body.resize(120);
    uint8_t sum = 0;
    for (char c : body) sum ^= (uint8_t)c;
    char end[8];
    snprintf(end, sizeof(end), "*%02X\r\n", sum);
    std::string s = "$" + body + end;
    v.insert(v.end(), s.begin(), s.end());
}

static void crsfFrame(Bytes &v) {
    static const uint8_t T[][2] = {{0x02, 15}, {0x07, 2}, {0x08, 8}, {0x09, 4}, {0x0A, 2}, {0x14, 10}, {0x1E, 6}, {0x21, 20}};
    const uint8_t *t = T[below(8)];
    uint8_t len = below(8) ? t[1] : (uint8_t)(1 + below(t[1]));
    Bytes body = {t[0]};
    randomBytes(body, len);
    v.push_back(0xC8);
    v.push_back((uint8_t)(body.size() + 1));
    v.insert(v.end(), body.begin(), body.end());
    v.push_back(CrsfParser::crc8(body.data(), body.size()));
}

static void ltmFrame(Bytes &v) {
    static const char F[] = "GASONX";
    static const uint8_t L[] = {14, 6, 7, 14, 6, 6};
    int i = below(6);
    v.push_back('$'); v.push_back('T'); v.push_back(F[i]);
    uint8_t sum = 0;
    for (int n = 0; n < L[i]; n++) { uint8_t b = (uint8_t)rnd(); sum ^= b; v.push_back(b); }
    v.push_back(sum);
}

static void sportFrame(Bytes &v) {
    static const uint16_t ID[] = {0x0100, 0x0110, 0x0200, 0x0210, 0x0300, 0x0600, 0x0800, 0x0820, 0x0830, 0x0840, 0x0A00, 0xF101};
    uint16_t id = ID[below(12)];
    uint32_t val = below(4) ? rnd() : (below(2) ? 0xFFFFFFFFu : 0x7FFFFFFFu);
    uint8_t b[7] = {0x10, (uint8_t)id, (uint8_t)(id >> 8), (uint8_t)val, (uint8_t)(val >> 8), (uint8_t)(val >> 16), (uint8_t)(val >> 24)};
    uint32_t sum = 0;
    for (uint8_t x : b) { sum += x; sum += sum >> 8; sum &= 0xFF; }
    v.push_back(0x7E);
    v.push_back(0x1B);
    auto put = [&](uint8_t x) {
        if (x == 0x7E || x == 0x7D) { v.push_back(0x7D); v.push_back(x ^ 0x20); } else v.push_back(x);
    };
    for (uint8_t x : b) put(x);
    put((uint8_t)(0xFF - sum));
}

static void mutate(Bytes &v) {
    if (v.empty()) return;
    for (uint32_t n = 1 + below(4); n; n--) {
        size_t at = below(v.size());
        switch (below(5)) {
            case 0: v[at] ^= (uint8_t)(1u << below(8)); break;
            case 1: v[at] = (uint8_t)rnd(); break;
            case 2: v.erase(v.begin() + at); break;
            case 3: v.insert(v.begin() + at, (uint8_t)rnd()); break;
            default: v.resize(at); break;
        }
        if (v.empty()) return;
    }
}

// ---- what may be believed ---------------------------------------------------

static long failures = 0;
static uint32_t seed = 1;
static long roundNo = 0;
static void fail(const char *what, double value) {
    if (failures++ < 20) printf("FAIL seed %u round %ld: %s = %g\n", seed, roundNo, what, value);
}
static void finiteIn(const char *what, float v, float lo, float hi, bool mayBeNan) {
    if (isnan(v)) { if (!mayBeNan) fail(what, v); return; }
    if (!(v >= lo && v <= hi)) fail(what, v);
}

static void checkSnapshot(const TelemetrySnapshot &d) {
    finiteIn("roll", d.rollDeg, -360, 360, false);
    finiteIn("pitch", d.pitchDeg, -360, 360, false);
    finiteIn("airspeed", d.airspeedMps, -1000, 1000, false);
    finiteIn("groundspeed", d.groundspeedMps, -1000, 1000, false);
    finiteIn("altRel", d.altRelM, -200000, 200000, false);
    finiteIn("altMsl", d.altMslM, -100000, 100000, false);
    finiteIn("climb", d.climbMps, -1000, 1000, false);
    finiteIn("maxAirspeed", d.maxAirspeedMps, -1000, 1000, true);
    finiteIn("maxAlt", d.maxAltRelM, -200000, 200000, true);
    finiteIn("battV", d.battV, 0, 1000, true);
    finiteIn("battA", d.battA, -10000, 10000, true);
    finiteIn("mAh", d.battUsedMah, 0, 1e7f, true);
    finiteIn("cellV", d.cellMinV, 0, 100, true);
    finiteIn("battTemp", d.battTempC, -100, 400, true);
    finiteIn("hdop", d.hdop, 0, 1000, true);
    finiteIn("heading", d.hdgDeg, 0, 360, true);
    finiteIn("trip", d.tripM, 0, 1e9f, false);
    finiteIn("homeDist", d.homeDistM, 0, 5e7f, true);
    finiteIn("homeBearing", d.homeBearingDeg, 0, 360, true);
    if (d.latE7 < -900000000 || d.latE7 > 900000000) fail("lat", d.latE7);
    if (d.lonE7 < -1800000000 || d.lonE7 > 1800000000) fail("lon", d.lonE7);
    if (d.battPct < -1 || d.battPct > 100) fail("battPct", d.battPct);
    if (d.linkPct < -1 || d.linkPct > 100) fail("linkPct", d.linkPct);
    if (!memchr(d.modeText, 0, sizeof(d.modeText))) fail("mode text unterminated", 0);
}

// ---- the targets ------------------------------------------------------------

// The recorder fed by the parsers, and reading back a flash full of rubbish.
static void fuzzLog(const TelemetrySnapshot &d, bool linkAlive) {
    flightLog.update(d, linkAlive, (uint8_t)below(4), fake_ms);
    if (below(5000)) return;
    FakeFlash &f = fakeFlash();
    for (uint32_t n = below(2000); n; n--) f.bytes[below(f.bytes.size())] = (uint8_t)rnd();
    for (uint32_t n = below(40); n; n--) { // records that pass their checksum, with anything inside
        uint8_t r[FlightLog::RECORD];
        for (uint8_t &b : r) b = (uint8_t)rnd();
        size_t sector = below(32), slot = below(102);
        if (!slot) { memcpy(r, "MVFL", 4); r[4] = 1; } else r[0] = (uint8_t)(1 + below(3));
        uint8_t crc = 0x5A;
        for (size_t i = 0; i + 1 < sizeof(r); i++) {
            crc ^= r[i];
            for (int b = 0; b < 8; b++) crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
        }
        r[sizeof(r) - 1] = crc;
        memcpy(&f.bytes[sector * FlightLog::SECTOR + slot * FlightLog::RECORD], r, sizeof(r));
    }
    if (below(2)) flightLog.begin(); // as after a power cut
    size_t out = 0;
    flightLog.exportCsv([](void *c, const char *, size_t n) { *(size_t *)c += n; }, &out);
    if (!below(10)) flightLog.erase();
}

static void fuzzTelemetry(TelemetryLink &link, const Settings &s) {
    Bytes v;
    for (uint32_t n = 1 + below(8); n; n--) {
        switch (below(6)) {
            case 0: mavlinkFrame(v); break;
            case 1: nmeaSentence(v); break;
            case 2: crsfFrame(v); break;
            case 3: ltmFrame(v); break;
            case 4: sportFrame(v); break;
            default: randomBytes(v, below(80)); break;
        }
    }
    if (!below(3)) mutate(v);
    for (uint8_t b : v) link.feedByte(b);
    fake_ms += below(20) ? below(400) : below(20000);
    const TelemetrySnapshot &d = link.data();
    checkSnapshot(d);
    fuzzLog(d, link.isLinkAlive());

    AlertState a;
    alertsUpdate(a, d, link.isLinkAlive(), s);
    LastSeen last;
    static char json[2000];
    buildStateJson(json, sizeof(json), d, link.isLinkAlive(), s, a, last);
    size_t len = strnlen(json, sizeof(json));
    if (len == 0 || len >= sizeof(json) - 1 || json[len - 1] != '}') fail("state JSON cut off", len);
    for (const char *bad : {"\":nan", "\":-nan", "\":inf", "\":-inf"})
        if (strstr(json, bad)) fail("state JSON not JSON", 0);
}

static void fuzzSettings(Settings &s) {
    static const char *KEYS[] = {"su", "au", "os", "aa", "ba", "led", "scr", "bd", "ap", "pr", "sr", "ar", "mn", "bv",
                                 "mh", "lq", "ga", "bz", "vb", "xp", "af", "pw", "pwoff", "rq", "fl", "zz"};
    std::string value = below(2) ? nmeaField() : std::string();
    for (uint32_t n = below(90); n && value.size() < 100; n--) value += (char)(1 + below(255));
    settingsApply(s, KEYS[below(sizeof(KEYS) / sizeof(KEYS[0]))], value.c_str());
    settingsClamp(s);
    finiteIn("overspeed setting", s.overspeedMps, 0, 1000, false);
    finiteIn("altitude alert setting", s.altAlertM, 0, 100000, false);
    finiteIn("speed range setting", s.speedRange, -1, 500, false);
    finiteIn("alt range setting", s.altRange, -1, 20000, false);
}

static void fuzzUpdateFile() {
    Bytes v = {0xE9};
    randomBytes(v, below(60));
    for (uint32_t n = below(6); n; n--) {
        std::string m = FW_MARKER_PREFIX;
        for (uint32_t k = below(40); k; k--) m += "abc_;:X"[below(7)];
        v.insert(v.end(), m.begin(), m.end());
        randomBytes(v, below(30));
    }
    if (below(2)) mutate(v);
    ImageCheck c;
    c.begin();
    for (size_t at = 0; at < v.size();) {
        size_t n = 1 + below(64);
        if (n > v.size() - at) n = v.size() - at;
        c.feed(v.data() + at, n);
        at += n;
    }
    c.finish("tdisplay_relay", (uint16_t)rnd(), below(2));
    if (strlen(c.build()) > 24) fail("build id length", strlen(c.build()));
}

static void fuzzEspNow(EspNowFilter &f) {
    Bytes v;
    if (below(2)) { v.push_back('M'); v.push_back('V'); }
    randomBytes(v, below(260));
    if (v.size() > 250) v.resize(250);
    uint8_t mac[6] = {1, 2, 3, 4, 5, (uint8_t)below(3)};
    const uint8_t *payload = nullptr;
    size_t n = f.accept(mac, v.data(), v.size(), fake_ms, payload);
    if (n > v.size() || (n && (payload < v.data() || payload + n > v.data() + v.size()))) fail("ESP-NOW payload", n);
}

int main(int argc, char **argv) {
    long rounds = argc > 1 ? atol(argv[1]) : 200000;
    seed = argc > 2 ? (uint32_t)strtoul(argv[2], nullptr, 10) : 1;
    rngState = seed ? seed : 1;

    TelemetryLink *link = new TelemetryLink;
    link->setAskStreams(true);
    Settings s;
    EspNowFilter filter;
    filter.begin("mavsphere-telemetry");
    flightLog.begin();
    for (roundNo = 0; roundNo < rounds; roundNo++) {
        if (!below(2000)) { // start again, sometimes listening to one protocol only
            delete link;
            link = new TelemetryLink;
            link->setProtocol((uint8_t)(below(2) ? 0 : below(SRC_COUNT)));
        }
        fuzzTelemetry(*link, s);
        if (!below(4)) fuzzSettings(s);
        if (!below(20)) fuzzUpdateFile();
        fuzzEspNow(filter);
    }
    delete link;
    printf("fuzz: %ld rounds, seed %u, %ld failures\n", rounds, seed, failures);
    return failures ? 1 : 0;
}
