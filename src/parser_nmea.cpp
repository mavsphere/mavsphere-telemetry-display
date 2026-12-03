#include "parsers.h"

bool NmeaSource::feed(uint8_t c) {
    event_ = nmea_.feed(c);
    return event_ != NmeaEvent::NONE;
}

void NmeaSource::apply(TelemetryStore &store) {
    const NmeaData &n = nmea_.data();
    store.alive(SRC_NMEA);

    if (event_ == NmeaEvent::GGA) {
        // GGA quality: 0 none, 1 GPS, 2 DGPS, 4 RTK fixed, 5 RTK float
        uint8_t fix = n.quality == 0 ? 1 : n.quality == 2 ? 4 : n.quality == 4 ? 6 : n.quality == 5 ? 5 : 3;
        store.gps(PRI_NMEA, fix, n.sats, n.hdop);
        if (n.quality > 0 && n.haveLatLon) store.position(PRI_NMEA, (int32_t)(n.lat * 1e7), (int32_t)(n.lon * 1e7));
        if (n.quality > 0 && !isnan(n.altMslM)) store.altitudeAbs(PRI_NMEA, n.altMslM);
    } else if (event_ == NmeaEvent::RMC || event_ == NmeaEvent::VTG) {
        if (n.haveSpeed) store.groundspeed(PRI_NMEA, n.speedMps);
        if (event_ == NmeaEvent::RMC && !isnan(n.courseDeg)) store.heading(n.courseDeg);
        if (event_ == NmeaEvent::RMC && n.haveLatLon) // position between GGAs
            store.position(PRI_NMEA, (int32_t)(n.lat * 1e7), (int32_t)(n.lon * 1e7));
    }
}
