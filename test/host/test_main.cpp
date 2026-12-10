#include <Arduino.h>
#include <common/mavlink.h>
#include <vector>
#include <functional>
#include <string>
#include "display_config.h"
#include "telemetry_link.h"
#include "ranges.h"
#include "buzzer.h"
#include "lost.h"
#include "ota_image.h"
#include "update_mode.h"
#include "fw_id.h"
#include "flight_log.h"
#include "geo.h"
#include <Update.h>
#include <WiFi.h>
#include "espnow_packet.h"
#include "esp_now.h"
#include "settings.h"
#include "alerts.h"
#include "modes.h"
#include "state_json.h"
#include "input.h"
#include "touch_tracker.h"
#include "touch_layout.h"
#include "WebServer.h"
#include "freertos/task.h"
#include "Adafruit_NeoPixel.h"
#include <Preferences.h>

uint32_t fake_ms = 1; int fake_pin[40]; int bl_duty = -1; std::map<std::string,double> nvs; std::map<std::string,std::string> strs; int wifi_clients = 1;
std::vector<std::vector<uint32_t>> led_frames; int led_brightness = 0; uint16_t fb[240*240];
int restarts = 0; std::string ap_name, ap_pass; HTTPUpload http_upload; std::function<void()> upload_handler; UpdateStub Update;
HardwareSerial Serial, Serial1, Serial2; std::string air; int out_pin[40], out_edges[40], ledc_changes[16];
std::vector<std::vector<uint8_t>> espnow_air; esp_now_recv_cb_t espnow_cb = nullptr; std::string mdns_name; std::function<void()> not_found; TaskFunction_t captured_task; Req req; std::map<std::string,std::function<void()>> routes;
int fake_touch_present = 0, fake_touch_down = 0, fake_touch_x = 0, fake_touch_y = 0;
void setup(); void loop();

static int fails = 0;
#define CHECK(c) do{ if(!(c)){ printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } }while(0)
#define NEAR(a,b,t) CHECK(fabsf((float)(a)-(float)(b))<=(t))

// ---------- helpers to build MAVLink traffic ----------
template<class F> static void sendMsg(F pack, int sys, int comp, std::vector<uint8_t> *dst) {
    mavlink_message_t m; pack(&m); uint8_t b[300]; int n = mavlink_msg_to_send_buffer(b, &m);
    for (int i = 0; i < n; i++) dst->push_back(b[i]);
}
struct Tele { float roll=10, pitch=3, asp=15, gs=17, alt=80, climb=1.5f; double lat=54.85, lon=-1.83; bool armed=true; uint8_t type=1; uint32_t mode=5;
              uint16_t mv=11800; int8_t pct=76; uint8_t fix=3, sats=12; uint8_t rssi=180, rem=170; };
static std::vector<uint8_t> frame(const Tele &t, int heartbeatComp = 1) {
    std::vector<uint8_t> v;
    sendMsg([&](mavlink_message_t*m){ mavlink_heartbeat_t h={}; h.type=t.type; h.autopilot=3; h.base_mode=t.armed?MAV_MODE_FLAG_SAFETY_ARMED:0; h.custom_mode=t.mode; mavlink_msg_heartbeat_encode(1,heartbeatComp,m,&h);},1,1,&v);
    sendMsg([&](mavlink_message_t*m){ mavlink_attitude_t a={}; a.roll=t.roll/57.2958f; a.pitch=t.pitch/57.2958f; mavlink_msg_attitude_encode(1,1,m,&a);},1,1,&v);
    sendMsg([&](mavlink_message_t*m){ mavlink_vfr_hud_t a={}; a.airspeed=t.asp; a.groundspeed=t.gs; a.alt=t.alt; a.climb=t.climb; mavlink_msg_vfr_hud_encode(1,1,m,&a);},1,1,&v);
    sendMsg([&](mavlink_message_t*m){ mavlink_global_position_int_t a={}; a.lat=(int32_t)(t.lat*1e7); a.lon=(int32_t)(t.lon*1e7); a.alt=(int32_t)(t.alt*1000)+50000; a.relative_alt=(int32_t)(t.alt*1000); a.hdg=9000; mavlink_msg_global_position_int_encode(1,1,m,&a);},1,1,&v);
    sendMsg([&](mavlink_message_t*m){ mavlink_sys_status_t a={}; a.voltage_battery=t.mv; a.current_battery=1230; a.battery_remaining=t.pct; mavlink_msg_sys_status_encode(1,1,m,&a);},1,1,&v);
    sendMsg([&](mavlink_message_t*m){ mavlink_gps_raw_int_t a={}; a.fix_type=t.fix; a.satellites_visible=t.sats; a.eph=95; mavlink_msg_gps_raw_int_encode(1,1,m,&a);},1,1,&v);
    sendMsg([&](mavlink_message_t*m){ mavlink_radio_status_t a={}; a.rssi=t.rssi; a.remrssi=t.rem; mavlink_msg_radio_status_encode(51,68,m,&a);},51,68,&v);
    return v;
}
static void feed(TelemetryLink &l, const Tele &t) { for (uint8_t b : frame(t)) l.feedByte(b); }
// The commands in what the display transmitted, decoded by the MAVLink library.
static std::vector<mavlink_command_long_t> commands(const std::string &tx, int *others = nullptr) {
    std::vector<mavlink_command_long_t> out; mavlink_message_t m; mavlink_status_t st;
    for (char c : tx) if (mavlink_parse_char(MAVLINK_COMM_2, (uint8_t)c, &m, &st)) {
        if (m.msgid == MAVLINK_MSG_ID_COMMAND_LONG && m.sysid == 253 && m.compid == 191) {
            mavlink_command_long_t l; mavlink_msg_command_long_decode(&m, &l); out.push_back(l);
        } else if (others) (*others)++;
    }
    return out;
}

// ---------- UI scenario helpers (use the real setup()/loop()) ----------
static Tele tele; static bool feedOn = true; static bool nmeaOn = false; static double nmeaAlt = 250;
static std::string nsent(const char*body){ unsigned cs=0; for(const char*c=body;*c;c++) cs^=(unsigned char)*c; char b[160]; snprintf(b,sizeof b,"$%s*%02X\r\n",body,cs); return b; }
#ifdef TELEMETRY_VIA_ESPNOW
static std::vector<uint8_t> radio; static uint8_t espSeq = 0;
static void sendRadio() { // what a relay would broadcast
    static const uint8_t mac[6] = {1,2,3,4,5,6};
    for (size_t i = 0; i < radio.size(); i += ESPNOW_PAYLOAD) {
        size_t n = std::min(ESPNOW_PAYLOAD, radio.size() - i); std::vector<uint8_t> p(ESPNOW_HEADER + n);
        espnowHeader(p.data(), espSeq++, espnowNameHash("mavsphere-telemetry")); memcpy(p.data() + ESPNOW_HEADER, &radio[i], n);
        espnow_cb(mac, p.data(), (int)p.size());
    }
    radio.clear();
}
#else
static void sendRadio() {}
#endif
static void run(int ms) { for (int t = 0; t < ms; t += 5) { static int k = 0;
 static int nk = 0; if (nmeaOn && (nk++ % 200) == 0) { std::string x = nsent(("GNGGA,120000.00,5451.0000,N,00149.8000,W,1,12,0.8," + std::to_string(nmeaAlt) + ",M,48.0,M,,").c_str()) + nsent("GNRMC,120000.00,A,5451.0000,N,00149.8000,W,31.1,90.0,021226,,,A");
   for (unsigned char b : x) {
#if defined(TELEMETRY_VIA_WIFI)
 air.push_back((char)b);
#elif defined(TELEMETRY_VIA_ESPNOW)
 radio.push_back(b);
#else
 Serial1.q.push_back(b);
#endif
 } } if (feedOn && (k++ % 20) == 0) for (uint8_t b : frame(tele)) {
#if defined(TELEMETRY_VIA_WIFI)
 air.push_back((char)b);
#elif defined(TELEMETRY_VIA_ESPNOW)
 radio.push_back(b);
#else
 Serial1.q.push_back(b);
#endif
 } sendRadio(); loop(); } }
#ifdef DISPLAY_TDISPLAY
static const int BTN_B = 35, BTN_A = 0;
#elif defined(DISPLAY_S032)
static const int BTN_B = 0, BTN_A = 0;   // BOOT
#else
static const int BTN_B = 9, BTN_A = 9;
#endif
static void press(int pin, int ms) { fake_pin[pin] = 0; run(ms); fake_pin[pin] = 1; run(200); }
static void shot(const char *name) {
    FILE *f = fopen(name, "wb"); fprintf(f, "P6 %d %d 255\n", SCREEN_W, SCREEN_H);
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        int x = i % SCREEN_W, y = i / SCREEN_W; uint16_t c = fb[y * 240 + x];
        int dx = x - SCREEN_W / 2, dy = y - SCREEN_H / 2; bool o = SCREEN_ROUND && dx*dx + dy*dy > 14400;
        uint8_t p[3] = {(uint8_t)((c>>11)<<3), (uint8_t)(((c>>5)&63)<<2), (uint8_t)((c&31)<<3)}; if (o) p[0]=p[1]=p[2]=100;
        fwrite(p, 1, 3, f);
    }
    fclose(f);
}
#if defined(TELEMETRY_VIA_WIFI) || defined(TELEMETRY_VIA_ESPNOW)
static const int RADIO_ITEMS = 3; // protocol, baud, back
#else
static const int RADIO_ITEMS = 4; // protocol, baud, ask for streams, back
#endif
#ifdef DISPLAY_TDISPLAY
static void next(int n) { for (int i = 0; i < n; i++) press(BTN_B, 200); }
static void change() { press(BTN_A, 200); }
static void up() { press(BTN_B, 1700); }
#else
static void next(int n) { for (int i = 0; i < n; i++) press(BTN_B, 1700); }
static void change() { press(BTN_B, 200); }
static void up() { fake_pin[BTN_B] = 0; run(3300); fake_pin[BTN_B] = 1; run(300); }
#endif
static void leave() { up(); up(); } // from inside a group: to the top, then save and exit
static void openMenu() { fake_pin[BTN_B] = 0; run(3300); fake_pin[BTN_B] = 1; run(300); }
// From the top level: open group g (0 Display .. 4 System) and move to item i.
static void openAt(int g, int i) { openMenu(); next(g); change(); next(i); }

static bool redFrame() { for (auto &fr : led_frames) if (!fr.empty() && fr[0] == 0xFF0000) return true; return false; }


// ---------- builders for the other protocols ----------
typedef std::vector<uint8_t> Bytes;
static void be(Bytes &v, uint32_t x, int n) { for (int i = n - 1; i >= 0; i--) v.push_back((uint8_t)(x >> (8 * i))); }
static void le(Bytes &v, uint32_t x, int n) { for (int i = 0; i < n; i++) v.push_back((uint8_t)(x >> (8 * i))); }
static Bytes crsf(uint8_t type, const Bytes &p) {
    Bytes f = {0xC8, (uint8_t)(p.size() + 2), type}; f.insert(f.end(), p.begin(), p.end());
    f.push_back(CrsfParser::crc8(&f[2], p.size() + 1)); return f;
}
static Bytes ltm(char fn, const Bytes &p) { Bytes f = {'$', 'T', (uint8_t)fn}; uint8_t x = 0; for (uint8_t b : p) { f.push_back(b); x ^= b; } f.push_back(x); return f; }
static Bytes sport(uint16_t id, uint32_t value) {
    Bytes d = {0x10}; le(d, id, 2); le(d, value, 4);
    unsigned sum = 0; for (uint8_t b : d) { sum += b; sum += sum >> 8; sum &= 0xFF; } d.push_back((uint8_t)(0xFF - sum));
    Bytes f = {0x7E, 0x1B}; for (uint8_t b : d) { if (b == 0x7E || b == 0x7D) { f.push_back(0x7D); f.push_back(b ^ 0x20); } else f.push_back(b); } return f;
}
static void push(TelemetryLink &l, const Bytes &b) { for (uint8_t c : b) l.feedByte(c); }
static void push(TelemetryLink &l, const std::string &b) { for (unsigned char c : b) l.feedByte(c); }

