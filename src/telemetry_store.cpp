#include "telemetry_store.h"
#include <math.h>
#include <string.h>
#include "geo.h"

static const double TO_RAD = 3.14159265358979 / 180.0;
static const double EARTH_M = 6371000.0;

// Checksums prove bytes arrived intact, not that they make sense: a confused
// sensor (or anyone transmitting) can send NaN or 1e38. Nothing outside these
// bounds is believed, so screens, alerts and the log only ever see real numbers.
static constexpr float MAX_ANGLE_DEG = 360, MAX_SPEED_MPS = 1000, MAX_ALT_M = 100000;
static bool within(double v, double limit) { return fabs(v) <= limit; } // false for NaN
static float between(float v, float lo, float hi) { return v >= lo && v <= hi ? v : NAN; }
static bool onEarth(int32_t latE7, int32_t lonE7) {
    return latE7 >= -900000000 && latE7 <= 900000000 && lonE7 >= -1800000000 && lonE7 <= 1800000000;
}

// A GPS at 1 Hz, or a slow sensor bus, can be 1.x s between values.
static uint32_t windowFor(uint8_t pri, uint32_t staleAfterMs) {
    if (pri >= PRI_MAVLINK) return staleAfterMs;
    return staleAfterMs > 3000 ? staleAfterMs : 3000;
}

bool TelemetryStore::fresh(const Stamp &t, uint32_t staleAfterMs) const {
    return t.seen && millis() - t.ms < windowFor(t.pri, staleAfterMs);
}

bool TelemetryStore::claim(Stamp &t, uint8_t pri) {
    if (pri < t.pri && fresh(t, 2000)) return false;
    t.ms = millis();
    t.pri = pri;
    t.seen = true;
    return true;
}

void TelemetryStore::alive(uint8_t src) {
    uint8_t pri = src == SRC_MAVLINK ? PRI_MAVLINK : src == SRC_NMEA ? PRI_NMEA : PRI_RADIO;
    if (claim(alive_, pri)) aliveSrc_ = src;
}

void TelemetryStore::heartbeat() {
    s_.heartbeatSeen = true;
    claim(hb_, PRI_MAVLINK);
    alive(SRC_MAVLINK);
}

bool TelemetryStore::isLinkAlive(uint32_t staleAfterMs) const {
    return fresh(alive_, staleAfterMs);
}

void TelemetryStore::attitude(uint8_t pri, float rollDeg, float pitchDeg) {
    if (!within(rollDeg, MAX_ANGLE_DEG) || !within(pitchDeg, MAX_ANGLE_DEG)) return;
    if (!claim(att_, pri)) return;
    s_.rollDeg = rollDeg;
    s_.pitchDeg = pitchDeg;
}

void TelemetryStore::altitudeMsl(float mslM) {
    if (within(mslM, MAX_ALT_M)) s_.altMslM = mslM;
}

void TelemetryStore::heading(float deg) {
    if (!within(deg, 100000)) return;
    deg = fmodf(deg, 360.0f);
    s_.hdgDeg = deg < 0 ? deg + 360.0f : deg;
}

// Maximums and totals describe flying, not the bench: while disarmed, a pitot
// tube blown into or an estimator drifting without GPS must not leave a record.
// Sources that can't say whether they are armed record all the time.
void TelemetryStore::track(float &maxValue, float v) {
    if (s_.armedKnown && !s_.armed) return;
    if (isnan(maxValue) || v > maxValue) maxValue = v;
}

void TelemetryStore::clearRecords() {
    s_.maxAirspeedMps = s_.maxGroundspeedMps = s_.maxAltRelM = NAN;
    s_.maxHomeDistM = s_.maxClimbMps = s_.maxSinkMps = NAN;
    s_.tripM = 0;
    tripPrimed_ = false;
}

void TelemetryStore::airspeed(uint8_t pri, float mps) {
    if (!within(mps, MAX_SPEED_MPS) || !claim(asp_, pri)) return;
    s_.airspeedMps = mps;
    track(s_.maxAirspeedMps, mps);
}

void TelemetryStore::groundspeed(uint8_t pri, float mps) {
    if (!within(mps, MAX_SPEED_MPS) || !claim(gsp_, pri)) return;
    s_.groundspeedMps = mps;
    track(s_.maxGroundspeedMps, mps);
}

void TelemetryStore::climb(uint8_t pri, float mps) {
    if (!within(mps, MAX_SPEED_MPS) || !claim(clb_, pri)) return;
    s_.climbMps = mps;
    if (mps > 0) track(s_.maxClimbMps, mps);
    else if (mps < 0) track(s_.maxSinkMps, -mps);
}

void TelemetryStore::altitudeRel(uint8_t pri, float relM) {
    if (!within(relM, MAX_ALT_M) || !claim(alt_, pri)) return;
    s_.altRelM = relM;
    track(s_.maxAltRelM, relM);
    deriveClimb(relM);
}

