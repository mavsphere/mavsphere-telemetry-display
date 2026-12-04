#include "settings.h"
#include "flight_log.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

float cycleThreshold(float currentSi, float scale, float step, float maxDisplayed, int dir) {
    if (currentSi <= 0) {
        return dir >= 0 ? step / scale : maxDisplayed / scale; // from Off
    }
    float shown = currentSi * scale;
    float v;
    if (dir >= 0) v = (floorf(shown / step + 0.001f) + 1.0f) * step;
    else          v = (ceilf(shown / step - 0.001f) - 1.0f) * step;
    if (v < step - 0.001f || v > maxDisplayed + 0.001f) return 0; // wraps to Off
    return v / scale;
}

uint8_t cycleBattery(uint8_t current, int dir) {
    int v = (int)current / 10 + (dir >= 0 ? 1 : -1); // 0..5
    if (v > 5) v = 0;
    if (v < 0) v = 5;
    return (uint8_t)(v * 10);
}

uint8_t cycleBaud(uint8_t current, int dir) {
    int pos = 0;
    for (int i = 0; i < BAUD_COUNT; i++) if (BAUD_ORDER[i] == current) pos = i;
    pos = (pos + BAUD_COUNT + (dir >= 0 ? 1 : -1)) % BAUD_COUNT;
    return BAUD_ORDER[pos];
}

float cycleList(float current, const float *values, size_t n, int dir) {
    if (dir >= 0) {
        for (size_t i = 0; i < n; i++) if (values[i] > current + 0.01f) return values[i];
        return 0; // past the end: Off
    }
    if (current <= 0) return values[n - 1];
    for (size_t i = n; i-- > 0;) if (values[i] < current - 0.01f) return values[i];
    return 0;
}

uint8_t cycleLink(uint8_t current, int dir) {
    static const float v[] = {20, 30, 40, 50, 60, 70, 80};
    return (uint8_t)cycleList(current, v, 7, dir);
}

bool validApPass(const char *pass) {
    size_t n = 0;
    for (; pass[n]; n++) {
        if (n >= AP_PASS_MAX || pass[n] < 0x20 || pass[n] > 0x7E) return false;
    }
    return n >= AP_PASS_MIN;
}