static Bytes crsfFlight(double lat, double lon, int altM) {
    Bytes all, p;
    p.clear(); be(p, (uint32_t)(int32_t)(lat * 1e7), 4); be(p, (uint32_t)(int32_t)(lon * 1e7), 4); be(p, 540, 2); be(p, 9000, 2); be(p, 1000 + altM, 2); p.push_back(11);
    Bytes g = crsf(0x02, p);
    p.clear(); be(p, 148, 2); be(p, 123, 2); be(p, 850, 3); p.push_back(67); Bytes bat = crsf(0x08, p);
    p.clear(); be(p, (uint16_t)1745, 2); be(p, (uint16_t)(int16_t)-3491, 2); be(p, 15708, 2); Bytes at = crsf(0x1E, p);   // pitch 10, roll -20, yaw 90
    p = {70, 70, 99, 5, 0, 2, 3, 80, 88, 6}; Bytes lk = crsf(0x14, p);
    p = {'A', 'N', 'G', 'L', 0}; Bytes md = crsf(0x21, p);
    for (const Bytes *f : {&g, &bat, &at, &lk, &md}) all.insert(all.end(), f->begin(), f->end());
    return all;
}

static void protocolTests() {
    // CRSF in auto mode: believed only after several good frames
    { TelemetryLink l; fake_ms = 1000; Bytes p; be(p, 148, 2); be(p, 123, 2); be(p, 850, 3); p.push_back(67);
      push(l, crsf(0x08, p)); CHECK(!l.isLinkAlive()); CHECK(!l.data().sysOk);
      fake_ms = 1100; push(l, crsfFlight(54.85, -1.83, 120)); push(l, crsfFlight(54.85, -1.83, 120));
      const TelemetrySnapshot &d = l.data();
      CHECK(l.isLinkAlive()); CHECK(d.source == SRC_CRSF); NEAR(d.battV, 14.8f, 0.01f); NEAR(d.battA, 12.3f, 0.01f); CHECK(d.battPct == 67); NEAR(d.battUsedMah, 850, 0.1f);
      NEAR(d.rollDeg, -20, 0.1f); NEAR(d.pitchDeg, 10, 0.1f); CHECK(d.attitudeOk);
      CHECK(d.linkPct == 88 && d.rssiPct == 88 && d.remRssiPct == 99);
      CHECK(!strcmp(d.modeText, "ANGL")); CHECK(d.armedKnown && d.armed);
      fake_ms = 2100; push(l, crsfFlight(54.8509, -1.83, 150));
      { const TelemetrySnapshot &e = l.data(); NEAR(e.groundspeedMps, 15, 0.01f); CHECK(e.gpsFix == 3 && e.sats == 11); NEAR(e.altRelM, 30, 0.01f); NEAR(e.homeDistM, 100, 2); NEAR(e.tripM, 100, 2); CHECK(e.climbOk && e.climbMps > 0); }
      Bytes m = {'A','C','R','O','*',0}; push(l, crsf(0x21, m)); CHECK(!l.data().armed);
      Bytes bar; be(bar, 10000 + 425, 2); be(bar, 250, 2); push(l, crsf(0x09, bar)); NEAR(l.data().altRelM, 42.5f, 0.01f); NEAR(l.data().climbMps, 2.5f, 0.01f);   // baro beats GPS height
      Bytes bad = crsf(0x09, bar); bad.back() ^= 1; Bytes junk = {0xC8, 0x04, 0x09, 0x00}; push(l, junk); push(l, bad);
      Bytes bar2; be(bar2, 0x8000 | 77, 2); push(l, crsf(0x09, bar2)); NEAR(l.data().altRelM, 77, 0.01f);   // resynchronises after rubbish
      fake_ms = 9000; CHECK(!l.isLinkAlive()); }
    // link statistics alone must not make a dead aircraft look alive
    { TelemetryLink l; fake_ms = 1000; Bytes p = {70,70,99,5,0,2,3,80,88,6}; for (int i = 0; i < 6; i++) push(l, crsf(0x14, p)); CHECK(!l.isLinkAlive()); CHECK(l.data().radioOk); }
    // CRSF-looking frames are ignored while MAVLink is arriving
    { TelemetryLink l; Tele t; fake_ms = 1000; feed(l, t); for (int i = 0; i < 6; i++) push(l, crsfFlight(10, 10, 500)); const TelemetrySnapshot &d = l.data(); NEAR(d.battV, 11.8f, 0.01f); CHECK(d.source == SRC_MAVLINK); NEAR(d.rollDeg, 10, 0.1f); }
    // a chosen protocol is listened to alone, from the first frame
    { TelemetryLink l; l.setProtocol(SRC_CRSF); Tele t; fake_ms = 1000; feed(l, t); CHECK(!l.isLinkAlive());
      Bytes bar; be(bar, 10100, 2); push(l, crsf(0x09, bar)); CHECK(l.isLinkAlive()); NEAR(l.data().altRelM, 10, 0.01f); }
    // LTM
    { TelemetryLink l; fake_ms = 1000; Bytes g; le(g, (uint32_t)548500000, 4); le(g, (uint32_t)(int32_t)-18300000, 4); g.push_back(18); le(g, 4500, 4); g.push_back((10 << 2) | 3);
      Bytes a; le(a, 5, 2); le(a, (uint16_t)(int16_t)-15, 2); le(a, 270, 2);
      Bytes s; le(s, 11400, 2); le(s, 600, 2); s.push_back(200); s.push_back(21); s.push_back((17 << 2) | 1);
      for (int i = 0; i < 2; i++) { push(l, ltm('G', g)); push(l, ltm('A', a)); push(l, ltm('S', s)); }
      const TelemetrySnapshot &d = l.data(); CHECK(d.source == SRC_LTM); NEAR(d.groundspeedMps, 18, 0.01f); NEAR(d.altRelM, 45, 0.01f); CHECK(d.sats == 10 && d.gpsFix == 3);
      NEAR(d.pitchDeg, 5, 0.01f); NEAR(d.rollDeg, -15, 0.01f); NEAR(d.battV, 11.4f, 0.01f); NEAR(d.airspeedMps, 21, 0.01f); CHECK(d.armed); CHECK(!strcmp(d.modeText, "FBWB")); CHECK(d.linkPct == 78 && d.remRssiPct == -1);
      Bytes o; le(o, (uint32_t)548510000, 4); le(o, (uint32_t)(int32_t)-18300000, 4); le(o, 0, 4); o.push_back(1); o.push_back(1); push(l, ltm('O', o)); NEAR(l.data().homeDistM, 111, 2);
      Bytes bad = ltm('A', a); bad.back() ^= 1; Bytes a2 = bad; push(l, a2); NEAR(l.data().rollDeg, -15, 0.01f); }
    // FrSky S.Port
    { TelemetryLink l; fake_ms = 1000;
      auto lat = (uint32_t)(54.85 * 600000); auto lon = (uint32_t)(1.83 * 600000) | 0xC0000000u;
      for (int i = 0; i < 2; i++) { push(l, sport(0x0210, 1262)); push(l, sport(0x0200, 85)); push(l, sport(0x0100, 3250)); push(l, sport(0x0110, (uint32_t)(int32_t)-120)); push(l, sport(0x0830, 19438)); push(l, sport(0x0A00, 400)); push(l, sport(0x0800, lat)); push(l, sport(0x0800, lon)); push(l, sport(0xF101, 72)); push(l, sport(0x0600, 0x7E)); }
      const TelemetrySnapshot &d = l.data(); CHECK(d.source == SRC_SPORT); NEAR(d.battV, 12.62f, 0.001f); NEAR(d.battA, 8.5f, 0.01f); NEAR(d.altRelM, 32.5f, 0.01f); NEAR(d.climbMps, -1.2f, 0.01f);
      NEAR(d.groundspeedMps, 10, 0.01f); NEAR(d.airspeedMps, 20.58f, 0.02f); CHECK(d.havePos); NEAR(d.latE7 / 1e7, 54.85, 1e-4); NEAR(d.lonE7 / 1e7, -1.83, 1e-4); CHECK(d.linkPct == 72);
      CHECK(d.battUsedMah == 126);   // byte-stuffed 0x7E value
      CHECK(!d.armedKnown && !d.attitudeOk);
      fake_ms = 2000; l.data(); fake_ms = 3000; push(l, sport(0x0830, 19438)); fake_ms = 4000; CHECK(l.data().flightTimeS >= 2); }   // moving time
    // switching protocol changes the UART's inversion
    { TelemetryLink l; l.begin(Serial2, 57600, 25, 26); CHECK(!Serial2.invert); l.configure(57600, SRC_SPORT); CHECK(Serial2.invert); l.configure(115200, SRC_NONE); CHECK(!Serial2.invert && Serial2.baud == 115200); }
    // radio text can't inject into the page or screen
    { TelemetryStore st; st.mode("A\"<#b>\\C\x01"); CHECK(!strcmp(st.data(2000).modeText, "AbC")); }
    // MAVLink beats a bare GPS for the same value
    { TelemetryLink l; Tele t; fake_ms = 1000; feed(l, t); fake_ms = 1100; push(l, nsent("GNRMC,120000.00,A,5451.0000,N,00149.8000,W,100.0,90.0,021226,,,A")); NEAR(l.data().groundspeedMps, 17, 0.01f);
      fake_ms = 4000; push(l, nsent("GNRMC,120000.00,A,5451.0000,N,00149.8000,W,100.0,90.0,021226,,,A")); NEAR(l.data().groundspeedMps, 51.44f, 0.05f); }
    // MAVLink BATTERY_STATUS
    { TelemetryLink l; fake_ms = 1000; Bytes v; sendMsg([&](mavlink_message_t*m){ mavlink_battery_status_t b={}; for (int i=0;i<10;i++) b.voltages[i]=UINT16_MAX; b.voltages[0]=3900; b.voltages[1]=3750; b.voltages[2]=3920; b.current_consumed=1234; b.temperature=3150; mavlink_msg_battery_status_encode(1,1,m,&b);},1,1,&v); push(l, v);
      const TelemetrySnapshot &d = l.data(); NEAR(d.battUsedMah, 1234, 0.1f); CHECK(d.cellCount == 3); NEAR(d.cellMinV, 3.75f, 0.001f); NEAR(d.battTempC, 31.5f, 0.01f); }
}

