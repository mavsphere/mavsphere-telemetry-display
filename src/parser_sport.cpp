#include "parsers.h"

// Each data frame on the bus: 0x7E, sensor id, 0x10, data id (2, LE),
// value (4, LE), checksum. 0x7D escapes the next byte (XOR 0x20).
enum : uint16_t {
    ID_ALT = 0x0100, ID_VARIO = 0x0110, ID_CURR = 0x0200, ID_VFAS = 0x0210, ID_CELLS = 0x0300,
    ID_FUEL = 0x0600, ID_GPS_LL = 0x0800, ID_GPS_ALT = 0x0820, ID_GPS_SPEED = 0x0830,
    ID_GPS_COURSE = 0x0840, ID_ASPD = 0x0A00, ID_RSSI = 0xF101,
};

static bool known(uint16_t id) {
    uint16_t base = id & 0xFFF0; // several sensors of a kind use consecutive ids
    return base == ID_ALT || base == ID_VARIO || base == ID_CURR || base == ID_VFAS || base == ID_CELLS ||
           base == ID_FUEL || base == ID_GPS_LL || base == ID_GPS_ALT || base == ID_GPS_SPEED ||
           base == ID_GPS_COURSE || base == ID_ASPD || id == ID_RSSI;
}

bool SportParser::feed(uint8_t c) {
    if (c == 0x7E) {
        active_ = true;
        escape_ = false;
        len_ = 0;
        return false;
    }
    if (!active_) return false;
    if (c == 0x7D) { escape_ = true; return false; }
    if (escape_) { c ^= 0x20; escape_ = false; }
    buf_[len_++] = c;
    if (len_ == 2 && buf_[1] != 0x10) { active_ = false; return false; } // not a data frame
    if (len_ < 9) return false;
    active_ = false;
    uint16_t sum = 0;
    for (int i = 1; i < 9; i++) { sum += buf_[i]; sum += sum >> 8; sum &= 0xFF; }
    if (sum != 0xFF) return false;
    dataId_ = (uint16_t)(buf_[2] | (buf_[3] << 8));
    value_ = (uint32_t)buf_[4] | ((uint32_t)buf_[5] << 8) | ((uint32_t)buf_[6] << 16) | ((uint32_t)buf_[7] << 24);
    return known(dataId_);
}

void SportParser::apply(TelemetryStore &store) {
    int32_t v = (int32_t)value_;
    if (dataId_ == ID_RSSI) { // from the receiver, not the vehicle's sensors
        store.link((int)(value_ & 0xFF), -1);
        return;
    }
    store.alive(SRC_SPORT);
    switch (dataId_ & 0xFFF0) {
        case ID_ALT:   store.altitudeRel(PRI_RADIO_BARO, v / 100.0f); break;
        case ID_VARIO: store.climb(PRI_RADIO, v / 100.0f); break;
        case ID_CURR:  store.battery(PRI_RADIO, NAN, value_ / 10.0f, -1); break;
        case ID_VFAS:  store.battery(PRI_RADIO, value_ / 100.0f, NAN, -1); break;
        case ID_CELLS: break; // packed cell voltages: not decoded
        case ID_FUEL:  // percent on FrSky sensors; some firmware sends mAh used here
            if (value_ <= 100) store.battery(PRI_RADIO, NAN, NAN, (int)value_);
            else store.batteryUsed((float)value_);
            break;
        case ID_GPS_LL: {
            // bit31: longitude; bit30: south or west; the rest is minutes * 10000
            int32_t e7 = (int32_t)(((int64_t)(value_ & 0x3FFFFFFF) * 50) / 3);
            if (value_ & 0x40000000) e7 = -e7;
            uint32_t now = millis();
            if (value_ & 0x80000000) { lonE7_ = e7; lonMs_ = now; }
            else { latE7_ = e7; latMs_ = now; }
            if (latMs_ && lonMs_ && now - latMs_ < 3000 && now - lonMs_ < 3000) {
                store.gps(PRI_RADIO, 3, 255, NAN); // no fix type or satellite count on this bus
                store.position(PRI_RADIO, latE7_, lonE7_);
            }
            break;
        }
        case ID_GPS_ALT:    store.altitudeAbs(PRI_RADIO, v / 100.0); break;
        case ID_GPS_SPEED:  store.groundspeed(PRI_RADIO, value_ / 1000.0f * 0.514444f); break; // knots
        case ID_GPS_COURSE: store.heading(value_ / 100.0f); break;
        case ID_ASPD:       store.airspeed(PRI_RADIO, value_ / 10.0f * 0.514444f); break;     // knots
    }
}
