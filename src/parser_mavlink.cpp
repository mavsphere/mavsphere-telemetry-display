#include "parsers.h"
#include "modes.h"

// Official MAVLink v2 headers (pulled by platformio.ini from
// github.com/mavlink/c_library_v2). mavlink_parse_char() is the standard,
// battle-tested framing/CRC state machine - deliberately NOT hand-rolled.
#include <common/mavlink.h>

bool MavlinkParser::feed(uint8_t c) {
    static_assert(sizeof(mavlink_message_t) <= sizeof(msgBuf_), "message buffer too small");
    mavlink_message_t msg;
    mavlink_status_t status;
    if (!mavlink_parse_char(MAVLINK_COMM_0, c, &msg, &status)) return false;
    // The telemetry radio reports its own link quality; it is not the autopilot.
    // Anything else not from the flight controller (GCS, gimbal...) is ignored,
    // so their heartbeats can't make a dead link look alive.
    autopilot_ = msg.compid == MAV_COMP_ID_AUTOPILOT1;
    if (!autopilot_ && msg.msgid != MAVLINK_MSG_ID_RADIO_STATUS) return false;
    memcpy(msgBuf_, &msg, sizeof(msg));
    return true;
}

void MavlinkParser::apply(TelemetryStore &store) {
    mavlink_message_t msg;
    memcpy(&msg, msgBuf_, sizeof(msg));

    switch (msg.msgid) {
        case MAVLINK_MSG_ID_RADIO_STATUS: {
            mavlink_radio_status_t rs;
            mavlink_msg_radio_status_decode(&msg, &rs);
            store.link(rs.rssi * 100 / 254, rs.remrssi * 100 / 254);
            break;
        }
        case MAVLINK_MSG_ID_HEARTBEAT: {
            mavlink_heartbeat_t hb;
            mavlink_msg_heartbeat_decode(&msg, &hb);
            store.heartbeat();
            char mode[MODE_TEXT_MAX];
            flightModeName(hb.type, hb.custom_mode, mode, sizeof(mode));
            store.mode(mode);
            store.armed((hb.base_mode & MAV_MODE_FLAG_SAFETY_ARMED) != 0);
            break;
        }
        case MAVLINK_MSG_ID_SYS_STATUS: {
            mavlink_sys_status_t st;
            mavlink_msg_sys_status_decode(&msg, &st);
            store.battery(PRI_MAVLINK,
                          st.voltage_battery == UINT16_MAX ? NAN : st.voltage_battery / 1000.0f,
                          st.current_battery < 0 ? NAN : st.current_battery / 100.0f,
                          st.battery_remaining);
            break;
        }
        case MAVLINK_MSG_ID_BATTERY_STATUS: {
            mavlink_battery_status_t b;
            mavlink_msg_battery_status_decode(&msg, &b);
            if (b.id != 0) break; // the first battery only
            if (b.current_consumed >= 0) store.batteryUsed((float)b.current_consumed);
            // voltages[]: per-cell millivolts, or the pack total in the first slot.
            int n = 0;
            uint16_t lowest = UINT16_MAX;
            for (int i = 0; i < 10; i++) {
                if (b.voltages[i] == UINT16_MAX || b.voltages[i] == 0) break;
                if (b.voltages[i] < lowest) lowest = b.voltages[i];
                n++;
            }
            store.batteryCells(n > 1 ? n : 0, n > 1 ? lowest / 1000.0f : NAN,
                               b.temperature == INT16_MAX ? NAN : b.temperature / 100.0f);
            break;
        }
        case MAVLINK_MSG_ID_GPS_RAW_INT: {
            mavlink_gps_raw_int_t g;
            mavlink_msg_gps_raw_int_decode(&msg, &g);
            store.gps(PRI_MAVLINK, g.fix_type, g.satellites_visible, g.eph == UINT16_MAX ? NAN : g.eph / 100.0f);
            break;
        }
        case MAVLINK_MSG_ID_ATTITUDE: {
            mavlink_attitude_t att;
            mavlink_msg_attitude_decode(&msg, &att);
            store.attitude(PRI_MAVLINK, att.roll * RAD_TO_DEG, att.pitch * RAD_TO_DEG);
            break;
        }
        case MAVLINK_MSG_ID_VFR_HUD: {
            mavlink_vfr_hud_t v;
            mavlink_msg_vfr_hud_decode(&msg, &v);
            store.airspeed(PRI_MAVLINK, v.airspeed);
            store.groundspeed(PRI_MAVLINK, v.groundspeed);
            store.climb(PRI_MAVLINK, v.climb);
            break;
        }
        case MAVLINK_MSG_ID_GLOBAL_POSITION_INT: {
            mavlink_global_position_int_t p;
            mavlink_msg_global_position_int_decode(&msg, &p);
            store.altitudeRel(PRI_MAVLINK, p.relative_alt / 1000.0f); // mm above home
            store.altitudeMsl(p.alt / 1000.0f);
            if (p.hdg != UINT16_MAX) store.heading(p.hdg / 100.0f);
            store.position(PRI_MAVLINK, p.lat, p.lon);
            break;
        }
        default:
            break;
    }
}