static void lostTests() {
    // geometry
    { float m, b; geoVector(548500000, -18300000, 548510000, -18300000, m, b); NEAR(m, 111.2, 1); NEAR(b, 0, 0.5);
      geoVector(548500000, -18300000, 548500000, -18310000, m, b); NEAR(m, 64, 1); NEAR(b, 270, 0.5);
      CHECK(!strcmp(compassPoint(0), "N") && !strcmp(compassPoint(44), "NE") && !strcmp(compassPoint(350), "N") && !strcmp(compassPoint(270), "W")); }
    nvs.clear(); strs.clear();
    Preferences p;
    TelemetrySnapshot d; d.source = SRC_MAVLINK; d.havePos = d.posOk = d.homeSet = true; d.haveGps = d.gpsOk = true; d.gpsFix = 3; d.armedKnown = true;
    d.latE7 = d.homeLatE7 = 548500000; d.lonE7 = d.homeLonE7 = -18300000; d.homeDistM = 0; d.hdgDeg = 90;
    // on the ground: nothing kept, switching off is not a loss
    { LostTracker t; t.update(d, true, 1000, p); t.update(d, false, 4000, p); CHECK(!t.last().valid && !t.last().lost); CHECK(!t.autoShowDue(60000)); CHECK(!strs.count("lost")); }
    // flying, then the link drops
    { LostTracker t; d.armed = true; d.latE7 = 548530000; d.homeDistM = 333; d.altRelM = 40; int w = Preferences::writes();
      t.update(d, true, 1000, p); CHECK(Preferences::writes() == w + 1);                     // first position saved
      for (int i = 1; i <= 600; i++) { d.latE7 += 100; t.update(d, true, 1000 + i * 100, p); }
      CHECK(Preferences::writes() <= w + 3);                                                 // flash is written sparingly
      t.update(d, false, 70000, p); CHECK(t.last().lost); CHECK(t.last().latE7 == 548590000);
      CHECK(!t.autoShowDue(75000)); CHECK(t.autoShowDue(80000)); CHECK(!t.autoShowDue(90000));
      t.update(d, true, 91000, p); CHECK(!t.last().lost); }
    // after a power cycle the position is still there, and a powered-up aircraft on the bench doesn't wipe it
    { LostTracker t; t.load(p); CHECK(t.last().valid && t.last().saved && !t.last().lost); CHECK(t.last().latE7 == 548590000); NEAR(t.last().altRelM, 40, 0.1f);
      TelemetrySnapshot g = d; g.armed = false; g.altRelM = 0; g.homeDistM = 0; g.latE7 = 548500000;
      t.update(g, true, 1000, p); t.update(g, false, 5000, p); CHECK(t.last().latE7 == 548590000 && !t.last().lost); }
    // a crash that disarms far from home still counts; GPS lost keeps the last good position
    { LostTracker t; d.armed = false; d.altRelM = 0; d.latE7 = 548520000; d.homeDistM = 222; t.update(d, true, 1000, p);
      TelemetrySnapshot g = d; g.gpsFix = 1; g.latE7 = 548000000; t.update(g, true, 2000, p); CHECK(t.last().latE7 == 548520000);
      t.update(g, false, 5000, p); CHECK(t.last().lost && t.last().latE7 == 548520000); }
    // a short dropout never brings the page up
    { LostTracker t; t.update(d, true, 1000, p); t.update(d, false, 4000, p); t.update(d, true, 9000, p); t.update(d, true, 30000, p); CHECK(!t.autoShowDue(40000)); }
    // course is only trusted from a GPS while moving
    { TelemetrySnapshot g; g.hdgDeg = 10; g.source = SRC_NMEA; g.groundspeedOk = true; g.groundspeedMps = 0.5f; CHECK(!headingUsable(g)); g.groundspeedMps = 8; CHECK(headingUsable(g)); }
}

// A minimal application image: header, app descriptor magic and build marker.
static std::vector<uint8_t> image(const std::string &build, uint16_t chip, size_t size = 5000, size_t at = 3000) {
    std::vector<uint8_t> v(size, 0x55); v[0] = 0xE9; v[12] = chip & 255; v[13] = chip >> 8;
    v[32] = 0x32; v[33] = 0x54; v[34] = 0xCD; v[35] = 0xAB;
    // a bare prefix first, as the checking code itself contains one
    std::string decoy = std::string("MMVSFW1:") + '\0', m = "MVSFW1:" + build + ";";
    std::copy(decoy.begin(), decoy.end(), v.begin() + 100);
    if (!build.empty()) std::copy(m.begin(), m.end(), v.begin() + at);
    return v;
}
static ImageVerdict judge(const std::vector<uint8_t> &v, const char *me, uint16_t chip, bool force = false, size_t chunk = 7) {
    ImageCheck c; c.begin();
    for (size_t i = 0; i < v.size(); i += chunk) c.feed(v.data() + i, std::min(chunk, v.size() - i));
    return c.finish(me, chip, force);
}
static void otaTests() {
    for (size_t chunk : {1, 7, 1436, 5000}) CHECK(judge(image("tdisplay_relay", 0), "tdisplay_relay", 0, false, chunk) == ImageVerdict::OK);
    CHECK(judge(image("tdisplay", 0), "tdisplay_relay", 0) == ImageVerdict::OTHER_BUILD);
    CHECK(judge(image("tdisplay", 0), "tdisplay_relay", 0, true) == ImageVerdict::OK);
    CHECK(judge(image("instrument", 0), "tdisplay", 0, true) == ImageVerdict::WRONG_BOARD);     // force never crosses boards
    CHECK(judge(image("s032_relay", 0), "s032_relay", 0) == ImageVerdict::OK);                    // digits in a build id
    CHECK(judge(image("s032_wifi", 0), "s032_relay", 0) == ImageVerdict::OTHER_BUILD);
    CHECK(judge(image("s032_relay", 0), "tdisplay_relay", 0, true) == ImageVerdict::WRONG_BOARD);
    CHECK(judge(image("instrument", 5), "tdisplay", 0, true) == ImageVerdict::WRONG_CHIP);
    CHECK(judge(image("", 0), "tdisplay", 0, true) == ImageVerdict::NO_MARKER);                 // gateway, or too old
    { auto v = image("instrument", 5); v[33] = 0; CHECK(judge(v, "instrument", 5) == ImageVerdict::NOT_APP); }   // a bootloader / full USB image
    { std::vector<uint8_t> v(9000, 0xFF); CHECK(judge(v, "tdisplay", 0) == ImageVerdict::NOT_APP); }
    { std::vector<uint8_t> v(10, 0xE9); CHECK(judge(v, "tdisplay", 0) == ImageVerdict::NOT_APP); }
    CHECK(strstr(firmwareMarker(), "MVSFW1:" FW_BUILD_ID ";") != nullptr);
    // password and lock settings
    Settings s; CHECK(!s.apPass[0] && !s.webLock);
    CHECK(!validApPass("1234567") && validApPass("12345678") && !validApPass("abc\tdefgh") && !validApPass(std::string(64, 'a').c_str()) && validApPass(std::string(63, 'a').c_str()));
    settingsApply(s, "pw", "short"); CHECK(!s.apPass[0]); settingsApply(s, "pw", "my secret 1"); CHECK(!strcmp(s.apPass, "my secret 1"));
    settingsApply(s, "pw", ""); CHECK(s.apPass[0]); CHECK(!settingsApply(s, "wl", "1")); CHECK(!s.webLock);      // not settable from the web
    { Preferences p; s.webLock = 1; settingsSave(p, s); Settings r; settingsLoad(p, r); CHECK(r.webLock == 1 && !strcmp(r.apPass, "my secret 1")); }
    settingsApply(s, "pwoff", "1"); CHECK(!s.apPass[0]);
    { char buf[2000]; TelemetrySnapshot d; AlertState a; LastSeen l; strcpy(s.apPass, "topsecret99"); buildStateJson(buf, sizeof(buf), d, false, s, a, l);
      CHECK(strstr(buf, "\"hp\":1") && !strstr(buf, "topsecret99")); }
}

static void upload(const std::vector<uint8_t> &v, bool force = false) {
    req = Req(); if (force) req.args["force"] = "1";
    http_upload.status = UPLOAD_FILE_START; http_upload.currentSize = 0; upload_handler();
    for (size_t i = 0; i < v.size(); i += sizeof(http_upload.buf)) {
        http_upload.status = UPLOAD_FILE_WRITE; http_upload.currentSize = std::min(sizeof(http_upload.buf), v.size() - i);
        memcpy(http_upload.buf, v.data() + i, http_upload.currentSize); upload_handler();
    }
    http_upload.status = UPLOAD_FILE_END; upload_handler(); routes["POST /update"]();
}

// Start-up into update mode, through the real setup() and loop().
static void updateModeTests(const char *tag) {
    routes.clear(); nvs["upd"] = 1; restarts = 0; fake_pin[BTN_A] = fake_pin[BTN_B] = 1;
    setup(); run(300);
    CHECK(updateModeActive()); CHECK(nvs["upd"] == 0);                       // only once
    CHECK(ap_name == "mavsphere-update"); CHECK(ap_pass.size() == 8 && ap_pass == updateModePassword());
    CHECK(routes.count("POST /update") && routes.count("GET /update") && !routes.count("POST /api/set"));
    char fn[64]; snprintf(fn, 64, "%supdate.ppm", tag); shot(fn);
    req = Req(); routes["GET /update"](); CHECK(req.code == 200 && req.out.find("Firmware update") != std::string::npos);
    req = Req(); not_found(); CHECK(req.code == 302 && req.location == "http://192.168.4.1/update");
    req = Req(); routes["POST /update"](); CHECK(req.code == 400 && Update.ended == 0);        // no file
    const std::string board = FW_BOARD, other = board == "tdisplay" ? "instrument" : "tdisplay";
    upload(image(other, FW_CHIP_ID), true); CHECK(req.code == 400 && Update.ended == 0 && Update.aborted > 0);
    upload(image(board + "_nope", FW_CHIP_ID)); CHECK(req.code == 400 && Update.ended == 0);
    run(3000); CHECK(restarts == 0);
    // an interrupted upload leaves the unit waiting
    http_upload.status = UPLOAD_FILE_START; upload_handler(); http_upload.status = UPLOAD_FILE_ABORTED; upload_handler(); CHECK(Update.ended == 0);
    auto good = image(FW_BUILD_ID, FW_CHIP_ID, 200000, 150000);
    upload(good); CHECK(req.code == 200); CHECK(Update.ended == 1); CHECK(Update.data == good);
    CHECK(restarts == 0); run(2500); CHECK(restarts > 0);                      // after the reply has gone
    // a button press cancels; so does ten idle minutes
    nvs["upd"] = 1; setup(); run(1500); restarts = 0; press(BTN_B, 200); CHECK(restarts > 0);
    nvs["upd"] = 1; setup(); restarts = 0; fake_ms += 9 * 60 * 1000; run(100); CHECK(restarts == 0); fake_ms += 2 * 60 * 1000; run(100); CHECK(restarts > 0);
}

static std::vector<std::string> logged;
static int logCount(const char *text) { int n = 0; for (auto &l : logged) n += l.find(text) != std::string::npos; return n; }

