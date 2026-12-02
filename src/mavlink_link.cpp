#include "mavlink_link.h"

// Official MAVLink v2 headers (pulled by platformio.ini from
// github.com/mavlink/c_library_v2). mavlink_parse_char() is the standard,
// battle-tested framing/CRC/signing state machine — deliberately NOT
// hand-rolled here, since getting a manual MAVLink parser subtly wrong
// (wrong CRC_EXTRA table, wrong header length) fails silently and is a
// miserable thing to debug on hardware.
#include <common/mavlink.h>

void MavlinkLink::setBaud(uint32_t baud) {
    if (uart_) uart_->updateBaudRate(baud);
}

void MavlinkLink::begin(HardwareSerial &uartPort, uint32_t baud, int rxPin, int txPin) {
    uart_ = &uartPort;
    // 8N1 matches the radio's default UART framing. If you've changed the
    // radio's config away from default, update this to match.
    uart_->setRxBufferSize(1024); // rides out a slow redraw; must precede begin()
    uart_->begin(baud, SERIAL_8N1, rxPin, txPin);
}

const TelemetrySnapshot &MavlinkLink::data(uint32_t staleAfterMs) {
    uint32_t now = millis();
    auto fresh = [&](uint32_t last) { return last != 0 && now - last < staleAfterMs; };
    snapshot_.attitudeOk = fresh(snapshot_.lastAttitudeMs);
    snapshot_.vfrHudOk   = fresh(snapshot_.lastVfrHudMs);
    snapshot_.positionOk = fresh(snapshot_.lastPosMs);
    snapshot_.sysOk      = fresh(snapshot_.lastSysMs);
    snapshot_.gpsOk      = fresh(snapshot_.lastGpsMs);
    snapshot_.radioOk    = fresh(snapshot_.lastRadioMs);
    snapshot_.heartbeatOk = fresh(snapshot_.lastHeartbeatMs);

    // A GPS module at 1 Hz can be 1.x s between sentences, so allow longer.
    auto nmeaFresh = [&](uint32_t last) { return last != 0 && now - last < (staleAfterMs > 3000 ? staleAfterMs : 3000); };
    snapshot_.nmeaOk = nmeaFresh(snapshot_.lastNmeaMs);
    snapshot_.groundspeedOk = snapshot_.vfrHudOk || nmeaFresh(snapshot_.lastNmeaSpeedMs);
    snapshot_.altitudeOk    = snapshot_.positionOk || nmeaFresh(snapshot_.lastNmeaAltMs);
    snapshot_.climbOk       = snapshot_.vfrHudOk || nmeaFresh(snapshot_.lastNmeaAltMs);
    if (snapshot_.armed) snapshot_.flightTimeS = (now - snapshot_.armedAtMs) / 1000;
    return snapshot_;
}

bool MavlinkLink::isLinkAlive(uint32_t staleAfterMs) const {
    uint32_t now = millis();
    if (snapshot_.heartbeatSeen && now - snapshot_.lastHeartbeatMs < staleAfterMs) return true;
    uint32_t nmeaStale = staleAfterMs > 3000 ? staleAfterMs : 3000;
    return snapshot_.lastNmeaMs != 0 && now - snapshot_.lastNmeaMs < nmeaStale;
}

void MavlinkLink::poll() {
    if (!uart_) return;

    uint8_t chunk[64];
    int avail;
    while ((avail = uart_->available()) > 0) {
        size_t n = 0;
        while (n < sizeof(chunk) && n < (size_t)avail) chunk[n++] = (uint8_t)uart_->read();
        if (tap_) tap_(chunk, n);
        for (size_t i = 0; i < n; i++) feedByte(chunk[i]);
    }
}

static void track(float &maxValue, float v) {
    if (isnan(maxValue) || v > maxValue) maxValue = v;
}

void MavlinkLink::setHome() {
    if (!snapshot_.havePos || snapshot_.gpsFix < 3) return;
    snapshot_.homeLatE7 = snapshot_.latE7;
    snapshot_.homeLonE7 = snapshot_.lonE7;
    snapshot_.homeSet = true;
}

