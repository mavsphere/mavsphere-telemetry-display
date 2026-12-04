#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include "telemetry.h"

// User settings, kept in flash (NVS) so they survive power cycles.
// Everything is stored in SI units (m/s, m); the unit settings only change
// how numbers are shown, so changing units never loses an alert threshold.

enum SpeedUnit : uint8_t { SPD_MPS, SPD_MPH, SPD_KMH, SPD_KT, SPD_UNIT_COUNT };
enum AltUnit : uint8_t { ALT_M, ALT_FT, ALT_UNIT_COUNT };

// Radio / GPS serial speeds (bits per second). The index is what is saved, so
// new speeds go on the end; BAUD_ORDER is the order the menu steps through.
constexpr uint32_t BAUD_RATES[] = {9600, 19200, 38400, 57600, 115200, 2400, 420000};
constexpr uint8_t BAUD_COUNT = sizeof(BAUD_RATES) / sizeof(BAUD_RATES[0]);
constexpr uint8_t BAUD_ORDER[BAUD_COUNT] = {5, 0, 1, 2, 3, 4, 6};
constexpr uint8_t BAUD_DEFAULT = 3; // 57600, the LR868 radio's default

// Name of the Wi-Fi network a relay unit creates (open, no password).
#define DEFAULT_AP_NAME "mavsphere-telemetry"
constexpr size_t AP_NAME_MAX = 32;
constexpr size_t AP_PASS_MIN = 8, AP_PASS_MAX = 63; // WPA2 limits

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
    char apPass[AP_PASS_MAX + 1] = ""; // "" = open network
    uint8_t webLock = 0;       // 1 = the web page can look but not change; set on the unit only
    uint8_t protocol = SRC_NONE;  // SRC_NONE = detect automatically
    // Dial full scale in SI units: 0 = standard, RANGE_AUTO = grow with the maximum.
    float speedRange = 0;
    float altRange = 0;
    float minAltM = 0;         // alert below this height, once it has climbed above it
    float battAlertV = 0;      // alert below this pack voltage
    uint16_t mahAlert = 0;     // alert once this much capacity has been used
    uint8_t linkAlertPct = 0;  // alert below this radio link quality
    uint8_t gpsAlert = 0;      // 1 = alert when a GPS fix is lost
    uint8_t buzzer = 1;        // buzzer / vibration output, on builds that have the pin
    uint8_t varioBeep = 0;     // 1 = climb and sink tones on the buzzer
    uint8_t extraPages = 1;    // vario, flight summary and battery pages
    uint8_t askStreams = 0;    // 1 = ask the flight controller for missing MAVLink messages (transmits)
    uint8_t flightLog = 0;     // LOG_OFF / LOG_FLIGHTS / LOG_ALWAYS (flight_log.h)
    uint8_t autoFind = 1;      // bring up the find page when the link is lost in flight
};

constexpr float RANGE_AUTO = -1.0f;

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

// Steps through a fixed list of alert levels (SI or percent): Off, v[0] ... v[n-1], Off.
float cycleList(float current, const float *values, size_t n, int dir);

// Radio link alert: Off, 20 .. 80 %.
uint8_t cycleLink(uint8_t current, int dir);

// Low-battery alert: Off, 10, 20, 30, 40, 50 %.
uint8_t cycleBattery(uint8_t current, int dir);

// Radio baud rate: steps through BAUD_RATES with wrap-around.
uint8_t cycleBaud(uint8_t current, int dir);

// Keeps letters, digits, space, '_', '.', '-' (max 32, no leading/trailing
// space). Returns false if nothing usable is left.
bool sanitizeApName(char *dst, const char *src);

// True for a usable Wi-Fi password: 8 to 63 printable characters.
bool validApPass(const char *pass);

void settingsClamp(Settings &s);
void settingsLoad(Preferences &p, Settings &s);
void settingsSave(Preferences &p, const Settings &s);

// Sets one setting from text (used by the web page). SI units for thresholds.
// Returns true if the key was recognised.
bool settingsApply(Settings &s, const char *key, const char *value);