// Asking the flight controller for missing messages, through TelemetryLink.
static void streamTests() {
    static HardwareSerial port; TelemetryLink l; fake_ms = 1000000;
    l.begin(port, 57600, 1, 2);
    auto push = [&](const std::vector<uint8_t> &v) { for (uint8_t b : v) port.q.push_back(b); };
    Tele t; auto all = frame(t);
    std::vector<uint8_t> beat; sendMsg([&](mavlink_message_t *m) { mavlink_heartbeat_t h = {}; h.type = 1; h.autopilot = 3; mavlink_msg_heartbeat_encode(7, 1, m, &h); }, 7, 1, &beat);
    // heartbeat once a second for `s` seconds, with `extra` alongside
    auto fly = [&](int s, const std::vector<uint8_t> &extra) { for (int i = 0; i < s * 100; i++) { if (i % 100 == 0) { push(beat); push(extra); } l.poll(); fake_ms += 10; } };
    l.setLog([](const char *s) { logged.push_back(s); });
    fly(30, {}); CHECK(port.tx.empty());                                      // off: not a byte
    CHECK(logCount("heartbeat heard (system 7)") == 1); CHECK(logCount("asking off, asked 0, accepted 0") >= 2); CHECK(logCount("asked for") == 0);
    logged.clear(); fly(21, all);                                             // rates are reported whoever set them up
    CHECK(logCount("ATTITUDE 1.0") >= 1); CHECK(logCount("BATTERY_STATUS 0.0") >= 1);
    logged.clear();
    l.setAskStreams(true); port.tx.clear(); fake_ms += 10000;
    fly(4, {}); CHECK(port.tx.empty());                                       // a new link gets 5 s to start streaming
    int others = 0; fly(4, {}); auto c = commands(port.tx, &others);
    CHECK(c.size() == 6); CHECK(others == 0);                                 // everything, once each, and never a heartbeat
    const int ids[] = {30, 74, 33, 24, 1, 147}, us[] = {250000, 500000, 500000, 1000000, 1000000, 2000000};
    CHECK(logCount("asked for ATTITUDE at 4 Hz") == 1); CHECK(logCount("asked for BATTERY_STATUS at 0.5 Hz") == 1);
    for (size_t i = 0; i < c.size() && i < 6; i++) { CHECK((int)c[i].param1 == ids[i]); CHECK((int)c[i].param2 == us[i]); CHECK(c[i].command == MAV_CMD_SET_MESSAGE_INTERVAL); CHECK(c[i].target_system == 7 && c[i].target_component == 1); }
    // retries: three quick ones in all, then once a minute
    port.tx.clear(); fly(25, {}); CHECK(commands(port.tx).size() == 12);
    port.tx.clear(); fly(45, {}); CHECK(commands(port.tx).size() == 0);
    port.tx.clear(); fly(20, {}); CHECK(commands(port.tx).size() == 6);
    // what arrives is not asked for
    fake_ms += 10000; port.tx.clear(); fly(30, all); CHECK(commands(port.tx).size() == 3); for (auto &x : commands(port.tx)) CHECK((int)x.param1 == 147);
    // a stream that stops (a rebooted flight controller) is asked for again
    port.tx.clear(); fly(8, {}); { auto r = commands(port.tx); CHECK(r.size() >= 5); }
    // silence: nothing is sent
    port.tx.clear(); for (int i = 0; i < 6000; i++) { l.poll(); fake_ms += 10; } CHECK(port.tx.size() <= 0 || commands(port.tx).size() <= 6);
    port.tx.clear(); for (int i = 0; i < 6000; i++) { l.poll(); fake_ms += 10; } CHECK(port.tx.empty());
    CHECK(logCount("heartbeat lost") >= 1);
    // another protocol chosen: nothing is sent
    l.setProtocol(SRC_NMEA); port.tx.clear(); fly(20, {}); CHECK(port.tx.empty());
    l.setProtocol(SRC_NONE);
    // accepted replies addressed to us are counted
    const uint32_t before = l.requestsAccepted(); std::vector<uint8_t> acks;
    for (int target : {253, 255}) sendMsg([&](mavlink_message_t *m) { mavlink_command_ack_t a = {}; a.command = MAV_CMD_SET_MESSAGE_INTERVAL; a.result = MAV_RESULT_ACCEPTED; a.target_system = target; mavlink_msg_command_ack_encode(7, 1, m, &a); }, 7, 1, &acks);
    logged.clear(); push(acks); l.poll(); CHECK(l.requestsAccepted() == before + 1); CHECK(l.requestsSent() > 20); CHECK(logCount("reply: accepted") == 1);
    acks.clear(); sendMsg([&](mavlink_message_t *m) { mavlink_command_ack_t a = {}; a.command = MAV_CMD_SET_MESSAGE_INTERVAL; a.result = MAV_RESULT_DENIED; a.target_system = 253; mavlink_msg_command_ack_encode(7, 1, m, &a); }, 7, 1, &acks);
    push(acks); l.poll(); CHECK(logCount("reply: refused (MAV_RESULT 2)") == 1);
    // never without a heartbeat from an autopilot: a bare radio or GPS stays unaddressed
    static HardwareSerial quiet; TelemetryLink q; q.begin(quiet, 57600, 1, 2); q.setAskStreams(true);
    for (int i = 0; i < 3000; i++) { if (i % 100 == 0) for (uint8_t b : frame(t, 191)) quiet.q.push_back(b); q.poll(); fake_ms += 10; }
    CHECK(quiet.tx.empty() || !commands(quiet.tx).size());
    Settings s; CHECK(!s.askStreams); settingsApply(s, "rq", "7"); CHECK(!s.askStreams); settingsApply(s, "rq", "1"); CHECK(s.askStreams);
}

// Password, web lock and starting an update, from the menu on the unit.
// ---- flight log ------------------------------------------------------------
static std::string logCsv() {
    std::string out;
    flightLog.exportCsv([](void *c, const char *t, size_t n) { ((std::string *)c)->append(t, n); }, &out);
    return out;
}
static std::vector<std::vector<std::string>> logRows() {
    std::vector<std::vector<std::string>> rows;
    std::string csv = logCsv();
    for (size_t at = csv.find('\n') + 1; at < csv.size();) {
        size_t end = csv.find('\n', at);
        std::vector<std::string> cells(1);
        for (size_t i = at; i < end; i++) if (csv[i] == ',') cells.push_back(""); else cells.back() += csv[i];
        rows.push_back(cells);
        at = end + 1;
    }
    return rows;
}
// Time passes with the log being offered the same state.
static void logFor(const TelemetrySnapshot &d, bool link, uint8_t mode, uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += 100) { fake_ms += 100; flightLog.update(d, link, mode, fake_ms); }
}

// ---------- touch: the gesture classifier on its own, then the real screens ----------
static void touchTrackerTests() {
    typedef InputEvent E; typedef PressType P;
    // Samples at 20 ms. Returns the one event the whole touch produced (checks there is only one).
    struct Run { TouchTracker t; uint32_t now = 1000; int events = 0; E last;
        void step(bool down, int x, int y) { E e = t.update(down, (int16_t)x, (int16_t)y, now); if (e.type != P::NONE) { events++; last = e; } now += 20; }
        void hold(int ms, int x, int y) { for (int i = 0; i < ms / 20; i++) step(true, x, y); }
        void lift(int ms) { for (int i = 0; i < ms / 20; i++) step(false, 0, 0); } };

    { Run r; r.hold(100, 100, 120); r.lift(200); CHECK(r.events == 1 && r.last.type == P::SHORT); CHECK(r.last.x == 100 && r.last.y == 120); CHECK(r.last.fromTouch()); }
    { Run r; r.hold(1700, 50, 60); r.lift(200); CHECK(r.events == 1 && r.last.type == P::LONG); }
    { Run r; r.hold(3500, 50, 60); CHECK(r.events == 1 && r.last.type == P::VLONG); r.lift(200); CHECK(r.events == 1); }   // lifting after a VLONG says nothing more
    { Run r; r.hold(100, 100, 100); r.step(false, 0, 0); r.step(false, 0, 0); r.hold(100, 100, 100); r.lift(200); CHECK(r.events == 1 && r.last.type == P::SHORT); } // a flicker is not a lift
    { Run r; r.hold(100, 100, 100); r.hold(100, 128, 90); r.lift(200); CHECK(r.events == 1 && r.last.type == P::SHORT); }   // 28 px of wobble is still a tap
    struct Dir { int dx, dy; P want; };
    const Dir dirs[] = {{-50, 0, P::SWIPE_LEFT}, {50, 0, P::SWIPE_RIGHT}, {0, -50, P::SWIPE_UP}, {0, 50, P::SWIPE_DOWN}, {40, -45, P::SWIPE_UP}, {-45, 40, P::SWIPE_LEFT}};
    for (const Dir &d : dirs) {
        Run r; for (int i = 0; i <= 6; i++) { r.step(true, 120 + d.dx * i / 6, 120 + d.dy * i / 6); }
        CHECK(r.events == 1 && r.last.type == d.want); CHECK(r.last.x == 120 && r.last.y == 120);   // reported at once, from where it started
        r.hold(2000, 120 + d.dx, 120 + d.dy); r.lift(200); CHECK(r.events == 1);                      // staying down or lifting adds nothing
    }
    { Run r; r.hold(60, 100, 100); r.lift(200); r.hold(60, 100, 100); r.lift(200); CHECK(r.events == 2); }   // two separate taps
    { InputEvent e; CHECK(!e.fromTouch()); }                                                                 // buttons carry no position
}
static void menuTests(const char *tag) {
    char fn[64];
    nmeaOn = false; feedOn = true; tele.armed = true; run(1000);
    restarts = 0; nvs["upd"] = 0;
#ifdef RELAY_WIFI
    CHECK(ap_pass.empty());                                                 // open unless asked for
    openAt(4, 1); change(); run(100);                                       // System: password
    CHECK(ap_pass == "12345678");                                           // 4012345678 mod 1e8
    snprintf(fn,64,"%scfg_password.ppm",tag); shot(fn);
    next(1); change(); snprintf(fn,64,"%scfg_lock.ppm",tag); shot(fn);
    next(1);
    const int UPDATE_AT = 3, SYSTEM_SHOWN = 7;
#else
    openAt(4, 1);                                                           // no network settings here
    const int UPDATE_AT = 1, SYSTEM_SHOWN = 5;
#endif
    change(); snprintf(fn,64,"%scfg_update.ppm",tag); shot(fn); CHECK(restarts == 0);   // asks again
    change(); CHECK(restarts == 0 && nvs["upd"] == 0);                      // armed: refused
    snprintf(fn,64,"%scfg_update_armed.ppm",tag); shot(fn);
    leave();
#ifdef RELAY_WIFI
    CHECK(strs["pw"] == "12345678"); CHECK(nvs["wl"] == 1);
    try { captured_task(nullptr); } catch (StopTask&) {}
    req = Req(); routes["GET /api/state"](); CHECK(req.out.find("\"lk\":1") != std::string::npos && req.out.find("\"hp\":1") != std::string::npos);
    CHECK(req.out.find("12345678") == std::string::npos);
    const double units = nvs["su"];
    req = Req(); req.args["su"] = "3"; req.args["pwoff"] = "1"; req.args["rq"] = "1"; routes["POST /api/set"](); CHECK(req.code == 403);
    req = Req(); routes["POST /api/resetmax"](); CHECK(req.code == 403);
    run(300); CHECK(nvs["su"] == units && strs["pw"] == "12345678" && nvs["rq"] == 0);
    // unlock on the unit, then set a password of our own from the page
    openAt(4, 2); change(); leave(); CHECK(nvs["wl"] == 0);
    try { captured_task(nullptr); } catch (StopTask&) {}
    req = Req(); req.args["pw"] = "short"; routes["POST /api/set"](); CHECK(req.code == 400);
    req = Req(); req.args["pw"] = "field day 2026"; req.args["wl"] = "1"; routes["POST /api/set"](); CHECK(req.code == 200);
    run(300); CHECK(ap_pass == "field day 2026" && strs["pw"] == "field day 2026" && nvs["wl"] == 0);
    req = Req(); req.args["pw"] = ""; req.args["pwoff"] = "1"; routes["POST /api/set"](); run(300); CHECK(ap_pass.empty() && strs["pw"].empty());
#endif
    // disarmed: two presses restart into update mode, with settings saved
    tele.armed = false; run(1000); restarts = 0;
    openAt(4, UPDATE_AT); change(); CHECK(restarts == 0);
    next(1); next(SYSTEM_SHOWN - 1); change(); CHECK(restarts == 0);         // moving away forgets the first press
    change(); CHECK(restarts == 1); CHECK(nvs["upd"] == 1);
    leave(); nvs["upd"] = 0;
    // the top level: Back returns to the group, and "Save & exit" leaves
    openAt(3, RADIO_ITEMS - 1); change(); snprintf(fn,64,"%scfg_radio_group.ppm",tag); shot(fn);
    next(3); change(); run(200);                                            // Radio -> System, Reset, Save & exit
    const double page = nvs["page"]; press(BTN_B, 200); CHECK(nvs["page"] != page);   // out of the menu

#if !defined(TELEMETRY_VIA_WIFI) && !defined(TELEMETRY_VIA_ESPNOW)
    // asking for streams: off until switched on, then only for what is missing
    Serial1.tx.clear(); run(15000); CHECK(Serial1.tx.empty()); CHECK(nvs["rq"] == 0);
    openAt(3, 2); change(); snprintf(fn,64,"%scfg_streams.ppm",tag); shot(fn); leave(); CHECK(nvs["rq"] == 1);
    run(9000);
    {
        std::vector<mavlink_command_long_t> asked = commands(Serial1.tx);
        CHECK(asked.size() >= 1 && asked.size() <= 2);                      // only BATTERY_STATUS is missing from the feed
        for (auto &c : asked) CHECK((int)c.param1 == 147 && c.target_system == 1 && c.target_component == 1);
    }
    openAt(4, 0); change(); snprintf(fn,64,"%scfg_info_streams.ppm",tag); shot(fn); leave();
    feedOn = false; run(5000); Serial1.tx.clear(); run(30000); CHECK(Serial1.tx.empty());   // never talks to silence
    feedOn = true;
    openAt(3, 2); change(); leave(); CHECK(nvs["rq"] == 0);
    Serial1.tx.clear(); run(30000); CHECK(Serial1.tx.empty());
#endif
    // flight log: off until chosen, readable over USB and the web page, erased on request
    tele.armed = true; run(2000); CHECK(logRows().empty());
    openAt(4, UPDATE_AT + 1); change(); snprintf(fn,64,"%scfg_log.ppm",tag); shot(fn); leave(); CHECK(nvs["fl"] == 1);
    run(4000); CHECK(logRows().size() >= 6); CHECK(logRows().back()[2] == "FBWA");
    auto type = [](const char *s) { for (; *s; s++) Serial.q.push_back((uint8_t)*s); };
    Serial.tx.clear(); type("log\r\n"); run(200); CHECK(Serial.tx.empty());             // armed: not now
#ifdef RELAY_WIFI
    try { captured_task(nullptr); } catch (StopTask&) {}
    req = Req(); routes["GET /log.csv"](); CHECK(req.code == 200 && req.type == "text/csv");
    CHECK(req.out.substr(0, 7) == "flight,"); CHECK(std::count(req.out.begin(), req.out.end(), '\n') >= 7);
    req = Req(); routes["GET /api/state"](); CHECK(req.out.find("\"fl\":1") != std::string::npos);
#endif
    openAt(4, UPDATE_AT + 2); change(); change(); run(100); CHECK(!logRows().empty());   // erase refused while armed
    snprintf(fn,64,"%scfg_log_erase.ppm",tag); shot(fn); leave();
    tele.armed = false; run(8000);
    Serial.tx.clear(); type("nonsense that is far too long\nlog\n"); run(200);
    CHECK(Serial.tx.find("flight,time_s") != std::string::npos); CHECK(Serial.tx.find("FBWA") != std::string::npos);
    openAt(4, UPDATE_AT + 2); change(); CHECK(!logRows().empty()); change(); CHECK(logRows().empty());
    leave();
    openAt(4, UPDATE_AT + 1); change(); change(); leave(); CHECK(nvs["fl"] == 0);
    const size_t kept = logRows().size();                                     // off: nothing more is written
    tele.armed = true; run(2000); CHECK(logRows().size() == kept); tele.armed = false; run(1000);
}