// Flat-earth distance and bearing: accurate to well under 1% over RC ranges.
void MavlinkLink::updateHomeVector() {
    if (!snapshot_.homeSet || !snapshot_.havePos) return;
    const double toRad = 3.14159265358979 / 180.0 * 1e-7;
    double lat = snapshot_.latE7 * toRad;
    double dN = (snapshot_.homeLatE7 - snapshot_.latE7) * toRad;
    double dE = (snapshot_.homeLonE7 - snapshot_.lonE7) * toRad * cos(lat);
    snapshot_.homeDistM = (float)(6371000.0 * sqrt(dN * dN + dE * dE));
    double brg = atan2(dE, dN) * 180.0 / 3.14159265358979;
    if (brg < 0) brg += 360.0;
    snapshot_.homeBearingDeg = (float)brg;
}

void MavlinkLink::resetMax() {
    snapshot_.maxAirspeedMps = snapshot_.maxGroundspeedMps = snapshot_.maxAltRelM = NAN;
    // A bare GPS has no arm point: "reset" is when you say you're on the ground.
    if (snapshot_.lastNmeaAltMs != 0 && millis() - snapshot_.lastNmeaAltMs < 3000) {
        nmeaBaselineM_ = nmeaAltMslM_;
        nmeaBaselineSet_ = true;
        snapshot_.altRelM = 0;
        setHome();
        updateHomeVector();
    }
}

// A valid NMEA sentence arrived: copy what it carries into the snapshot.
void MavlinkLink::handleNmea(NmeaEvent e) {
    uint32_t now = millis();
    const NmeaData &n = nmea_.data();
    snapshot_.lastNmeaMs = now;

    if (e == NmeaEvent::GGA) {
        snapshot_.sats = n.sats;
        snapshot_.hdop = n.hdop;
        snapshot_.lastGpsMs = now;
        // GGA quality: 0 none, 1 GPS, 2 DGPS, 4 RTK fixed, 5 RTK float
        snapshot_.gpsFix = n.quality == 0 ? 1 : n.quality == 2 ? 4 : n.quality == 4 ? 6 : n.quality == 5 ? 5 : 3;
        if (n.quality > 0 && n.haveLatLon) {
            snapshot_.latE7 = (int32_t)(n.lat * 1e7);
            snapshot_.lonE7 = (int32_t)(n.lon * 1e7);
            snapshot_.havePos = true;
            if (!snapshot_.homeSet) setHome(); // first fix, until reset
            updateHomeVector();
        }
        if (n.quality > 0 && !isnan(n.altMslM)) {
            nmeaAltMslM_ = n.altMslM;
            if (!nmeaBaselineSet_) { nmeaBaselineM_ = n.altMslM; nmeaBaselineSet_ = true; }
            snapshot_.altRelM = (float)(n.altMslM - nmeaBaselineM_);
            snapshot_.lastNmeaAltMs = now;
            track(snapshot_.maxAltRelM, snapshot_.altRelM);

            // Climb rate from altitude change, smoothed (GPS altitude is noisy).
            if (nmeaClimbPrimed_ && now - nmeaPrevAltMs_ > 100 && now - nmeaPrevAltMs_ < 3000) {
                float raw = (float)((n.altMslM - nmeaPrevAltM_) / ((now - nmeaPrevAltMs_) / 1000.0));
                snapshot_.climbMps = 0.7f * snapshot_.climbMps + 0.3f * raw;
            } else if (!nmeaClimbPrimed_) {
                snapshot_.climbMps = 0;
            }
            nmeaPrevAltM_ = n.altMslM;
            nmeaPrevAltMs_ = now;
            nmeaClimbPrimed_ = true;
        }
    } else if (e == NmeaEvent::RMC || e == NmeaEvent::VTG) {
        if (n.haveSpeed) {
            snapshot_.groundspeedMps = n.speedMps;
            snapshot_.lastNmeaSpeedMs = now;
            track(snapshot_.maxGroundspeedMps, n.speedMps);
        }
        if (e == NmeaEvent::RMC && !isnan(n.courseDeg)) snapshot_.hdgCdeg = (uint16_t)(n.courseDeg * 100);
        if (e == NmeaEvent::RMC && n.haveLatLon) { // position between GGAs
            snapshot_.latE7 = (int32_t)(n.lat * 1e7);
            snapshot_.lonE7 = (int32_t)(n.lon * 1e7);
            snapshot_.havePos = true;
            updateHomeVector();
        }
    }
}

