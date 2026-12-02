#include "nmea.h"
#include <stdlib.h>
#include <string.h>

double nmeaCoordinate(const char *value, char hemisphere) {
    if (!value || !*value) return 0;
    double v = atof(value);
    int deg = (int)(v / 100.0);
    double d = deg + (v - deg * 100.0) / 60.0;
    return (hemisphere == 'S' || hemisphere == 'W') ? -d : d;
}

static int hexval(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

NmeaEvent NmeaParser::feed(uint8_t c) {
    if (c == '$') { // start of a sentence, whatever came before
        active_ = true;
        len_ = 0;
        line_[len_++] = '$';
        return NmeaEvent::NONE;
    }
    if (!active_) return NmeaEvent::NONE;

    if (c == '\r' || c == '\n') {
        active_ = false;
        line_[len_] = 0;
        return len_ > 8 ? parseLine() : NmeaEvent::NONE;
    }
    // Printable ASCII only: anything else means this is not NMEA (e.g. MAVLink).
    if (c < 0x20 || c > 0x7E || len_ >= sizeof(line_) - 1) {
        active_ = false;
        return NmeaEvent::NONE;
    }
    line_[len_++] = (char)c;
    return NmeaEvent::NONE;
}

NmeaEvent NmeaParser::parseLine() {
    // Checksum: XOR of everything between '$' and '*', as two hex digits.
    char *star = strchr(line_, '*');
    if (!star || strlen(star) < 3) return NmeaEvent::NONE;
    uint8_t sum = 0;
    for (const char *p = line_ + 1; p < star; p++) sum ^= (uint8_t)*p;
    int hi = hexval(star[1]), lo = hexval(star[2]);
    if (hi < 0 || lo < 0 || sum != (uint8_t)(hi * 16 + lo)) return NmeaEvent::NONE;
    *star = 0;

    // Split on commas, in place. f[0] is the sentence id, e.g. "GNGGA".
    char *f[20];
    int n = 0;
    f[n++] = line_ + 1;
    for (char *p = line_ + 1; *p && n < 20; p++) {
        if (*p == ',') { *p = 0; f[n++] = p + 1; }
    }
    size_t idLen = strlen(f[0]);
    if (idLen < 5) return NmeaEvent::OTHER;
    const char *type = f[0] + idLen - 3; // talker-independent: GPGGA, GNGGA, ...

    auto field = [&](int i) -> const char * { return i < n ? f[i] : ""; };

    if (!strcmp(type, "GGA")) {
        data_.quality = (uint8_t)atoi(field(6));
        data_.sats = (uint8_t)atoi(field(7));
        data_.hdop = *field(8) ? (float)atof(field(8)) : NAN;
        if (data_.quality > 0) {
            if (*field(2) && *field(4)) {
                data_.lat = nmeaCoordinate(field(2), *field(3));
                data_.lon = nmeaCoordinate(field(4), *field(5));
                data_.haveLatLon = true;
            }
            data_.altMslM = *field(9) ? atof(field(9)) : NAN;
        } else {
            data_.haveLatLon = false;
            data_.altMslM = NAN;
        }
        return NmeaEvent::GGA;
    }
    if (!strcmp(type, "RMC")) {
        bool valid = *field(2) == 'A';
        data_.haveSpeed = valid && *field(7);
        if (data_.haveSpeed) data_.speedMps = (float)(atof(field(7)) * 0.514444); // knots
        data_.courseDeg = (valid && *field(8)) ? (float)atof(field(8)) : NAN;
        if (valid && *field(3) && *field(5)) {
            data_.lat = nmeaCoordinate(field(3), *field(4));
            data_.lon = nmeaCoordinate(field(5), *field(6));
            data_.haveLatLon = true;
        }
        return NmeaEvent::RMC;
    }
    if (!strcmp(type, "VTG")) {
        bool valid = *field(9) != 'N'; // mode indicator: N = data not valid
        data_.haveSpeed = valid && *field(5);
        if (data_.haveSpeed) data_.speedMps = (float)(atof(field(5)) * 0.514444); // knots
        return NmeaEvent::VTG;
    }
    return NmeaEvent::OTHER; // checksummed but not one we read: still proves the module is talking
}