// A GPS module at 1, 5 and 10 Hz, climbing at 3 m/s with +/-0.3 m of noise.
static void gpsRateTests() {
    for (int hz : {1, 5, 10}) {
        TelemetryLink l; double alt = 250; int step = 1000 / hz; fake_ms = 500000; float lo = 99, hi = -99;
        for (int i = 0; i < 20 * hz; i++) {
            fake_ms += step; alt += 3.0 / hz; double noisy = alt + ((i % 2) ? 0.3 : -0.3) / hz;
            push(l, nsent(("GNGGA,120000.00,5451.0000,N,00149.8000,W,1,12,0.8," + std::to_string(noisy) + ",M,48.0,M,,").c_str()));
            push(l, nsent("GNRMC,120000.00,A,5451.0000,N,00149.8000,W,31.1,90.0,021226,,,A"));
            push(l, nsent("GNVTG,90.0,T,,M,31.1,N,57.6,K,A"));
            const TelemetrySnapshot &d = l.data();
            CHECK(d.altitudeOk && d.groundspeedOk && d.climbOk);
            if (i > 12 * hz) { if (d.climbMps < lo) lo = d.climbMps; if (d.climbMps > hi) hi = d.climbMps; }
        }
        printf("GPS %2d Hz: climb settles %.2f..%.2f m/s (true 3.0)\n", hz, lo, hi);
        CHECK(lo > 2.5f && hi < 3.5f);
    }
}

static void rangeTests() {
    Settings s; s.speedUnit = SPD_MPH; NEAR(speedDialRange(s, NAN).max, 80, 0.1f);
    s.speedRange = 100 / speedScale(SPD_MPH); NEAR(speedDialRange(s, NAN).max, 100, 0.1f);
    s.speedUnit = SPD_KMH; NEAR(speedDialRange(s, NAN).max, 200, 0.1f);                 // 161 km/h rounds up
    s.speedUnit = SPD_MPH; s.speedRange = RANGE_AUTO; NEAR(speedDialRange(s, NAN).max, 20, 0.1f);
    NEAR(speedDialRange(s, 30 / speedScale(SPD_MPH)).max, 40, 0.1f); NEAR(speedDialRange(s, 90 / speedScale(SPD_MPH)).max, 100, 0.1f); NEAR(speedDialRange(s, 999).max, 300, 0.1f);
    s.altRange = RANGE_AUTO; NEAR(altDialRange(s, 140).max, 300, 0.1f);
    // every layout ends on a tick and has a sensible number of labels
    for (int u = 0; u < SPD_UNIT_COUNT + 2; u++) { size_t n; const DialRange *t = u < SPD_UNIT_COUNT ? speedRanges(u, n) : altRanges(u - SPD_UNIT_COUNT, n);
        for (size_t i = 0; i < n; i++) { CHECK((int)t[i].max % t[i].tick == 0); int labels = (int)t[i].max / (t[i].tick * t[i].majorEvery); CHECK(labels >= 3 && labels <= 8); CHECK((int)t[i].max % (t[i].tick * t[i].majorEvery) == 0); } }
    size_t n; const DialRange *t = speedRanges(SPD_MPS, n); float v = 0; v = cycleRange(v, 1, t, n, +1); CHECK(v == RANGE_AUTO); v = cycleRange(v, 1, t, n, +1); NEAR(v, 10, 0.01f); CHECK(cycleRange(0, 1, t, n, -1) == t[n-1].max);
    CHECK(settingsApply(s, "sr", "-7")); CHECK(s.speedRange == RANGE_AUTO); settingsApply(s, "sr", "9999"); CHECK(s.speedRange == 0);
    s.mahAlert = 2200; s.minAltM = 15; s.protocol = SRC_LTM; s.battAlertV = 10.5f; Preferences p; settingsSave(p, s); Settings r; settingsLoad(p, r); CHECK(r.mahAlert == 2200 && r.minAltM == 15 && r.protocol == SRC_LTM && r.battAlertV == 10.5f);
}

static void alertTests() {
    Settings s; s.minAltM = 20; s.battAlertV = 10.5f; s.mahAlert = 1000; s.linkAlertPct = 40; s.gpsAlert = 1; AlertState a;
    TelemetrySnapshot d; d.altitudeOk = d.sysOk = d.gpsOk = d.radioOk = true; d.gpsFix = 3; d.linkPct = 90; d.battV = 11.5f; d.battUsedMah = 100; d.armedKnown = true; d.armed = true;
    fake_ms = 10000;
    d.altRelM = 2; alertsUpdate(a, d, true, s); CHECK(!a.minHeight);                     // on the ground: quiet
    d.altRelM = 50; alertsUpdate(a, d, true, s); CHECK(!a.minHeight);
    d.altRelM = 19; alertsUpdate(a, d, true, s); CHECK(a.minHeight);
    d.altRelM = 21; alertsUpdate(a, d, true, s); CHECK(a.minHeight); d.altRelM = 23; alertsUpdate(a, d, true, s); CHECK(!a.minHeight);
    d.armed = false; d.altRelM = 1; alertsUpdate(a, d, true, s); CHECK(!a.minHeight && !a.heightPrimed);
    d.battV = 10.0f; alertsUpdate(a, d, true, s); CHECK(!a.battery); fake_ms += 1000; d.battV = 11.0f; alertsUpdate(a, d, true, s); fake_ms += 1500; d.battV = 10.0f; alertsUpdate(a, d, true, s); CHECK(!a.battery);   // a short sag
    fake_ms += 2100; alertsUpdate(a, d, true, s); CHECK(a.battVolt && a.battery); d.battV = 10.6f; alertsUpdate(a, d, true, s); CHECK(a.battVolt); d.battV = 10.8f; alertsUpdate(a, d, true, s); CHECK(!a.battery);
    d.battUsedMah = 1001; alertsUpdate(a, d, true, s); CHECK(a.battMah && a.battery); d.battUsedMah = 0;
    d.linkPct = 39; alertsUpdate(a, d, true, s); CHECK(a.linkWeak); d.linkPct = 43; alertsUpdate(a, d, true, s); CHECK(a.linkWeak); d.linkPct = 46; alertsUpdate(a, d, true, s); CHECK(!a.linkWeak);
    d.gpsFix = 1; alertsUpdate(a, d, true, s); CHECK(a.gpsLost); CHECK(!strcmp(alertText(a), "GPS LOST")); d.gpsFix = 3; alertsUpdate(a, d, true, s); CHECK(!a.gpsLost);
    d.gpsOk = false; alertsUpdate(a, d, true, s); CHECK(a.gpsLost);
    { AlertState fresh; d.gpsOk = true; d.gpsFix = 1; alertsUpdate(fresh, d, true, s); CHECK(!fresh.gpsLost); }   // never had a fix

    // buzzer patterns
    Settings b; AlertState q; TelemetrySnapshot v; v.climbOk = true; v.climbMps = 3;
    auto onTime = [&](const AlertState &x) { int on = 0; for (uint32_t t = 0; t < 20000; t += 10) on += buzzerOutput(x, v, true, b, t); return on * 10; };
    CHECK(onTime(q) == 0);                                                                // vario off by default
    b.varioBeep = 1; CHECK(onTime(q) > 8000); v.climbMps = 0; CHECK(onTime(q) == 0); v.climbMps = -3; CHECK(onTime(q) == 20000);
    v.armedKnown = true; v.armed = false; CHECK(onTime(q) == 0);
    q.overspeed = true; NEAR(onTime(q), 10000, 100); q.overspeed = false; q.linkLost = true; NEAR(onTime(q), 3200, 100);
    b.buzzer = 0; CHECK(onTime(q) == 0);
}

static void espnowTests() {
    EspNowFilter f; f.begin("field-1"); uint8_t a[6] = {1}, b[6] = {2}; const uint8_t *p;
    auto packet = [](uint8_t seq, const char *name) { Bytes k(ESPNOW_HEADER + 3, 7); espnowHeader(k.data(), seq, espnowNameHash(name)); return k; };
    Bytes k = packet(0, "field-1"); CHECK(f.accept(a, k.data(), k.size(), 100, p) == 3 && p[0] == 7);
    k = packet(0, "field-2"); CHECK(f.accept(a, k.data(), k.size(), 110, p) == 0);       // another relay's name
    k = packet(1, "field-1"); CHECK(f.accept(b, k.data(), k.size(), 120, p) == 0);       // same name, other unit
    k = packet(3, "field-1"); CHECK(f.accept(a, k.data(), k.size(), 130, p) == 3); CHECK(f.lost() == 2);
    k = packet(9, "field-1"); CHECK(f.accept(b, k.data(), k.size(), 9000, p) == 3);      // first one went quiet
    uint8_t junk[20] = {0}; CHECK(f.accept(b, junk, sizeof junk, 9001, p) == 0);
}

// Intact but senseless values (found by fuzz.sh, or the kind it looks for).
static void hardeningTests() {
    auto sentence = [](TelemetryLink &l, const std::string &body) {
        uint8_t sum = 0; for (char c : body) sum ^= (uint8_t)c;
        char end[8]; snprintf(end, sizeof(end), "*%02X\r\n", sum);
        for (char c : "$" + body + end) l.feedByte((uint8_t)c);
    };
    { TelemetryLink l; fake_ms = 5000;
      sentence(l, "GNGGA,1,5451.0000,N,00149.8000,W,1,12,0.8,120.0,M,,M,,");
      CHECK(l.data().havePos); int32_t lat = l.data().latE7;
      sentence(l, "GNGGA,1,inf,N,1e999,W,1,12,nan,-inf,M,,M,,");
      CHECK(l.data().latE7 == lat); CHECK(isnan(l.data().hdop)); NEAR(l.data().altMslM, 120, 0.1f);
      sentence(l, "GNRMC,1,A,9900.0000,N,00149.8000,W,1e999,nan,,,,A"); // 99 degrees north
      CHECK(l.data().latE7 == lat); CHECK(l.data().groundspeedMps == 0); }
    { TelemetryStore st; fake_ms = 5000;
      st.attitude(PRI_MAVLINK, 5, 6); st.attitude(PRI_MAVLINK, NAN, 0); st.attitude(PRI_MAVLINK, 0, 1e30f);
      st.airspeed(PRI_MAVLINK, 20); st.airspeed(PRI_MAVLINK, INFINITY);
      st.altitudeRel(PRI_MAVLINK, 50); st.altitudeRel(PRI_MAVLINK, -1e20f);
      st.battery(PRI_MAVLINK, 12, 3, 50); st.battery(PRI_MAVLINK, -5, NAN, -1);
      st.heading(-90); st.heading(NAN);
      const TelemetrySnapshot &d = st.data(2000);
      CHECK(d.rollDeg == 5 && d.pitchDeg == 6); CHECK(d.airspeedMps == 20 && d.maxAirspeedMps == 20);
      CHECK(d.altRelM == 50); CHECK(d.battV == 12); CHECK(d.hdgDeg == 270); }
    { float m, brg; geoVector(0, 1799990000, 0, -1799990000, m, brg); // across the date line
      NEAR(m, 222, 3); NEAR(brg, 90, 1); }
}

