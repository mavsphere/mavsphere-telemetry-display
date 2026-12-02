#include "state_json.h"
#include "modes.h"
#include <stdio.h>
#include <stdarg.h>

namespace {
struct Out {
    char *buf; size_t n; size_t len;
    Out(char *b, size_t size) : buf(b), n(size), len(0) {}
    void raw(const char *fmt, ...) __attribute__((format(printf, 2, 3))) {
        if (len >= n) return;
        va_list ap; va_start(ap, fmt);
        int w = vsnprintf(buf + len, n - len, fmt, ap);
        va_end(ap);
        if (w > 0) len += (size_t)w;
        if (len >= n) len = n - 1;
    }
    void num(const char *key, float v, int dp = 1) {
        if (isnan(v) || isinf(v)) raw("\"%s\":null,", key);
        else raw("\"%s\":%.*f,", key, dp, v);
    }
    void i(const char *key, int v) { raw("\"%s\":%d,", key, v); }
};
}

size_t buildStateJson(char *buf, size_t n, const TelemetrySnapshot &d, bool linkAlive,
                      const Settings &s, const AlertState &a) {
    Out o(buf, n);
    char mode[16];
    flightModeName(d.mavType, d.customMode, mode, sizeof(mode));

    o.raw("{");
    o.i("link", linkAlive);
    o.i("att", linkAlive && d.attitudeOk);
    o.i("vfr", linkAlive && d.vfrHudOk);
    o.i("pos", linkAlive && d.altitudeOk);
    o.i("gsok", linkAlive && d.groundspeedOk);
    o.i("nmea", linkAlive && d.nmeaOk && !d.heartbeatOk);  // raw GPS only, no flight controller
    o.num("roll", d.rollDeg);
    o.num("pitch", d.pitchDeg);
    o.num("asp", d.airspeedMps);
    o.num("gs", d.groundspeedMps);
    o.num("alt", d.altRelM);
    o.num("climb", d.climbMps);
    o.num("masp", d.maxAirspeedMps);
    o.num("mgs", d.maxGroundspeedMps);
    o.num("malt", d.maxAltRelM);
    o.i("sys", d.sysOk);
    o.num("batV", d.battV, 2);
    o.num("batA", d.battA, 1);
    o.i("batPct", d.battPct);
    o.i("gps", d.gpsOk);
    o.i("fix", d.gpsFix);
    o.i("sats", d.sats == 255 ? -1 : d.sats);
    o.num("hdop", d.hdop, 2);
    o.i("radio", d.radioOk);
    o.i("rssi", d.rssi * 100 / 254);
    o.i("rrssi", d.remRssi * 100 / 254);
    o.raw("\"mode\":\"%s\",", mode);
    o.i("armed", d.armed);
    o.i("flt", (int)d.flightTimeS);
    o.num("home", d.homeDistM, 0);
    o.num("hbrg", d.homeBearingDeg, 0);
    o.i("aOver", a.overspeed);
    o.i("aAlt", a.altitude);
    o.i("aBatt", a.battery);
    o.i("aLost", a.linkLost);
    o.i("su", s.speedUnit);
    o.i("au", s.altUnit);
    o.num("os", s.overspeedMps, 2);
    o.num("aa", s.altAlertM, 1);
    o.i("ba", s.battAlertPct);
    o.i("led", s.ledLevel);
    o.i("scr", s.screenLevel);
    o.i("bd", s.baudIdx);
    o.raw("\"ap\":\"%s\"}", s.apName);
    return o.len;
}
