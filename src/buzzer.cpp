#include "buzzer.h"

static constexpr float VARIO_CLIMB_MPS = 0.3f;
static constexpr float VARIO_SINK_MPS = -2.0f;

// `pattern` is a string of 100 ms slots, '#' = on, repeating.
static bool play(const char *pattern, uint32_t nowMs) { return pattern[(nowMs / 100) % strlen(pattern)] == '#'; }

bool buzzerOutput(const AlertState &a, const TelemetrySnapshot &d, bool linkAlive, const Settings &s, uint32_t nowMs) {
    if (!s.buzzer) return false;
    if (a.overspeed) return play("#.", nowMs);
    if (a.minHeight) return play("###.#.", nowMs);
    if (a.altitude)  return play("#.#............", nowMs);
    if (a.battery)   return play("#.#.#...................................", nowMs);
    if (a.gpsLost)   return play("#####.........................", nowMs);
    if (a.linkWeak)  return play("#.............................", nowMs);
    if (a.linkLost)  return play("####..####........................................", nowMs);

    if (!s.varioBeep || !linkAlive || !d.climbOk || (d.armedKnown && !d.armed)) return false;
    if (d.climbMps <= VARIO_SINK_MPS) return true;
    if (d.climbMps < VARIO_CLIMB_MPS) return false;
    float rate = d.climbMps > 5.0f ? 5.0f : d.climbMps;
    uint32_t period = (uint32_t)(700 - 100 * rate); // 670 ms at the threshold, 200 ms at 5 m/s
    return nowMs % period < period / 2;
}

#if defined(BUZZER_PIN)
void buzzerBegin() {
    pinMode(BUZZER_PIN, OUTPUT);
    digitalWrite(BUZZER_PIN, LOW);
}

void buzzerUpdate(const AlertState &a, const TelemetrySnapshot &d, bool linkAlive, const Settings &s) {
    static bool on = false;
    bool want = buzzerOutput(a, d, linkAlive, s, millis());
    if (want == on) return;
    on = want;
    digitalWrite(BUZZER_PIN, on ? HIGH : LOW);
}
#else
void buzzerBegin() {}
void buzzerUpdate(const AlertState &, const TelemetrySnapshot &, bool, const Settings &) {}
#endif