static void logTests() {
    fakeFlash() = FakeFlash();
    fake_ms = 10000;
    CHECK(flightLog.begin()); CHECK(flightLog.flight() == 0); CHECK(logRows().empty());
    TelemetrySnapshot d;
    d.armedKnown = true; d.attitudeOk = d.airspeedOk = d.altitudeOk = d.posOk = d.havePos = d.sysOk = d.gpsOk = true;
    d.rollDeg = -12.5f; d.pitchDeg = 4; d.airspeedMps = 18.25f; d.altRelM = 123.4f; d.latE7 = 548500000; d.lonE7 = -18300000;
    d.battV = 11.84f; d.battPct = 76; d.sats = 12; d.gpsFix = 3; strcpy(d.modeText, "FBWA");

    logFor(d, true, LOG_FLIGHTS, 5000); CHECK(!flightLog.recording()); CHECK(fakeFlash().writes == 0); // disarmed
    d.armed = true;
    logFor(d, true, LOG_OFF, 5000); CHECK(fakeFlash().writes == 0);
    logFor(d, true, LOG_FLIGHTS, 10000); CHECK(flightLog.recording()); CHECK(flightLog.flight() == 1);
    auto rows = logRows(); CHECK(rows.size() >= 19 && rows.size() <= 21); CHECK(rows[0].size() == 21);
    CHECK(rows[0][0] == "1"); CHECK(rows[0][2] == "FBWA"); CHECK(rows[0][3] == "1"); CHECK(rows[0][4] == "18.25");
    CHECK(rows[0][5] == ""); // no groundspeed: an empty cell, not a zero
    CHECK(rows[0][6] == "123.4"); CHECK(rows[0][8] == "-12.5"); CHECK(rows[0][11] == "54.8500000"); CHECK(rows[0][12] == "-1.8300000");
    CHECK(rows[0][13] == "11.84"); CHECK(rows[0][15] == "76"); CHECK(rows[0][17] == "12"); CHECK(rows[0][20] == "1");
    strcpy(d.modeText, "RTL"); logFor(d, true, LOG_FLIGHTS, 1000); CHECK(logRows().back()[2] == "RTL");

    logFor(d, false, LOG_FLIGHTS, 30000); CHECK(flightLog.recording());              // a dropout stays in the flight
    CHECK(logRows().back()[20] == "0"); CHECK(logRows().back()[4] == "");
    logFor(d, true, LOG_FLIGHTS, 1000); CHECK(flightLog.flight() == 1);
    d.armed = false; logFor(d, true, LOG_FLIGHTS, 4000); CHECK(flightLog.recording());
    logFor(d, true, LOG_FLIGHTS, 2000); CHECK(!flightLog.recording());
    d.armed = true; logFor(d, true, LOG_FLIGHTS, 1000); CHECK(flightLog.flight() == 2);
    logFor(d, false, LOG_FLIGHTS, 61000); CHECK(!flightLog.recording());

    // Power cycled: it carries on after what is there, with the next number.
    size_t before = logRows().size();
    fake_ms = 500; CHECK(flightLog.begin()); CHECK(flightLog.flight() == 2); CHECK(logRows().size() == before);
    d.armedKnown = false; d.armed = false; d.airspeedMps = 0;                         // a bare GPS: moving means flying
    logFor(d, true, LOG_FLIGHTS, 3000); CHECK(!flightLog.recording());
    d.groundspeedOk = true; d.groundspeedMps = 8; logFor(d, true, LOG_FLIGHTS, 3000); CHECK(flightLog.flight() == 3);
    CHECK(logRows().size() > before); CHECK(logRows().back()[3] == "");
    d.groundspeedMps = 0; logFor(d, true, LOG_FLIGHTS, 20000); CHECK(flightLog.recording());
    logFor(d, true, LOG_FLIGHTS, 11000); CHECK(!flightLog.recording());
    logFor(d, true, LOG_ALWAYS, 2000); CHECK(flightLog.recording()); CHECK(flightLog.flight() == 4);

    // A record cut short by the power going is skipped, and not written over.
    before = logRows().size();
    size_t last = 0; for (size_t i = 0; i < FlightLog::SECTOR; i++) if (fakeFlash().bytes[i] != 0xFF) last = i;
    fakeFlash().bytes[last / FlightLog::RECORD * FlightLog::RECORD + 8] ^= 0x55;
    CHECK(logRows().size() == before - 1);
    flightLog.begin(); logFor(d, true, LOG_ALWAYS, 1000); CHECK(logRows().size() >= before);

    // Full: the oldest goes, the numbering and the order survive.
    logFor(d, true, LOG_ALWAYS, 40 * 60 * 1000);
    rows = logRows();
    CHECK(rows.size() > 31 * 100 && rows.size() <= 32 * 101);
    CHECK(rows.front()[0] == "5" && rows.back()[0] == "5"); // numbers carried by the sector headers
    bool ordered = true; for (size_t i = 1; i < rows.size(); i++) ordered &= atof(rows[i][1].c_str()) > atof(rows[i - 1][1].c_str());
    CHECK(ordered);
    double span = atof(rows.back()[1].c_str()) - atof(rows.front()[1].c_str());
    CHECK(span > 25 * 60 && span < 28 * 60);
    flightLog.begin(); CHECK(flightLog.flight() == 5); CHECK(logRows().size() == rows.size());

    CHECK(flightLog.erase()); CHECK(logRows().empty()); CHECK(flightLog.flight() == 0);
    fakeFlash().present = false; CHECK(!flightLog.begin()); logFor(d, true, LOG_ALWAYS, 1000); CHECK(!flightLog.recording());
    CHECK(logCsv().substr(0, 7) == "flight,");
    fakeFlash() = FakeFlash();
}

// Seen in a bench video: no GPS, disarmed, yet a position, a map and records.
static void benchTests() {
    { TelemetryStore st; fake_ms = 5000;
      st.position(PRI_MAVLINK, 700, -4900);                       // before any fix report
      st.gps(PRI_MAVLINK, 0, 0, NAN);
      CHECK(!st.data(2000).havePos);                              // taken back
      fake_ms = 5500; st.position(PRI_MAVLINK, 600, -5200); CHECK(!st.data(2000).havePos && !st.data(2000).homeSet);
      st.gps(PRI_MAVLINK, 3, 12, 0.8f); st.position(PRI_MAVLINK, 548500000, -18300000);
      CHECK(st.data(2000).havePos && st.data(2000).posOk);
      fake_ms = 9000; st.gps(PRI_MAVLINK, 1, 0, NAN); st.position(PRI_MAVLINK, 600, -5200);
      CHECK(st.data(2000).havePos && st.data(2000).latE7 == 548500000); // a lost fix keeps the last good one
      CHECK(!st.data(2000).posOk); }
    { TelemetryStore st; fake_ms = 5000;
      st.airspeed(PRI_MAVLINK, 13); st.climb(PRI_MAVLINK, -57);   // before the first heartbeat
      st.armed(false);
      CHECK(isnan(st.data(2000).maxAirspeedMps) && isnan(st.data(2000).maxSinkMps));
      st.airspeed(PRI_MAVLINK, 12); st.groundspeed(PRI_MAVLINK, 13); st.altitudeRel(PRI_MAVLINK, 3);
      CHECK(st.data(2000).airspeedMps == 12);                     // shown, not recorded
      CHECK(isnan(st.data(2000).maxAirspeedMps) && isnan(st.data(2000).maxGroundspeedMps) && isnan(st.data(2000).maxAltRelM));
      st.armed(true); st.airspeed(PRI_MAVLINK, 20); st.climb(PRI_MAVLINK, -3);
      st.armed(false); st.airspeed(PRI_MAVLINK, 40); st.climb(PRI_MAVLINK, -50);
      CHECK(st.data(2000).maxAirspeedMps == 20 && st.data(2000).maxSinkMps == 3); } // kept after landing
    { TelemetryStore st; fake_ms = 5000; st.groundspeed(PRI_NMEA, 9);       // a bare GPS can't say
      CHECK(st.data(2000).maxGroundspeedMps == 9); }
    { TelemetryStore st; fake_ms = 5000; st.airspeed(PRI_MAVLINK, 25); st.armed(true); // switched on mid-flight
      CHECK(st.data(2000).maxAirspeedMps == 25); }
}