void TelemetryStore::altitudeAbs(uint8_t pri, double mslM) {
    if (!within(mslM, MAX_ALT_M) || !claim(abs_, pri)) return;
    absAltM_ = mslM;
    s_.altMslM = (float)mslM;
    if (!baselineSet_) { baselineM_ = mslM; baselineSet_ = true; }
    if (!claim(alt_, pri)) return;
    s_.altRelM = (float)(mslM - baselineM_);
    track(s_.maxAltRelM, s_.altRelM);
    deriveClimb(mslM);
}

// Climb rate from altitude change, for sources that don't send one. Smoothed
// with a fixed time constant, so 1 Hz and 10 Hz GPS behave alike.
void TelemetryStore::deriveClimb(double altM) {
    uint32_t now = millis();
    uint32_t dt = now - climbRefMs_;
    // First reading, after a gap, or after a jump no aircraft could make.
    if (!climbPrimed_ || dt >= 3000 || !within(altM - climbRefM_, 1000)) {
        climbPrimed_ = true;
        climbRefM_ = altM;
        climbRefMs_ = now;
        derivedClimb_ = 0;
    } else if (dt >= 200) {
        float raw = (float)((altM - climbRefM_) / (dt / 1000.0));
        float k = (dt / 1000.0f) / (dt / 1000.0f + 2.3f);
        derivedClimb_ += k * (raw - derivedClimb_);
        climbRefM_ = altM;
        climbRefMs_ = now;
    }
    climb(PRI_DERIVED, derivedClimb_);
}

void TelemetryStore::setHome() {
    if (!s_.havePos || s_.gpsFix < 3) return;
    s_.homeLatE7 = s_.latE7;
    s_.homeLonE7 = s_.lonE7;
    s_.homeSet = true;
}

// Flat-earth distance and bearing: accurate to well under 1% over RC ranges.
void TelemetryStore::updateHomeVector() {
    if (!s_.homeSet || !s_.havePos) return;
    double lat = s_.latE7 * 1e-7 * TO_RAD;
    double dN = (s_.homeLatE7 - s_.latE7) * 1e-7 * TO_RAD;
    double dE = lonStepE7(s_.lonE7, s_.homeLonE7) * 1e-7 * TO_RAD * cos(lat);
    s_.homeDistM = (float)(EARTH_M * sqrt(dN * dN + dE * dE));
    double brg = atan2(dE, dN) / TO_RAD;
    if (brg < 0) brg += 360.0;
    s_.homeBearingDeg = (float)brg;
    track(s_.maxHomeDistM, s_.homeDistM);
}

void TelemetryStore::position(uint8_t pri, int32_t latE7, int32_t lonE7) {
    if (latE7 == 0 && lonE7 == 0) return; // "no position" in every protocol here
    if (!onEarth(latE7, lonE7)) return;
    // Without a fix a flight controller still sends a position: its estimate,
    // usually next to 0, 0. Don't show it, map it or save it.
    if (s_.haveGps && s_.gpsFix < 2 && fresh(gps_, 5000)) return;
    if (!claim(pos_, pri)) return;
    s_.latE7 = latE7;
    s_.lonE7 = lonE7;
    s_.havePos = true;
    if (!s_.homeSet) setHome(); // provisional, until it arms
    updateHomeVector();

    if (s_.gpsFix < 3 || (s_.armedKnown && !s_.armed)) return;
    if (!tripPrimed_) {
        tripPrimed_ = true;
        tripLatE7_ = latE7;
        tripLonE7_ = lonE7;
        return;
    }
    double lat = latE7 * 1e-7 * TO_RAD;
    double dN = (latE7 - tripLatE7_) * 1e-7 * TO_RAD;
    double dE = lonStepE7(tripLonE7_, lonE7) * 1e-7 * TO_RAD * cos(lat);
    double d = EARTH_M * sqrt(dN * dN + dE * dE);
    if (d < 5) return;             // GPS jitter while sitting still
    if (d < 2000) s_.tripM += (float)d; // bigger steps are glitches or a long dropout
    tripLatE7_ = latE7;
    tripLonE7_ = lonE7;
}

void TelemetryStore::gps(uint8_t pri, uint8_t fix, uint8_t sats, float hdop) {
    if (!claim(gps_, pri)) return;
    s_.haveGps = true;
    s_.gpsFix = fix;
    s_.sats = sats;
    s_.hdop = between(hdop, 0, 1000);
    if (fix >= 2) {
        hadFix_ = true;
    } else if (!hadFix_) { // a position that arrived before we knew there was no fix
        s_.havePos = false;
        s_.homeDistM = s_.homeBearingDeg = NAN;
    }
}

void TelemetryStore::home(int32_t latE7, int32_t lonE7) {
    if ((latE7 == 0 && lonE7 == 0) || !onEarth(latE7, lonE7)) return;
    s_.homeLatE7 = latE7;
    s_.homeLonE7 = lonE7;
    s_.homeSet = true;
    updateHomeVector();
}

