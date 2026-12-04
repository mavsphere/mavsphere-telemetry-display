#include "lost.h"
#include <math.h>
#include <string.h>
#include "geo.h"

static constexpr float FLYING_DIST_M = 50;       // this far from home counts as flying
static constexpr float FLYING_HEIGHT_M = 15;     // or this high
static constexpr uint32_t SAVE_EVERY_MS = 30000; // flash wears: save sparingly
static constexpr float SAVE_MOVE_M = 25;
static constexpr uint32_t AUTO_SHOW_MS = 10000;  // ride out short dropouts

// What goes into flash.
struct StoredPosition {
    uint8_t version;
    uint8_t homeSet;
    uint8_t reserved[2];
    int32_t latE7, lonE7, homeLatE7, homeLonE7;
    float altRelM, groundspeedMps, courseDeg;
};
static constexpr uint8_t STORE_VERSION = 1;
static const char *STORE_KEY = "lost";

void geoVector(int32_t lat1E7, int32_t lon1E7, int32_t lat2E7, int32_t lon2E7, float &distM, float &bearingDeg) {
    const double rad = 3.14159265358979323846 / 180.0;
    double dN = ((double)lat2E7 - lat1E7) * 1e-7 * rad;
    double dE = lonStepE7(lon1E7, lon2E7) * 1e-7 * rad * cos(lat1E7 * 1e-7 * rad);
    distM = (float)(6371000.0 * sqrt(dN * dN + dE * dE));
    double b = atan2(dE, dN) / rad;
    if (b < 0) b += 360.0;
    bearingDeg = (float)b;
}

const char *compassPoint(float bearingDeg) {
    static const char *n[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    if (isnan(bearingDeg)) return "";
    return n[((int)floorf(bearingDeg / 45.0f + 0.5f)) & 7];
}

bool headingUsable(const TelemetrySnapshot &d) {
    if (isnan(d.hdgDeg)) return false;
    if (d.source == SRC_MAVLINK || d.source == SRC_LTM) return true; // compass heading
    return d.groundspeedOk && d.groundspeedMps > 2.0f;              // GPS course needs movement
}

void LostTracker::load(Preferences &p) {
    StoredPosition s;
    memset(&s, 0, sizeof(s));
    if (p.getBytes(STORE_KEY, &s, sizeof(s)) != sizeof(s) || s.version != STORE_VERSION) return;
    last_.valid = true;
    last_.saved = true;
    last_.homeSet = s.homeSet != 0;
    last_.latE7 = s.latE7;
    last_.lonE7 = s.lonE7;
    last_.homeLatE7 = s.homeLatE7;
    last_.homeLonE7 = s.homeLonE7;
    last_.altRelM = s.altRelM;
    last_.groundspeedMps = s.groundspeedMps;
    last_.courseDeg = s.courseDeg;
}

void LostTracker::save(Preferences &p, uint32_t nowMs) {
    StoredPosition s;
    memset(&s, 0, sizeof(s));
    s.version = STORE_VERSION;
    s.homeSet = last_.homeSet;
    s.latE7 = last_.latE7;
    s.lonE7 = last_.lonE7;
    s.homeLatE7 = last_.homeLatE7;
    s.homeLonE7 = last_.homeLonE7;
    s.altRelM = last_.altRelM;
    s.groundspeedMps = last_.groundspeedMps;
    s.courseDeg = last_.courseDeg;
    p.putBytes(STORE_KEY, &s, sizeof(s));
    savedOnce_ = true;
    savedMs_ = nowMs;
    savedLatE7_ = last_.latE7;
    savedLonE7_ = last_.lonE7;
}

void LostTracker::update(const TelemetrySnapshot &d, bool linkAlive, uint32_t nowMs, Preferences &p) {
    if (!linkAlive) {
        // Act once, as the link goes. Switching off on the ground isn't a loss.
        if (heard_ && flying_ && fresh_) {
            last_.lost = true;
            lostMs_ = nowMs;
            autoPending_ = true;
            save(p, nowMs);
        }
        flying_ = false;
        return;
    }
    heard_ = true;
    last_.lost = false;
    autoPending_ = false;

    bool away = d.homeSet && d.havePos && d.homeDistM > FLYING_DIST_M;
    bool flying = (d.armedKnown && d.armed) || away || d.altRelM > FLYING_HEIGHT_M;
    if (flying && !flying_) savedOnce_ = false; // a new flight

    bool noFix = d.haveGps && d.gpsOk && d.gpsFix < 2;
    if (flying && d.posOk && !noFix) {
        fresh_ = true;
        last_.valid = true;
        last_.saved = false;
        last_.homeSet = d.homeSet;
        last_.latE7 = d.latE7;
        last_.lonE7 = d.lonE7;
        last_.homeLatE7 = d.homeLatE7;
        last_.homeLonE7 = d.homeLonE7;
        last_.altRelM = d.altRelM;
        last_.groundspeedMps = d.groundspeedMps;
        last_.courseDeg = d.hdgDeg;
        last_.seenMs = nowMs;
    }

    if (fresh_) {
        if (flying) {
            float moved, brg;
            geoVector(savedLatE7_, savedLonE7_, last_.latE7, last_.lonE7, moved, brg);
            if (!savedOnce_ || (nowMs - savedMs_ >= SAVE_EVERY_MS && moved > SAVE_MOVE_M)) save(p, nowMs);
        } else if (flying_) {
            save(p, nowMs); // the flight has ended: keep where
        }
    }
    flying_ = flying;
}

bool LostTracker::autoShowDue(uint32_t nowMs) {
    if (!autoPending_ || !last_.lost || nowMs - lostMs_ < AUTO_SHOW_MS) return false;
    autoPending_ = false;
    return true;
}