bool sanitizeApName(char *dst, const char *src) {
    size_t n = 0;
    for (const char *c = src; *c && n < AP_NAME_MAX; c++) {
        bool ok = (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') ||
                  *c == ' ' || *c == '_' || *c == '.' || *c == '-';
        if (!ok) continue;
        if (*c == ' ' && n == 0) continue; // no leading space
        dst[n++] = *c;
    }
    while (n > 0 && dst[n - 1] == ' ') n--;  // no trailing space
    dst[n] = 0;
    return n > 0;
}

void settingsClamp(Settings &s) {
    if (s.baudIdx >= BAUD_COUNT) s.baudIdx = BAUD_DEFAULT;
    s.apName[AP_NAME_MAX] = 0;
    char clean[AP_NAME_MAX + 1];
    if (sanitizeApName(clean, s.apName)) memcpy(s.apName, clean, sizeof(clean));
    else strcpy(s.apName, DEFAULT_AP_NAME);
    if (s.speedUnit >= SPD_UNIT_COUNT) s.speedUnit = SPD_MPS;
    if (s.altUnit >= ALT_UNIT_COUNT) s.altUnit = ALT_M;
    if (!(s.overspeedMps >= 0) || s.overspeedMps > 100) s.overspeedMps = 0; // also catches NaN
    if (!(s.altAlertM >= 0) || s.altAlertM > 5000) s.altAlertM = 0;
    if (s.battAlertPct > 90) s.battAlertPct = 0;
    if (s.ledLevel > 5) s.ledLevel = 3;
    if (s.screenLevel < 1 || s.screenLevel > 5) s.screenLevel = 5;
    if (s.protocol >= SRC_COUNT) s.protocol = SRC_NONE;
    if (s.speedRange < 0) s.speedRange = RANGE_AUTO;
    else if (!(s.speedRange <= 500)) s.speedRange = 0;
    if (s.altRange < 0) s.altRange = RANGE_AUTO;
    else if (!(s.altRange <= 20000)) s.altRange = 0;
    if (!(s.minAltM >= 0) || s.minAltM > 1000) s.minAltM = 0;
    if (!(s.battAlertV >= 0) || s.battAlertV > 100) s.battAlertV = 0;
    if (s.mahAlert > 60000) s.mahAlert = 0;
    if (s.linkAlertPct > 95) s.linkAlertPct = 0;
    if (s.gpsAlert > 1) s.gpsAlert = 0;
    if (s.buzzer > 1) s.buzzer = 1;
    if (s.varioBeep > 1) s.varioBeep = 0;
    if (s.extraPages > 1) s.extraPages = 1;
    if (s.autoFind > 1) s.autoFind = 1;
    if (s.webLock > 1) s.webLock = 1;
    if (s.askStreams > 1) s.askStreams = 0; // transmitting needs a clear yes
    if (s.flightLog >= LOG_MODE_COUNT) s.flightLog = LOG_OFF;
    s.apPass[AP_PASS_MAX] = 0;
    if (s.apPass[0] && !validApPass(s.apPass)) s.apPass[0] = 0;
}

void settingsLoad(Preferences &p, Settings &s) {
    s.speedUnit    = p.getUChar("su", s.speedUnit);
    s.altUnit      = p.getUChar("au", s.altUnit);
    s.overspeedMps = p.getFloat("os", s.overspeedMps);
    s.altAlertM    = p.getFloat("aa", s.altAlertM);
    s.battAlertPct = p.getUChar("ba", s.battAlertPct);
    s.ledLevel     = p.getUChar("led", s.ledLevel);
    s.screenLevel  = p.getUChar("scr", s.screenLevel);
    s.baudIdx      = p.getUChar("bd", s.baudIdx);
    if (p.isKey("ap")) {
        char name[AP_NAME_MAX + 2] = {0};
        if (p.getString("ap", name, sizeof(name)) > 0) { strncpy(s.apName, name, AP_NAME_MAX); s.apName[AP_NAME_MAX] = 0; }
    }
    s.protocol     = p.getUChar("pr", s.protocol);
    s.speedRange   = p.getFloat("sr", s.speedRange);
    s.altRange     = p.getFloat("ar", s.altRange);
    s.minAltM      = p.getFloat("mn", s.minAltM);
    s.battAlertV   = p.getFloat("bv", s.battAlertV);
    float mah      = p.getFloat("mh", s.mahAlert);
    s.mahAlert     = (mah >= 0 && mah <= 60000) ? (uint16_t)mah : 0;
    s.linkAlertPct = p.getUChar("lq", s.linkAlertPct);
    s.gpsAlert     = p.getUChar("ga", s.gpsAlert);
    s.buzzer       = p.getUChar("bz", s.buzzer);
    s.varioBeep    = p.getUChar("vb", s.varioBeep);
    s.extraPages   = p.getUChar("xp", s.extraPages);
    s.autoFind     = p.getUChar("af", s.autoFind);
    s.webLock      = p.getUChar("wl", s.webLock);
    s.askStreams   = p.getUChar("rq", s.askStreams);
    s.flightLog    = p.getUChar("fl", s.flightLog);
    if (p.isKey("pw")) p.getString("pw", s.apPass, sizeof(s.apPass));
    settingsClamp(s);
}

void settingsSave(Preferences &p, const Settings &s) {
    p.putUChar("su", s.speedUnit);
    p.putUChar("au", s.altUnit);
    p.putFloat("os", s.overspeedMps);
    p.putFloat("aa", s.altAlertM);
    p.putUChar("ba", s.battAlertPct);
    p.putUChar("led", s.ledLevel);
    p.putUChar("scr", s.screenLevel);
    p.putUChar("bd", s.baudIdx);
    p.putString("ap", s.apName);
    p.putUChar("pr", s.protocol);
    p.putFloat("sr", s.speedRange);
    p.putFloat("ar", s.altRange);
    p.putFloat("mn", s.minAltM);
    p.putFloat("bv", s.battAlertV);
    p.putFloat("mh", s.mahAlert);
    p.putUChar("lq", s.linkAlertPct);
    p.putUChar("ga", s.gpsAlert);
    p.putUChar("bz", s.buzzer);
    p.putUChar("vb", s.varioBeep);
    p.putUChar("xp", s.extraPages);
    p.putUChar("af", s.autoFind);
    p.putUChar("wl", s.webLock);
    p.putUChar("rq", s.askStreams);
    p.putUChar("fl", s.flightLog);
    p.putString("pw", s.apPass);
}

bool settingsApply(Settings &s, const char *key, const char *value) {
    if (!key || !value) return false;
    float f = (float)atof(value);
    int i = atoi(value);
    if (!strcmp(key, "su"))       s.speedUnit = (uint8_t)(i < 0 ? 255 : i);
    else if (!strcmp(key, "au"))  s.altUnit = (uint8_t)(i < 0 ? 255 : i);
    else if (!strcmp(key, "os"))  s.overspeedMps = f;
    else if (!strcmp(key, "aa"))  s.altAlertM = f;
    else if (!strcmp(key, "ba"))  s.battAlertPct = (uint8_t)(i < 0 ? 255 : (i > 255 ? 255 : i));
    else if (!strcmp(key, "led")) s.ledLevel = (uint8_t)(i < 0 ? 255 : (i > 255 ? 255 : i));
    else if (!strcmp(key, "scr")) s.screenLevel = (uint8_t)(i < 0 ? 0 : (i > 255 ? 255 : i));
    else if (!strcmp(key, "bd"))  s.baudIdx = (uint8_t)(i < 0 ? 255 : (i > 255 ? 255 : i));
    else if (!strcmp(key, "ap")) { char clean[AP_NAME_MAX + 1]; if (sanitizeApName(clean, value)) strcpy(s.apName, clean); }
    else if (!strcmp(key, "pr"))  s.protocol = (uint8_t)(i < 0 || i > 255 ? 255 : i);
    else if (!strcmp(key, "sr"))  s.speedRange = f;
    else if (!strcmp(key, "ar"))  s.altRange = f;
    else if (!strcmp(key, "mn"))  s.minAltM = f;
    else if (!strcmp(key, "bv"))  s.battAlertV = f;
    else if (!strcmp(key, "mh"))  s.mahAlert = (uint16_t)(i < 0 || i > 60000 ? 0 : i);
    else if (!strcmp(key, "lq"))  s.linkAlertPct = (uint8_t)(i < 0 || i > 255 ? 255 : i);
    else if (!strcmp(key, "ga"))  s.gpsAlert = (uint8_t)(i < 0 || i > 255 ? 255 : i);
    else if (!strcmp(key, "bz"))  s.buzzer = (uint8_t)(i < 0 || i > 255 ? 255 : i);
    else if (!strcmp(key, "vb"))  s.varioBeep = (uint8_t)(i < 0 || i > 255 ? 255 : i);
    else if (!strcmp(key, "xp"))  s.extraPages = (uint8_t)(i < 0 || i > 255 ? 255 : i);
    else if (!strcmp(key, "pw")) {
        if (validApPass(value)) strcpy(s.apPass, value); // anything else changes nothing
    }
    else if (!strcmp(key, "pwoff")) {
        if (i == 1) s.apPass[0] = 0;
    }
    else if (!strcmp(key, "rq"))  s.askStreams = (uint8_t)(i < 0 || i > 255 ? 255 : i);
    else if (!strcmp(key, "fl"))  s.flightLog = (uint8_t)(i < 0 || i > 255 ? 255 : i);
    else if (!strcmp(key, "af"))  s.autoFind = (uint8_t)(i < 0 || i > 255 ? 255 : i);
    else return false;
    settingsClamp(s);
    return true;
}
