#pragma once
#include <Arduino.h>
#include <Preferences.h>

// User settings, kept in flash (NVS) so they survive power cycles.
// Everything is stored in SI units (m/s, m); the unit settings only change
// how numbers are shown, so changing units never loses an alert threshold.

enum SpeedUnit : uint8_t { SPD_MPS, SPD_MPH, SPD_KMH, SPD_KT, SPD_UNIT_COUNT };
enum AltUnit : uint8_t { ALT_M, ALT_FT, ALT_UNIT_COUNT };

// Radio / GPS serial speeds the menu steps through (bits per second).
constexpr uint32_t BAUD_RATES[] = {9600, 19200, 38400, 57600, 115200};
constexpr uint8_t BAUD_COUNT = sizeof(BAUD_RATES) / sizeof(BAUD_RATES[0]);
constexpr uint8_t BAUD_DEFAULT = 3; // 57600, the LR868 radio's default

// Name of the Wi-Fi network a relay unit creates (open, no password).
#define DEFAULT_AP_NAME "mavsphere-telemetry"
constexpr size_t AP_NAME_MAX = 32;

struct Settings {
    uint8_t speedUnit = SPD_MPS;
    uint8_t altUnit = ALT_M;
    float overspeedMps = 0;   // 0 = alert off. Compared with airspeed.
    float altAlertM = 0;      // 0 = alert off. Height above the arm point.
    uint8_t battAlertPct = 0; // 0 = alert off. Flashes below this charge.
    uint8_t ledLevel = 3;     // LED strip brightness 0 (off) .. 5
    uint8_t screenLevel = 5;  // screen brightness 1 .. 5
    uint8_t baudIdx = BAUD_DEFAULT; // serial speed from the radio (index into BAUD_RATES)
    char apName[AP_NAME_MAX + 1] = DEFAULT_AP_NAME; // relay's Wi-Fi network name
};

// ---- Units: displayed value = SI value * scale ------------------------------
inline float speedScale(uint8_t u) {
    static const float s[SPD_UNIT_COUNT] = {1.0f, 2.2369363f, 3.6f, 1.9438445f};
    return s[u < SPD_UNIT_COUNT ? u : 0];
}
inline const char *speedUnitName(uint8_t u) {
    static const char *n[SPD_UNIT_COUNT] = {"m/s", "mph", "km/h", "kt"};
    return n[u < SPD_UNIT_COUNT ? u : 0];
}
inline float altScale(uint8_t u) { return u == ALT_FT ? 3.2808399f : 1.0f; }
inline const char *altUnitName(uint8_t u) { return u == ALT_FT ? "ft" : "m"; }
// Climb rate follows the altitude unit: m/s or ft/min.
inline float climbScale(uint8_t u) { return u == ALT_FT ? 196.850394f : 1.0f; }
inline const char *climbUnitName(uint8_t u) { return u == ALT_FT ? "ft/min" : "m/s"; }

// Gauge full-scale and alert step sizes, in the displayed unit.
inline float speedGaugeMax(uint8_t u) {
    static const float v[SPD_UNIT_COUNT] = {40, 80, 140, 70};
    return v[u < SPD_UNIT_COUNT ? u : 0];
}
inline float speedStep(uint8_t u) {
    static const float v[SPD_UNIT_COUNT] = {2, 5, 10, 5};
    return v[u < SPD_UNIT_COUNT ? u : 0];
}
inline float altGaugeMax(uint8_t u) { return u == ALT_FT ? 1000.0f : 300.0f; }
inline float altStep(uint8_t u) { return u == ALT_FT ? 100.0f : 25.0f; }

// Steps an alert threshold (SI) through Off, step, 2*step ... max, Off.
// dir = +1 up, -1 down. Works in the displayed unit so values stay round.
float cycleThreshold(float currentSi, float scale, float step, float maxDisplayed, int dir);

// Low-battery alert: Off, 10, 20, 30, 40, 50 %.
uint8_t cycleBattery(uint8_t current, int dir);

// Radio baud rate: steps through BAUD_RATES with wrap-around.
uint8_t cycleBaud(uint8_t current, int dir);

// Keeps letters, digits, space, '_', '.', '-' (max 32, no leading/trailing
// space). Returns false if nothing usable is left.
bool sanitizeApName(char *dst, const char *src);

void settingsClamp(Settings &s);
void settingsLoad(Preferences &p, Settings &s);
void settingsSave(Preferences &p, const Settings &s);

// Sets one setting from text (used by the web page). SI units for thresholds.
// Returns true if the key was recognised.
bool settingsApply(Settings &s, const char *key, const char *value);