void MavlinkLink::feedByte(uint8_t c) {
    mavlink_message_t msg;
    mavlink_status_t status;

    // Both protocols are decoded all the time: NMEA text and MAVLink frames can't
    // be mistaken for each other, so the source is simply whichever one arrives.
    NmeaEvent ne = nmea_.feed(c);
    if (ne != NmeaEvent::NONE) handleNmea(ne);

    if (!mavlink_parse_char(MAVLINK_COMM_0, c, &msg, &status)) return;

    // The telemetry radio reports its own link quality; it is not the autopilot.
    if (msg.msgid == MAVLINK_MSG_ID_RADIO_STATUS) {
        mavlink_radio_status_t rs;
        mavlink_msg_radio_status_decode(&msg, &rs);
        snapshot_.rssi = rs.rssi;
        snapshot_.remRssi = rs.remrssi;
        snapshot_.lastRadioMs = millis();
        return;
    }

    // Ignore anything not from the flight controller (GCS, radio, gimbal...),
    // so their heartbeats can't make a dead link look alive.
    if (msg.compid != MAV_COMP_ID_AUTOPILOT1) return;

    uint32_t now = millis();

    switch (msg.msgid) {
        case MAVLINK_MSG_ID_HEARTBEAT: {
            mavlink_heartbeat_t hb;
            mavlink_msg_heartbeat_decode(&msg, &hb);
            snapshot_.heartbeatSeen = true;
            snapshot_.lastHeartbeatMs = now;
            snapshot_.mavType = hb.type;
            snapshot_.customMode = hb.custom_mode;
            bool armed = (hb.base_mode & MAV_MODE_FLAG_SAFETY_ARMED) != 0;
            if (armed && !snapshot_.armed) {
                snapshot_.armedAtMs = now;
                snapshot_.flightTimeS = 0;
                setHome(); // home is where it armed
                updateHomeVector();
            } else if (!armed && snapshot_.armed) {
                snapshot_.flightTimeS = (now - snapshot_.armedAtMs) / 1000;
            }
            snapshot_.armed = armed;
            break;
        }

        case MAVLINK_MSG_ID_SYS_STATUS: {
            mavlink_sys_status_t st;
            mavlink_msg_sys_status_decode(&msg, &st);
            snapshot_.battV = st.voltage_battery == UINT16_MAX ? NAN : st.voltage_battery / 1000.0f;
            snapshot_.battA = st.current_battery < 0 ? NAN : st.current_battery / 100.0f;
            snapshot_.battPct = st.battery_remaining;
            snapshot_.lastSysMs = now;
            break;
        }

        case MAVLINK_MSG_ID_GPS_RAW_INT: {
            mavlink_gps_raw_int_t g;
            mavlink_msg_gps_raw_int_decode(&msg, &g);
            snapshot_.gpsFix = g.fix_type;
            snapshot_.sats = g.satellites_visible;
            snapshot_.hdop = g.eph == UINT16_MAX ? NAN : g.eph / 100.0f;
            snapshot_.lastGpsMs = now;
            break;
        }

        case MAVLINK_MSG_ID_ATTITUDE: {
            mavlink_attitude_t att;
            mavlink_msg_attitude_decode(&msg, &att);
            snapshot_.rollDeg  = att.roll  * RAD_TO_DEG;
            snapshot_.pitchDeg = att.pitch * RAD_TO_DEG;
            snapshot_.lastAttitudeMs = now;
            break;
        }

        case MAVLINK_MSG_ID_VFR_HUD: {
            mavlink_vfr_hud_t vfr;
            mavlink_msg_vfr_hud_decode(&msg, &vfr);
            snapshot_.airspeedMps    = vfr.airspeed;
            snapshot_.groundspeedMps = vfr.groundspeed;
            snapshot_.climbMps       = vfr.climb;
            track(snapshot_.maxAirspeedMps, vfr.airspeed);
            track(snapshot_.maxGroundspeedMps, vfr.groundspeed);
            snapshot_.lastVfrHudMs   = now;
            break;
        }

        case MAVLINK_MSG_ID_GLOBAL_POSITION_INT: {
            mavlink_global_position_int_t pos;
            mavlink_msg_global_position_int_decode(&msg, &pos);
            snapshot_.altMslM = pos.alt / 1000.0f;          // mm -> m, AMSL
            snapshot_.altRelM = pos.relative_alt / 1000.0f; // mm -> m, above home
            track(snapshot_.maxAltRelM, snapshot_.altRelM);
            snapshot_.lastPosMs = now;
            snapshot_.latE7 = pos.lat;
            snapshot_.lonE7 = pos.lon;
            snapshot_.hdgCdeg = pos.hdg;
            snapshot_.havePos = !(pos.lat == 0 && pos.lon == 0);
            if (!snapshot_.homeSet) setHome(); // provisional, until it arms
            updateHomeVector();
            break;
        }

        default:
            break;
    }
}
