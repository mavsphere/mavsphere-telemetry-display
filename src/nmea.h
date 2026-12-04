#pragma once
#include <Arduino.h>

// Minimal NMEA 0183 parser for a GPS module (u-blox M10 and similar) whose
// serial output is passed through the telemetry radio. Reads GGA (fix, satellites,
// position, altitude), RMC (speed, course) and VTG (speed). Every sentence is
// checksum-checked, so line noise and MAVLink bytes are rejected.
enum class NmeaEvent : uint8_t { NONE, GGA, RMC, VTG, OTHER };

struct NmeaData {
    // From GGA
    uint8_t quality = 0;      // 0 = no fix, 1 = GPS, 2 = DGPS, 4/5 = RTK
    uint8_t sats = 0;
    float hdop = NAN;
    double altMslM = NAN;     // metres above sea level
    // Position (GGA or RMC), valid when haveLatLon
    double lat = 0, lon = 0;
    bool haveLatLon = false;
    // From RMC / VTG, valid when haveSpeed
    float speedMps = 0;
    bool haveSpeed = false;
    float courseDeg = NAN;
};

class NmeaParser {
public:
    // Feed one byte. Returns the type of sentence if this byte completed a
    // valid one (the matching fields in data() were just updated).
    NmeaEvent feed(uint8_t c);
    const NmeaData &data() const { return data_; }

private:
    NmeaEvent parseLine();
    void setPosition(const char *lat, const char *ns, const char *lon, const char *ew);
    void setSpeed(double knots);

    char line_[100];
    uint8_t len_ = 0;
    bool active_ = false;
    NmeaData data_;
};

// "ddmm.mmmm" + hemisphere letter -> signed degrees. Exposed for tests.
double nmeaCoordinate(const char *value, char hemisphere);
