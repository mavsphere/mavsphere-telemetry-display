#include "alerts.h"

void alertsUpdate(AlertState &a, const TelemetrySnapshot &d, bool linkAlive, const Settings &s) {
    if (linkAlive) a.linkEverSeen = true;
    a.linkLost = a.linkEverSeen && !linkAlive;

    bool vfr = linkAlive && d.vfrHudOk;
    if (s.overspeedMps <= 0 || !vfr) {
        a.overspeed = false;
    } else if (!a.overspeed) {
        a.overspeed = d.airspeedMps > s.overspeedMps;
    } else {
        a.overspeed = d.airspeedMps > s.overspeedMps * 0.95f;
    }

    bool pos = linkAlive && d.positionOk;
    if (s.altAlertM <= 0 || !pos) {
        a.altitude = false;
    } else if (!a.altitude) {
        a.altitude = d.altRelM > s.altAlertM;
    } else {
        a.altitude = d.altRelM > s.altAlertM * 0.95f;
    }

    bool batt = linkAlive && d.sysOk && d.battPct >= 0;
    if (s.battAlertPct == 0 || !batt) {
        a.battery = false;
    } else if (!a.battery) {
        a.battery = d.battPct < (int)s.battAlertPct;
    } else {
        a.battery = d.battPct < (int)s.battAlertPct + 2;
    }
}
