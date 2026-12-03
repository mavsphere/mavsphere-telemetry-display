#include "alerts.h"

// Voltage sags under throttle: it must stay low this long to count.
static constexpr uint32_t LOW_VOLT_HOLD_MS = 2000;

// on above `limit`, off below `release`
static bool above(bool on, float v, float limit, float release) { return on ? v > release : v > limit; }
static bool below(bool on, float v, float limit, float release) { return on ? v < release : v < limit; }

void alertsUpdate(AlertState &a, const TelemetrySnapshot &d, bool linkAlive, const Settings &s) {
    if (linkAlive) a.linkEverSeen = true;
    a.linkLost = a.linkEverSeen && !linkAlive;

    bool vfr = linkAlive && d.airspeedOk;
    a.overspeed = s.overspeedMps > 0 && vfr &&
                  above(a.overspeed, d.airspeedMps, s.overspeedMps, s.overspeedMps * 0.95f);

    bool pos = linkAlive && d.altitudeOk;
    a.altitude = s.altAlertM > 0 && pos && above(a.altitude, d.altRelM, s.altAlertM, s.altAlertM * 0.95f);

    // Minimum height: armed (if the source can tell) and only after it has been
    // comfortably above the floor, so sitting on the ground is quiet.
    if (s.minAltM <= 0 || (d.armedKnown && !d.armed)) {
        a.heightPrimed = false;
        a.minHeight = false;
    } else if (!pos) {
        a.minHeight = false;
    } else {
        if (d.altRelM > s.minAltM * 1.2f) a.heightPrimed = true;
        a.minHeight = a.heightPrimed && below(a.minHeight, d.altRelM, s.minAltM, s.minAltM * 1.1f);
    }

    bool batt = linkAlive && d.sysOk;
    a.battPct = s.battAlertPct > 0 && batt && d.battPct >= 0 &&
                below(a.battPct, d.battPct, s.battAlertPct, s.battAlertPct + 2);

    bool volts = s.battAlertV > 0 && batt && !isnan(d.battV) && d.battV > 0.5f; // 0 V = nothing connected
    if (!volts) {
        a.battVolt = false;
        a.lowVoltSinceMs = 0;
    } else if (a.battVolt) {
        a.battVolt = d.battV < s.battAlertV + 0.2f;
        if (!a.battVolt) a.lowVoltSinceMs = 0;
    } else if (d.battV < s.battAlertV) {
        uint32_t now = millis();
        if (!a.lowVoltSinceMs) a.lowVoltSinceMs = now ? now : 1;
        a.battVolt = now - a.lowVoltSinceMs >= LOW_VOLT_HOLD_MS;
    } else {
        a.lowVoltSinceMs = 0;
    }

    a.battMah = s.mahAlert > 0 && batt && !isnan(d.battUsedMah) && d.battUsedMah >= s.mahAlert;
    a.battery = a.battPct || a.battVolt || a.battMah;

    bool fix = linkAlive && d.gpsOk && d.gpsFix >= 3;
    if (fix) a.hadFix = true;
    a.gpsLost = s.gpsAlert && linkAlive && a.hadFix && !fix;

    a.linkWeak = s.linkAlertPct > 0 && linkAlive && d.radioOk && d.linkPct >= 0 &&
                 below(a.linkWeak, d.linkPct, s.linkAlertPct, s.linkAlertPct + 5);
}

const char *alertText(const AlertState &a) {
    if (a.overspeed) return "OVERSPEED";
    if (a.minHeight) return "MIN HEIGHT";
    if (a.altitude) return "TOO HIGH";
    if (a.battery) return "LOW BATTERY";
    if (a.gpsLost) return "GPS LOST";
    if (a.linkWeak) return "WEAK SIGNAL";
    return nullptr; // a lost link is already on every screen
}
