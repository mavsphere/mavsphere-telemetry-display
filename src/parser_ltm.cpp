#include "parsers.h"

static uint8_t payloadLen(uint8_t f) {
    switch (f) {
        case 'G': return 14; // GPS
        case 'A': return 6;  // attitude
        case 'S': return 7;  // status
        case 'O': return 14; // origin (home)
        case 'N': return 6;  // navigation (not shown)
        case 'X': return 6;  // extra GPS (not shown)
        default:  return 0;
    }
}

bool LtmParser::feed(uint8_t c) {
    switch (state_) {
        case 0: state_ = c == '$' ? 1 : 0; return false;
        case 1: state_ = c == 'T' ? 2 : (c == '$' ? 1 : 0); return false;
        case 2:
            func_ = c;
            need_ = payloadLen(c);
            len_ = 0;
            sum_ = 0;
            state_ = need_ ? 3 : 0;
            return false;
        case 3:
            payload_[len_++] = c;
            sum_ ^= c;
            if (len_ == need_) state_ = 4;
            return false;
        default:
            state_ = c == '$' ? 1 : 0;
            return c == sum_;
    }
}

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static int16_t les16(const uint8_t *p) { return (int16_t)le16(p); }
static int32_t le32(const uint8_t *p) { return (int32_t)((uint32_t)le16(p) | ((uint32_t)le16(p + 2) << 16)); }

static const char *ltmMode(uint8_t m) {
    static const char *n[] = {"MANUAL", "RATE", "ANGLE", "HORIZON", "ACRO", "STAB 1", "STAB 2", "STAB 3",
                              "ALT HOLD", "POS HOLD", "WAYPOINT", "HEAD FREE", "CIRCLE", "RTH", "FOLLOW",
                              "LAND", "FBWA", "FBWB", "CRUISE", "UNKNOWN", "LAUNCH", "AUTOTUNE"};
    return m < sizeof(n) / sizeof(n[0]) ? n[m] : "UNKNOWN";
}

void LtmParser::apply(TelemetryStore &store) {
    const uint8_t *p = payload_;
    store.alive(SRC_LTM);
    switch (func_) {
        case 'G': {
            int32_t lat = le32(p), lon = le32(p + 4);
            uint8_t sats = p[13] >> 2, type = p[13] & 3; // 0/1 no fix, 2 2D, 3 3D
            store.gps(PRI_RADIO, type >= 2 ? type : 1, sats, NAN);
            store.altitudeRel(PRI_RADIO, le32(p + 9) / 100.0f); // cm above home
            if (type >= 2) {
                store.groundspeed(PRI_RADIO, (float)p[8]);
                store.position(PRI_RADIO, lat, lon);
            }
            break;
        }
        case 'A':
            store.attitude(PRI_RADIO, (float)les16(p + 2), (float)les16(p));
            store.heading(fmodf(les16(p + 4) + 360.0f, 360.0f));
            break;
        case 'S': {
            store.battery(PRI_RADIO, le16(p) / 1000.0f, NAN, -1);
            store.batteryUsed((float)le16(p + 2));
            store.link(p[4] * 100 / 254, -1);
            if (p[5] > 0) store.airspeed(PRI_RADIO, (float)p[5]); // 0 = no sensor
            store.mode(ltmMode(p[6] >> 2));
            store.armed((p[6] & 1) != 0);
            break;
        }
        case 'O':
            store.home(le32(p), le32(p + 4));
            break;
    }
}
