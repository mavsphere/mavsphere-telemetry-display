#include "state_json.h"
#include "ranges.h"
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
    void deg(const char *key, bool ok, int32_t e7) {
        if (ok) raw("\"%s\":%.7f,", key, e7 * 1e-7);
        else raw("\"%s\":null,", key);
    }
    void i(const char *key, int v) { raw("\"%s\":%d,", key, v); }
    void range(const char *key, const DialRange &r) { raw("\"%s\":[%.0f,%d,%d],", key, r.max, r.tick, r.majorEvery); }
};
}

size_t buildStateJson(char *buf, size_t n, const TelemetrySnapshot &d, bool linkAlive,
                      const Settings &s, const AlertState &a, const LastSeen &last) {
    Out o(buf, n);
    o.raw("{");
    o.i("link", linkAlive);
    o.i("att", linkAlive && d.attitudeOk);
    o.i("vfr", linkAlive && d.airspeedOk);
    o.i("clok", linkAlive && d.climbOk);
    o.i("pos", linkAlive && d.altitudeOk);
    o.i("gsok", linkAlive && d.groundspeedOk);
    o.i("nmea", linkAlive && d.source == SRC_NMEA && !d.heartbeatOk);  // raw GPS only, no flight controller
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
    o.i("rssi", d.rssiPct);
    o.i("rrssi", d.remRssiPct);
    o.i("src", d.source);
    o.raw("\"mode\":\"%s\",", d.modeText); // the store strips quotes and markup
    o.i("armk", d.armedKnown);
    o.i("armed", d.armed);
    o.i("flt", (int)d.flightTimeS);
    bool live = linkAlive && d.havePos && d.posOk;
    o.deg("lat", live, d.latE7);
    o.deg("lon", live, d.lonE7);
    // Where it was last seen in flight.
    o.i("lv", last.valid);
    o.i("lost", last.lost);
    o.i("lsav", last.saved);
    o.deg("llat", last.valid, last.latE7);
    o.deg("llon", last.valid, last.lonE7);
    float ldist = NAN, lbrg = NAN;
    if (last.valid && last.homeSet) geoVector(last.homeLatE7, last.homeLonE7, last.latE7, last.lonE7, ldist, lbrg);
    o.num("ldist", ldist, 0);
    o.num("lbrg", lbrg, 0);
    o.num("lalt", last.valid ? last.altRelM : NAN, 0);
    o.i("lage", last.valid && !last.saved ? (int)((millis() - last.seenMs) / 1000) : -1);
    o.num("home", d.homeDistM, 0);
    o.num("hbrg", d.homeBearingDeg, 0);
    o.num("trip", d.havePos ? d.tripM : NAN, 0);
    o.num("far", d.maxHomeDistM, 0);
    o.num("mup", d.maxClimbMps);
    o.num("mdn", d.maxSinkMps);
    o.num("mah", d.battUsedMah, 0);
    o.num("minV", d.battMinV, 2);
    o.i("cells", d.cellCount);
    o.num("cellV", d.cellMinV, 2);
    o.num("temp", d.battTempC, 0);
    o.range("r0", speedDialRange(s, d.maxAirspeedMps));
    o.range("r1", speedDialRange(s, d.maxGroundspeedMps));
    o.range("r2", altDialRange(s, d.maxAltRelM));
    const char *alert = alertText(a);
    o.raw("\"alert\":\"%s\",", alert ? alert : "");
    o.i("aMin", a.minHeight);
    o.i("aGps", a.gpsLost);
    o.i("aSig", a.linkWeak);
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
    o.i("pr", s.protocol);
    o.num("sr", s.speedRange, 3);
    o.num("ar", s.altRange, 2);
    o.num("mn", s.minAltM, 2);
    o.num("bv", s.battAlertV, 2);
    o.i("mh", s.mahAlert);
    o.i("lq", s.linkAlertPct);
    o.i("ga", s.gpsAlert);
    o.i("bz", s.buzzer);
    o.i("vb", s.varioBeep);
    o.i("xp", s.extraPages);
    o.i("af", s.autoFind);
    o.i("lk", s.webLock);
    o.i("rq", s.askStreams);
    o.i("fl", s.flightLog);
    o.i("hp", s.apPass[0] != 0); // whether, never what
    o.raw("\"ap\":\"%s\"}", s.apName);
    return o.len;
}
