#include "settings.h"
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
    int v = (int)current + (dir >= 0 ? 1 : -1);
    if (v >= BAUD_COUNT) v = 0;
    if (v < 0) v = BAUD_COUNT - 1;
    return (uint8_t)v;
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
    else return false;
    settingsClamp(s);
    return true;
}
