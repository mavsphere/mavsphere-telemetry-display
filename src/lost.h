#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include "telemetry.h"

// Remembers where the aircraft was last seen in flight, so it can be found
// after the link drops, even if the display is switched off in between.

struct LastSeen {
    bool valid = false;
    bool lost = false;      // the link dropped while it was flying, and isn't back
    bool saved = false;     // loaded from flash: from before the last power-up, age unknown
    bool homeSet = false;
    int32_t latE7 = 0, lonE7 = 0;
    int32_t homeLatE7 = 0, homeLonE7 = 0;
    float altRelM = 0;
    float groundspeedMps = 0;
    float courseDeg = NAN;  // heading or course at the time
    uint32_t seenMs = 0;    // millis() when seen (unless `saved`)
};

// Distance (m) and bearing (0..360 true) from point 1 to point 2.
void geoVector(int32_t lat1E7, int32_t lon1E7, int32_t lat2E7, int32_t lon2E7, float &distM, float &bearingDeg);
// "N", "NE", ... for a bearing.
const char *compassPoint(float bearingDeg);
// True if the heading in the snapshot can be trusted to say where the nose points.
bool headingUsable(const TelemetrySnapshot &d);

class LostTracker {
public:
    void load(Preferences &p);
    // Call about 10 times a second.
    void update(const TelemetrySnapshot &d, bool linkAlive, uint32_t nowMs, Preferences &p);
    const LastSeen &last() const { return last_; }
    // True once per loss, when it has lasted long enough to bring up the find page.
    bool autoShowDue(uint32_t nowMs);

private:
    void save(Preferences &p, uint32_t nowMs);

    LastSeen last_;
    bool heard_ = false;    // the link has been up since power-up
    bool flying_ = false;   // as of the last contact
    bool fresh_ = false;    // last_ was recorded during the current flight
    bool savedOnce_ = false;
    bool autoPending_ = false;
    uint32_t lostMs_ = 0, savedMs_ = 0;
    int32_t savedLatE7_ = 0, savedLonE7_ = 0;
};
