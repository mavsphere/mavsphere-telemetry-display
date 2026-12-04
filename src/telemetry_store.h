#pragma once
#include "telemetry.h"

// Holds the vehicle state, independent of protocol. Parsers call the setters;
// data() returns the snapshot with freshness flags worked out.
//
// When two sources report the same value, the higher priority one wins while
// it is fresh (MAVLink over CRSF/LTM/S.Port over a bare GPS).

enum : uint8_t { PRI_DERIVED = 1, PRI_NMEA = 10, PRI_RADIO = 20, PRI_RADIO_BARO = 25, PRI_MAVLINK = 40 };

class TelemetryStore {
public:
    // The source just proved the vehicle is talking.
    void alive(uint8_t src);
    void heartbeat();                       // MAVLink autopilot heartbeat
    bool isLinkAlive(uint32_t staleAfterMs) const;

    void attitude(uint8_t pri, float rollDeg, float pitchDeg);
    void airspeed(uint8_t pri, float mps);
    void groundspeed(uint8_t pri, float mps);
    void climb(uint8_t pri, float mps);
    void altitudeRel(uint8_t pri, float relM);   // already relative to the start
    void altitudeAbs(uint8_t pri, double mslM);  // zeroed at the first reading / arming
    void altitudeMsl(float mslM);
    void heading(float deg);                     // any finite angle; kept as 0..360
    void position(uint8_t pri, int32_t latE7, int32_t lonE7);
    void gps(uint8_t pri, uint8_t fix, uint8_t sats, float hdop);
    void home(int32_t latE7, int32_t lonE7);     // home reported by the vehicle

    // Battery: pass NAN / -1 for anything this message doesn't carry.
    void battery(uint8_t pri, float volts, float amps, int pct);
    void batteryUsed(float mah);
    void batteryCells(uint8_t count, float minCellV, float tempC);

    // Radio link in percent; remPct -1 if there is only one figure.
    void link(int pct, int remPct);

    void mode(const char *text);                 // "" clears
    void armed(bool isArmed);

    // Forget maximums and flight totals; re-zero a GPS-derived height here.
    void resetMax();

    const TelemetrySnapshot &data(uint32_t staleAfterMs);

private:
    struct Stamp { uint32_t ms = 0; uint8_t pri = 0; bool seen = false; };
    bool fresh(const Stamp &t, uint32_t staleAfterMs) const;
    bool claim(Stamp &t, uint8_t pri);

    void track(float &maxValue, float v);
    void clearRecords();
    void setHome();
    void updateHomeVector();
    void deriveClimb(double mslM);
    void tickFlightTime(uint32_t now);

    TelemetrySnapshot s_;
    Stamp att_, asp_, gsp_, clb_, alt_, pos_, gps_, batt_, link_, hb_, alive_;
    uint8_t aliveSrc_ = SRC_NONE;

    bool hadFix_ = false;
    bool baselineSet_ = false;
    double baselineM_ = 0;   // altitude above sea level that counts as zero
    double absAltM_ = 0;
    Stamp abs_;
    double climbRefM_ = 0;
    uint32_t climbRefMs_ = 0;
    bool climbPrimed_ = false;
    float derivedClimb_ = 0;

    bool tripPrimed_ = false;
    int32_t tripLatE7_ = 0, tripLonE7_ = 0;

    uint32_t timeTickMs_ = 0;
    uint32_t flightMs_ = 0;
};