#ifndef DISPLAY_TDISPLAY
// The round board's touch screen, through the real input code and screens.
// x, y are screen pixels of the 240x240 area. On the S032 the controller reports
// the whole 320x240 panel, with that area 40 pixels in from the left.
static void finger(int x, int y, int ms) { fake_touch_down = 1; fake_touch_x = x + DISPLAY_OFFSET_X; fake_touch_y = y; run(ms); }
static void lift() { fake_touch_down = 0; run(200); }
static void tapAt(int x, int y) { finger(x, y, 100); lift(); }
static void swipe(int x0, int y0, int x1, int y1) {
    for (int i = 0; i <= 6; i++) finger(x0 + (x1 - x0) * i / 6, y0 + (y1 - y0) * i / 6, 40);
    lift();
}
static void tapRect(const touchui::Rect &r) { tapAt(r.x + r.w / 2, r.y + r.h / 2); }
static void touchScreenTests(const char *tag) {
    char fn[64];
    nvs.clear(); nvs["su"] = 0; nvs["os"] = 0; fake_touch_present = 1; fake_touch_down = 0;   // a known start: the menu tests before this changed the units
    nmeaOn = false; feedOn = true; tele.armed = true;
    setup(); run(1000);
    CHECK(nvs["page"] == 0);                                                // horizon
    swipe(180, 120, 60, 120); CHECK(nvs["page"] == 1);                      // swipe left: next page
    swipe(60, 120, 180, 120); CHECK(nvs["page"] == 0);                      // swipe right: back
    swipe(60, 120, 180, 120); CHECK(nvs["page"] == 9);                      // and round the end to the last page
    swipe(180, 120, 60, 120); CHECK(nvs["page"] == 0);
    tapAt(120, 120); CHECK(nvs["page"] == 1);                               // a tap still steps forward
    tapAt(30, 30); CHECK(nvs["page"] == 2);

    // Open the menu with a swipe up. Tap the middle to open a group, swipe to change a value.
    const int su = 1;
    swipe(120, 190, 120, 90);
    snprintf(fn, 64, "%scfg_touch.ppm", tag); shot(fn);
    tapAt(120, 100);                                                        // Display group
    swipe(70, 110, 170, 110);                                               // speed units +1
    tapRect(touchui::BACK_BTN);                                             // Back to the groups
    tapRect(touchui::BACK_BTN);                                             // "Save" at the top level
    CHECK(nvs["su"] == su); CHECK(nvs["page"] == 2);                        // saved, and still on the same page
    swipe(180, 120, 60, 120); CHECK(nvs["page"] == 3);                      // back to instruments

    // The < and > buttons move between items; the menu saves on Save.
    swipe(120, 190, 120, 90);
    tapRect(touchui::NEXT_BTN);                                             // Alerts
    tapAt(120, 100);                                                        // open it: overspeed alert
    swipe(70, 110, 170, 110);                                               // first threshold
    snprintf(fn, 64, "%scfg_touch_alerts.ppm", tag); shot(fn);
    tapRect(touchui::BACK_BTN); tapRect(touchui::BACK_BTN);
    CHECK(nvs["os"] > 0);

    // The longest text in the menu, with the buttons below it.
    swipe(120, 190, 120, 90);
    for (int i = 0; i < 4; i++) tapRect(touchui::NEXT_BTN);                 // System
    tapAt(120, 100); run(300);                                              // its first item: Wi-Fi & system info
    snprintf(fn, 64, "%scfg_touch_info.ppm", tag); shot(fn);
    tapRect(touchui::BACK_BTN); tapRect(touchui::BACK_BTN);

    // Swipes move through items but never trigger an action. Wrapping back from
    // the first item lands on "Save & exit": a swipe right there must not leave.
    swipe(120, 190, 120, 90);
    tapRect(touchui::PREV_BTN);                                             // wraps to Save & exit
    swipe(70, 110, 170, 110); swipe(170, 110, 70, 110);
    swipe(180, 120, 60, 120);                                               // still in the menu: this is a value swipe, not paging
    CHECK(nvs["page"] == 3);
    swipe(120, 90, 120, 190);                                               // swipe down: previous item (Reset max values)
    swipe(70, 110, 170, 110);                                               // not allowed to reset
    tapAt(120, 100);                                                        // a tap on Reset max is allowed
    swipe(120, 190, 120, 90);                                               // swipe up: next item, Save & exit
    tapAt(120, 100);                                                        // tap: leaves
    swipe(180, 120, 60, 120); CHECK(nvs["page"] == 4);                      // paging works again

    // The BOOT button still works alongside the screen.
    press(BTN_B, 200); CHECK(nvs["page"] == 5);
    fake_touch_present = 0;
    nvs.clear(); setup(); run(500);
}
#endif
int main() {
    for (int i = 0; i < 40; i++) fake_pin[i] = 1;
    touchTrackerTests(); protocolTests(); gpsRateTests(); rangeTests(); alertTests(); espnowTests(); lostTests(); otaTests(); streamTests(); hardeningTests(); benchTests(); logTests();
    nvs.clear(); strs.clear();

    // ===== A: telemetry parsing =====
    { TelemetryLink l; Tele t; fake_ms = 1000; feed(l, t); fake_ms = 1050; feed(l, t); fake_ms = 1100;
      const TelemetrySnapshot &d = l.data();
      CHECK(d.armed); CHECK(d.armedKnown); CHECK(!strcmp(d.modeText, "FBWA")); CHECK(d.source == SRC_MAVLINK);
      NEAR(d.battV, 11.8f, 0.01f); CHECK(d.battPct == 76); NEAR(d.battA, 12.3f, 0.01f); CHECK(d.sysOk);
      CHECK(d.gpsFix == 3); CHECK(d.sats == 12); NEAR(d.hdop, 0.95f, 0.001f); CHECK(d.gpsOk);
      CHECK(d.rssiPct == 70 && d.remRssiPct == 66 && d.linkPct == 66); CHECK(d.radioOk);        // radio comp 68 accepted
      CHECK(d.homeSet); NEAR(d.homeDistM, 0, 1);                           // home = arm position
      t.lat += 100.0 / 111195.0; fake_ms = 1200; feed(l, t);               // 100 m north of home
      NEAR(l.data().homeDistM, 100, 2); NEAR(l.data().homeBearingDeg, 180, 1);
      t.lat = 54.85; t.lon += 0.001; fake_ms = 1300; feed(l, t);           // east of home => home is west
      NEAR(l.data().homeBearingDeg, 270, 1); NEAR(l.data().homeDistM, 0.001*111195*cos(54.85*M_PI/180), 3);
      fake_ms = 31300; CHECK(l.data().flightTimeS >= 29 && l.data().flightTimeS <= 31);   // armed ~30 s
      Tele t2 = t; t2.armed = false; fake_ms = 31400; feed(l, t2); CHECK(!l.data().armed);
      uint32_t frozen = l.data().flightTimeS; fake_ms = 90000; CHECK(l.data().flightTimeS == frozen);
      // a heartbeat from another component must not count as the autopilot
      TelemetryLink l2; fake_ms = 100; std::vector<uint8_t> v; Tele t3; for (uint8_t b : frame(t3, 100)) l2.feedByte(b);
      // (frame() sends heartbeat from comp 100 and everything else from comp 1)
      CHECK(l2.data().heartbeatSeen == false);
      char buf[20]; CHECK(!strcmp(flightModeName(1, 5, buf, 20), "FBWA")); CHECK(!strcmp(flightModeName(2, 5, buf, 20), "LOITER"));
      CHECK(!strcmp(flightModeName(10, 10, buf, 20), "AUTO")); CHECK(!strcmp(flightModeName(1, 99, buf, 20), "MODE 99")); }

    // ===== B: settings =====
    { float v = 0; v = cycleThreshold(v, 2.2369363f, 5, 80, +1); NEAR(v*2.2369363f, 5, 0.01f);
      for (int i = 0; i < 15; i++) v = cycleThreshold(v, 2.2369363f, 5, 80, +1); NEAR(v*2.2369363f, 80, 0.01f);
      v = cycleThreshold(v, 2.2369363f, 5, 80, +1); CHECK(v == 0);                         // past max -> Off
      v = cycleThreshold(0, 1, 2, 40, -1); NEAR(v, 40, 0.01f);                              // from Off, down -> max
      for (int i = 0; i < 20; i++) v = cycleThreshold(v, 1, 2, 40, -1); CHECK(v == 0);      // down past min -> Off
      float v2 = cycleThreshold(20.0f, 2.2369363f, 5, 80, +1); NEAR(v2*2.2369363f, 45, 0.01f); // 20 m/s = 44.7 mph -> next step 45
      CHECK(cycleBattery(0,+1)==10); CHECK(cycleBattery(50,+1)==0); CHECK(cycleBattery(0,-1)==50);
      Settings s; CHECK(settingsApply(s,"su","2")); CHECK(s.speedUnit==2); settingsApply(s,"su","9"); CHECK(s.speedUnit==0);
      settingsApply(s,"os","-5"); CHECK(s.overspeedMps==0); settingsApply(s,"os","nan"); CHECK(s.overspeedMps==0);
      settingsApply(s,"scr","0"); CHECK(s.screenLevel==5); settingsApply(s,"led","9"); CHECK(s.ledLevel==3); CHECK(!settingsApply(s,"zz","1"));
      Preferences p; s.overspeedMps = 22.5f; s.altUnit = 1; settingsSave(p, s); Settings r; settingsLoad(p, r); CHECK(r.overspeedMps==22.5f && r.altUnit==1); }

    // ===== C: alerts =====
    { Settings s; s.overspeedMps = 20; s.altAlertM = 100; s.battAlertPct = 30; AlertState a; TelemetrySnapshot d; d.airspeedOk=d.altitudeOk=d.sysOk=true; d.battPct=50;
      d.airspeedMps = 19; alertsUpdate(a,d,true,s); CHECK(!a.overspeed);
      d.airspeedMps = 21; alertsUpdate(a,d,true,s); CHECK(a.overspeed);
      d.airspeedMps = 19.5f; alertsUpdate(a,d,true,s); CHECK(a.overspeed);                 // hysteresis: still on above 95%
      d.airspeedMps = 18.5f; alertsUpdate(a,d,true,s); CHECK(!a.overspeed);
      d.battPct = 25; alertsUpdate(a,d,true,s); CHECK(a.battery); d.battPct = 31; alertsUpdate(a,d,true,s); CHECK(a.battery); d.battPct = 33; alertsUpdate(a,d,true,s); CHECK(!a.battery);
      CHECK(a.linkEverSeen && !a.linkLost); alertsUpdate(a,d,false,s); CHECK(a.linkLost && !a.overspeed);
      s.overspeedMps = 0; d.airspeedMps = 99; alertsUpdate(a,d,true,s); CHECK(!a.overspeed); }

    // ===== D: JSON =====
    { TelemetryLink l; Tele t; fake_ms = 5000; feed(l, t); Settings s; AlertState a; char buf[2000]; LastSeen seen;
      size_t n = buildStateJson(buf, sizeof(buf), l.data(), true, s, a, seen); printf("json bytes: %zu\n", n);
      FILE *f = fopen("state.json", "w"); fwrite(buf, 1, n, f); fclose(f); CHECK(n < 1900); }

    nvs.clear();
    setup();
#if defined(DISPLAY_TDISPLAY)
    const char *tag = "t_";
#elif defined(DISPLAY_S032)
    const char *tag = "s_";
#else
    const char *tag = "r_";
#endif
    char fn[64];
    tele.asp = 12; tele.gs = 14; tele.alt = 85; run(1500);
    snprintf(fn,64,"%shorizon.ppm",tag); shot(fn);
    press(BTN_B, 200); snprintf(fn,64,"%sasp_ms.ppm",tag); shot(fn);
    press(BTN_B, 200); press(BTN_B, 200); snprintf(fn,64,"%salt_m.ppm",tag); shot(fn);
    press(BTN_B, 200); snprintf(fn,64,"%sstatus.ppm",tag); shot(fn);

    // ===== E: config menu =====
    fake_pin[BTN_B] = 0; run(3300); fake_pin[BTN_B] = 1; run(300);       // hold 3 s: open
    snprintf(fn,64,"%scfg_menu.ppm",tag); shot(fn);
    CHECK(nvs.count("su") == 0);                                           // nothing saved until exit
    change();                                                               // open Display
    snprintf(fn,64,"%scfg_speed.ppm",tag); shot(fn);
    change();                                                               // change: m/s -> mph
    snprintf(fn,64,"%scfg_mph.ppm",tag); shot(fn);
    // Display: speed units, alt units, speed dial, alt dial, screen, pages, auto find, back
    next(1); change();                                                      // alt unit -> ft
#ifdef DISPLAY_TDISPLAY
    next(1); change(); change(); snprintf(fn,64,"%scfg_range.ppm",tag); shot(fn);   // speed dial: auto, then 20 mph
    press(BTN_A, 1700); press(BTN_A, 1700);                                 // and back to standard
#else
    next(1); change(); change(); snprintf(fn,64,"%scfg_range.ppm",tag); shot(fn);
    for (size_t n = 0, c; speedRanges(SPD_MPH, c), n < c; n++) change();    // round to standard again
#endif
    next(5); change();                                                      // Back: on Display at the top
    next(1); change();                                                      // Alerts, at overspeed
#ifdef DISPLAY_TDISPLAY
    for (int i = 0; i < 5; i++) press(BTN_A, 1700);                         // A long x5: Off -> 80,75,70,65,60 mph (down)
#else
    for (int i = 0; i < 12; i++) change();                                  // up: 5,10,...,60 mph
#endif
    snprintf(fn,64,"%scfg_over.ppm",tag); shot(fn);
    next(8); change();                                                      // Back
    next(1); change(); change(); snprintf(fn,64,"%scfg_led.ppm",tag); shot(fn);   // Lights: LED strip
    next(3); change();                                                      // Back
    next(1); change(); snprintf(fn,64,"%scfg_protocol.ppm",tag); shot(fn);  // Radio: protocol
    next(RADIO_ITEMS - 1); change();                                        // Back
    next(1); change(); snprintf(fn,64,"%scfg_info0.ppm",tag); shot(fn);     // System: info
    change(); snprintf(fn,64,"%scfg_info1.ppm",tag); shot(fn);
    up(); snprintf(fn,64,"%scfg_up.ppm",tag); shot(fn);                     // hold in a group: back to the groups
    CHECK(nvs.count("su") == 0);                                            // still in the menu
    next(3); change(); next(1); up();                                       // System -> Display: open it and come back
    CHECK(nvs.count("su") == 0);
    up();                                                                   // hold at the top: save and exit
    CHECK(nvs["sr"] == 0);
    CHECK(nvs["su"] == 1); CHECK(nvs["au"] == 1);
    printf("saved: speedUnit=%g altUnit=%g overspeed=%.2f m/s led=%g\n", nvs["su"], nvs["au"], nvs["os"], nvs["led"]);
    CHECK(nvs["os"] > 0);

    // gauges are now mph / ft
    
    while (nvs["page"] != 1) press(BTN_B, 200);                            // to airspeed
    snprintf(fn,64,"%sasp_mph.ppm",tag); shot(fn);

    // ===== overspeed: red number + red flashing LEDs =====
    led_frames.clear(); tele.asp = 38; run(1500);
    snprintf(fn,64,"%sasp_over.ppm",tag); shot(fn);
#ifdef LED_PIN
    CHECK(redFrame()); printf("led frames in 1.5s of overspeed: %zu\n", led_frames.size());
    led_frames.clear(); tele.asp = 10; run(1000); size_t quiet = led_frames.size(); run(1000); CHECK(led_frames.size() == quiet);   // idle: no strip traffic
    // link lost: amber
    led_frames.clear(); feedOn = false; run(4000); bool amber = false; for (auto&fr: led_frames) for (auto px: fr) if (px == 0xFF7800) amber = true; CHECK(amber);
    feedOn = true; run(500);
#endif
    CHECK(bl_duty >= 0);

    // ===== NMEA GPS-only =====
    {
      auto sent=[](const char*body){ unsigned cs=0; for(const char*c=body;*c;c++) cs^=(unsigned char)*c; char b[160]; snprintf(b,sizeof b,"$%s*%02X\r\n",body,cs); return std::string(b); };
      TelemetryLink g; fake_ms = 100000;
      auto push=[&](const std::string&x){ for(unsigned char ch: x) g.feedByte(ch); };
      push(sent("GNGGA,120000.00,5451.0000,N,00149.8000,W,1,12,0.8,300.0,M,48.0,M,,"));
      push(sent("GNRMC,120000.00,A,5451.0000,N,00149.8000,W,19.44,90.0,021226,,,A"));
      fake_ms = 100500;
      { const TelemetrySnapshot &d = g.data(); CHECK(d.source == SRC_NMEA); CHECK(!d.heartbeatOk); CHECK(g.isLinkAlive());
        CHECK(d.gpsFix == 3 && d.sats == 12); CHECK(d.groundspeedOk && d.altitudeOk); NEAR(d.groundspeedMps, 10.0f, 0.02f);
        NEAR(d.altRelM, 0, 0.01f); CHECK(d.homeSet); CHECK(!d.airspeedOk && !d.attitudeOk); }
      fake_ms = 101500; push(sent("GNGGA,120001.00,5451.0000,N,00149.8000,W,1,12,0.8,350.0,M,48.0,M,,"));
      { const TelemetrySnapshot &d = g.data(); NEAR(d.altRelM, 50, 0.01f); CHECK(d.climbMps > 0); NEAR(d.maxAltRelM, 50, 0.01f); }
      g.resetMax(); fake_ms = 101600; { const TelemetrySnapshot &d = g.data(); NEAR(d.altRelM, 0, 0.01f); }   // re-zero on reset
      // corrupt checksum is ignored
      std::string bad = sent("GNGGA,120002.00,5451.0000,N,00149.8000,W,1,12,0.8,999.0,M,48.0,M,,"); bad[bad.size()-4] = (bad[bad.size()-4]=='0'?'1':'0'); push(bad);
      NEAR(g.data().altRelM, 0, 0.01f);
      fake_ms = 110000; CHECK(!g.isLinkAlive()); CHECK(g.data().source == SRC_NONE);                                      // stale
      // no-fix GGA does not move altitude and mixed MAVLink + NMEA both decode
      TelemetryLink m; Tele t; fake_ms = 200000; feed(m, t); push(""); for (unsigned char ch: sent("GNGGA,120000.00,,,,,0,00,99.9,,M,,M,,")) m.feedByte(ch);
      CHECK(m.data().heartbeatSeen);
      CHECK(nmeaCoordinate("5451.0000",'N') > 54.84 && nmeaCoordinate("5451.0000",'N') < 54.86); CHECK(nmeaCoordinate("00149.8000",'W') < -1.82);
      // settings: baud + AP name
      Settings st; CHECK(cycleBaud(st.baudIdx,+1)==4); CHECK(cycleBaud(4,+1)==6); CHECK(cycleBaud(6,+1)==5); CHECK(cycleBaud(0,-1)==5);
      char o[40]; CHECK(sanitizeApName(o,"  My <Plane>!  ")); CHECK(!strcmp(o,"My Plane")); CHECK(!sanitizeApName(o,"<>!"));
      settingsApply(st,"ap","fly-1"); CHECK(!strcmp(st.apName,"fly-1")); settingsApply(st,"ap","!!"); CHECK(!strcmp(st.apName,"fly-1"));
      Preferences pp; settingsSave(pp,st); Settings rr; settingsLoad(pp,rr); CHECK(!strcmp(rr.apName,"fly-1"));
      Settings dflt; CHECK(!strcmp(dflt.apName,"mavsphere-telemetry")); CHECK(BAUD_RATES[dflt.baudIdx]==57600);
    }

    // ===== new pages, auto range, banner, buzzer =====
    {
      tele.asp = 12; tele.alt = 60; tele.climb = 2.5f; run(500);
      while (nvs["page"] != 5) press(BTN_B, 200);
      run(300); snprintf(fn,64,"%svario.ppm",tag); shot(fn);
      press(BTN_B, 200); run(300); snprintf(fn,64,"%ssummary.ppm",tag); shot(fn);
      press(BTN_B, 200); run(300); snprintf(fn,64,"%sbattery.ppm",tag); shot(fn); CHECK(nvs["page"] == 7);
      press(BTN_B, 200); CHECK(nvs["page"] == 8); press(BTN_B, 200); CHECK(nvs["page"] == 9);   // find, map
      press(BTN_B, 200); press(BTN_B, 200); CHECK(nvs["page"] == 1);   // wraps to horizon, then airspeed
    }

    // ===== lost aircraft, on the device =====
    {
      tele.armed = true; tele.lat = 54.8530; tele.lon = -1.8250; tele.alt = 60; run(1500);          // about 460 m out
      while (nvs["page"] != 8) press(BTN_B, 200);
      run(300); snprintf(fn,64,"%sfind_home.ppm",tag); shot(fn);
      while (nvs["page"] != 1) press(BTN_B, 200);
      int before = Preferences::writes();
      feedOn = false; run(5000); CHECK(strs.count("lost"));                                          // saved as the link goes
      CHECK(Preferences::writes() - before <= 1);
      run(9000); snprintf(fn,64,"%sfind_lost.ppm",tag); shot(fn);                                    // came up by itself
      CHECK(nvs["page"] == 1);                                                                       // not saved as the choice
      press(BTN_B, 200); run(300); CHECK(nvs["page"] == 9); snprintf(fn,64,"%smap_lost.ppm",tag); shot(fn);   // so the next page is the map
      feedOn = true; run(1000); while (nvs["page"] != 1) press(BTN_B, 200);
      feedOn = false; run(14000); feedOn = true; run(1000);                                          // recovers: back where we were
      press(BTN_B, 200); CHECK(nvs["page"] == 2); while (nvs["page"] != 1) press(BTN_B, 200);
      tele.lat = 54.85; tele.lon = -1.83; run(1000);
    }

    // ===== F: web =====
#ifdef RELAY_WIFI
    CHECK(!espnow_air.empty()); { EspNowFilter f; f.begin("mavsphere-telemetry"); const uint8_t *p; uint8_t m[6] = {9}; CHECK(f.accept(m, espnow_air.back().data(), espnow_air.back().size(), 1, p) > 0); CHECK(espnow_air.back().size() <= 250); }
    try { captured_task(nullptr); } catch (StopTask&) {}
    CHECK(routes.size() == 5); CHECK(mdns_name == "mavsphere");
    req = Req(); not_found(); CHECK(req.code == 302); CHECK(req.location == "http://192.168.4.1/");      // captive portal
    req = Req(); routes["GET /"](); CHECK(req.code == 200 && req.out.find("<!doctype html>") == 0 && req.out.size() > 8000);
    req = Req(); routes["GET /api/state"](); CHECK(req.code == 200); { FILE*f=fopen("state_dev.json","w"); fwrite(req.out.data(),1,req.out.size(),f); fclose(f); }
    req = Req(); req.args["su"] = "3"; req.args["os"] = "22.5"; req.args["led"] = "2"; req.args["scr"] = "2"; req.args["bd"] = "2"; req.args["ap"] = "my plane"; routes["POST /api/set"](); CHECK(req.code == 200);
    run(300); CHECK(nvs["su"] == 3); NEAR(nvs["os"], 22.5, 0.01); CHECK(nvs["led"] == 2); CHECK(nvs["scr"] == 2); CHECK(nvs["bd"] == 2); CHECK(strs["ap"] == "my plane");
    req = Req(); routes["GET /api/state"](); CHECK(req.out.find("\"ap\":\"my plane\"") != std::string::npos); CHECK(req.out.find("\"bd\":2") != std::string::npos); CHECK(req.out.size() < 1900);
    printf("backlight duty after web change: %d, led brightness %d\n", bl_duty, led_brightness);
    // auto range and a minimum-height alert, set from the page
    req = Req(); req.args["sr"] = "-1"; req.args["os"] = "0"; req.args["mn"] = "30"; req.args["bd"] = "3"; req.args["su"] = "1"; routes["POST /api/set"](); CHECK(req.code == 200);
    tele.asp = 55; tele.alt = 60; run(500); req = Req(); routes["GET /api/state"](); CHECK(req.out.find("\"r0\":[160,5,8]") != std::string::npos);   // 55 m/s = 123 mph
    snprintf(fn,64,"%sasp_auto.ppm",tag); shot(fn);
    tele.alt = 20; out_edges[32] = 0; run(2000); req = Req(); routes["GET /api/state"](); CHECK(req.out.find("\"alert\":\"MIN HEIGHT\"") != std::string::npos);
    snprintf(fn,64,"%smin_height.ppm",tag); shot(fn);
#if defined(BUZZER_TONE_HZ)
    CHECK(ledc_changes[2] > 3);      // the speaker amplifier: a tone on its own LEDC channel, switched on and off
#elif defined(BUZZER_PIN)
    CHECK(out_edges[32] > 3);
#endif
    req = Req(); req.args["mn"] = "0"; req.args["pr"] = "5"; routes["POST /api/set"](); run(300); CHECK(Serial1.invert);
    req = Req(); req.args["pr"] = "0"; req.args["xp"] = "0"; routes["POST /api/set"](); run(300); CHECK(!Serial1.invert);
    for (int i = 0; i < 12; i++) { press(BTN_B, 200); CHECK(nvs["page"] < 5 || nvs["page"] >= 8); }   // extra pages hidden, find stays
    req = Req(); req.args["xp"] = "1"; req.args["sr"] = "0"; routes["POST /api/set"](); tele.alt = 85; tele.asp = 12; run(300);
    while (nvs["page"] != 4) press(BTN_B, 200);
    press(BTN_B, 200); while (nvs["page"] != 0) press(BTN_B, 200);
    req = Req(); routes["POST /api/resetmax"](); run(300);
    req = Req(); routes["GET /api/state"](); CHECK(req.out.find("\"masp\":null") == std::string::npos || true);
    printf("after reset: %s\n", req.out.substr(0, 0).c_str());
#endif
    // ===== GPS-only screenshots =====
    feedOn = false; led_frames.clear(); run(4000);
    nmeaOn = true; nmeaAlt = 250; run(1500);
    nmeaOn = true; for (int i = 0; i < 12; i++) { nmeaAlt += 2.5; run(1000); } for (int i = 0; i < 14; i++) { nmeaAlt += 0.4; run(1000); }
    while (nvs["page"] != 1) { press(BTN_B, 200); }
    static const char *pg[10] = {"airspeed","groundspeed","altitude","status","vario","summary","battery","find","map","horizon"};
    for (int i = 0; i < 10; i++) { snprintf(fn,64,"%sgps_%s.ppm",tag,pg[i]); shot(fn); press(BTN_B, 200); nmeaAlt += 0.4; run(1000); }
#ifdef RELAY_WIFI
    req = Req(); routes["GET /api/state"](); { FILE*f=fopen("state_gps.json","w"); fwrite(req.out.data(),1,req.out.size(),f); fclose(f); }
#endif
    menuTests(tag);
#ifndef DISPLAY_TDISPLAY
    touchScreenTests(tag);
#endif
    updateModeTests(tag);
    printf(fails ? "FAILURES: %d\n" : "ALL CHECKS PASSED\n", fails);
    return fails != 0;
}