void TelemetryStore::battery(uint8_t pri, float volts, float amps, int pct) {
    if (!claim(batt_, pri)) return;
    volts = between(volts, 0, 1000);
    if (!within(amps, 10000)) amps = NAN;
    if (!isnan(volts)) {
        s_.battV = volts;
        if (volts > 0.5f && (isnan(s_.battMinV) || volts < s_.battMinV)) s_.battMinV = volts;
    }
    if (!isnan(amps)) s_.battA = amps;
    if (pct >= 0) s_.battPct = (int8_t)(pct > 100 ? 100 : pct);
}

void TelemetryStore::batteryUsed(float mah) {
    if (mah >= 0 && mah <= 1e7f) s_.battUsedMah = mah;
}

void TelemetryStore::batteryCells(uint8_t count, float minCellV, float tempC) {
    s_.cellCount = count;
    s_.cellMinV = between(minCellV, 0, 100);
    s_.battTempC = between(tempC, -100, 400);
}

static int8_t pct8(int v) { return v < 0 ? -1 : (int8_t)(v > 100 ? 100 : v); }

void TelemetryStore::link(int pct, int remPct) {
    claim(link_, PRI_RADIO);
    s_.rssiPct = pct8(pct);
    s_.remRssiPct = pct8(remPct);
    s_.linkPct = s_.rssiPct;
    if (s_.remRssiPct >= 0 && (s_.linkPct < 0 || s_.remRssiPct < s_.linkPct)) s_.linkPct = s_.remRssiPct;
}

void TelemetryStore::mode(const char *text) {
    // Radio-supplied text: keep it harmless for the screen and the web page.
    size_t n = 0;
    for (; text && *text && n < MODE_TEXT_MAX - 1; text++) {
        char c = *text;
        if (c < 0x20 || c > 0x7E || c == '"' || c == '\\' || c == '#' || c == '<' || c == '>' || c == '&') continue;
        s_.modeText[n++] = c;
    }
    s_.modeText[n] = 0;
}

void TelemetryStore::armed(bool isArmed) {
    uint32_t now = millis();
    // Anything recorded before we heard it was disarmed was recorded on the ground.
    if (!s_.armedKnown && !isArmed) clearRecords();
    s_.armedKnown = true;
    tickFlightTime(now);
    if (isArmed && !s_.armed) {
        flightMs_ = 0;
        s_.flightTimeS = 0;
        s_.tripM = 0;
        tripPrimed_ = false;
        // Height from a GPS or barometer is measured from where it armed.
        if (fresh(abs_, 3000)) {
            baselineM_ = absAltM_;
            baselineSet_ = true;
            if (alt_.pri == abs_.pri) s_.altRelM = 0;
        }
        setHome(); // home is where it armed
        updateHomeVector();
    }
    s_.armed = isArmed;
}

// Counts time while armed. If the source can't say whether it is armed, counts
// time spent moving instead.
void TelemetryStore::tickFlightTime(uint32_t now) {
    uint32_t dt = timeTickMs_ ? now - timeTickMs_ : 0;
    timeTickMs_ = now;
    bool running;
    if (s_.armedKnown) {
        running = s_.armed;
    } else {
        running = isLinkAlive(2000) && ((fresh(gsp_, 2000) && s_.groundspeedMps > 3.0f) ||
                                        (fresh(asp_, 2000) && s_.airspeedMps > 5.0f));
        if (dt > 5000) dt = 0;
    }
    if (running) flightMs_ += dt;
    s_.flightTimeS = flightMs_ / 1000;
}

void TelemetryStore::resetMax() {
    clearRecords();
    s_.battMinV = NAN;
    if (!s_.armed) { flightMs_ = 0; s_.flightTimeS = 0; }
    // A bare GPS has no arm point: "reset" is when you say you're on the ground.
    if (fresh(abs_, 3000) && alt_.pri == abs_.pri && !s_.armed) {
        baselineM_ = absAltM_;
        baselineSet_ = true;
        s_.altRelM = 0;
        setHome();
        updateHomeVector();
    }
}

const TelemetrySnapshot &TelemetryStore::data(uint32_t staleAfterMs) {
    tickFlightTime(millis());
    s_.source = fresh(alive_, staleAfterMs) ? aliveSrc_ : (uint8_t)SRC_NONE;
    s_.heartbeatOk = fresh(hb_, staleAfterMs);
    s_.attitudeOk = fresh(att_, staleAfterMs);
    s_.airspeedOk = fresh(asp_, staleAfterMs);
    s_.groundspeedOk = fresh(gsp_, staleAfterMs);
    s_.altitudeOk = fresh(alt_, staleAfterMs);
    s_.climbOk = fresh(clb_, staleAfterMs);
    s_.sysOk = fresh(batt_, staleAfterMs);
    s_.gpsOk = fresh(gps_, staleAfterMs);
    s_.radioOk = fresh(link_, staleAfterMs);
    s_.posOk = fresh(pos_, staleAfterMs);
    return s_;
}
