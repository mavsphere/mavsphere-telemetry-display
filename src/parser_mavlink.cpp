#include "parsers.h"
#include "modes.h"

// Official MAVLink v2 headers (pulled by platformio.ini from
// github.com/mavlink/c_library_v2). mavlink_parse_char() is the standard,
// battle-tested framing/CRC state machine - deliberately NOT hand-rolled.
#include <common/mavlink.h>
#include <stdio.h>

static constexpr uint32_t REPORT_MS = 10000;

// Who the display says it is. Deliberately not 255, the usual ground station
// id: no heartbeat is sent, so ArduPilot's GCS failsafe is not involved.
static constexpr uint8_t MY_SYSTEM = 253;
static constexpr uint8_t MY_COMPONENT = MAV_COMP_ID_ONBOARD_COMPUTER;

void MavlinkParser::report(uint32_t nowMs, bool asking) {
    if (!log_) return;
    char line[240];
    bool linked = asker_.linked(nowMs);
    if (linked != reportLinked_) {
        reportLinked_ = linked;
        if (linked) {
            snprintf(line, sizeof(line), "[streams] flight controller heartbeat heard (system %u)", (unsigned)vehicle_);
            log_(line);
            reportMs_ = nowMs;
            for (int i = 0; i < StreamAsker::COUNT; i++) asker_.takeCount(i);
        } else {
            log_("[streams] flight controller heartbeat lost");
        }
    }
    uint32_t elapsed = nowMs - reportMs_;
    if (!linked || elapsed < REPORT_MS) return;
    reportMs_ = nowMs;
    size_t n = snprintf(line, sizeof(line), "[streams] asking %s, asked %lu, accepted %lu. Hz:", asking ? "ON" : "off",
                        (unsigned long)sent_, (unsigned long)accepted_);
    for (int i = 0; i < StreamAsker::COUNT && n < sizeof(line); i++) {
        n += snprintf(line + n, sizeof(line) - n, " %s %.1f", StreamAsker::WANTED[i].name,
                      asker_.takeCount(i) * 1000.0f / elapsed);
    }
    log_(line);
}

size_t MavlinkParser::streamRequest(uint32_t nowMs, uint8_t *out) {
    static_assert(REQUEST_MAX >= MAVLINK_NUM_NON_PAYLOAD_BYTES + MAVLINK_MSG_ID_COMMAND_LONG_LEN, "request buffer too small");
    if (!vehicle_) return 0;
    int i = asker_.due(nowMs);
    if (i < 0) return 0;
    const WantedStream &w = StreamAsker::WANTED[i];
    mavlink_message_t msg;
    // Channel 1 keeps the outgoing sequence numbers apart from reception.
    mavlink_msg_command_long_pack_chan(MY_SYSTEM, MY_COMPONENT, MAVLINK_COMM_1, &msg,
                                       vehicle_, MAV_COMP_ID_AUTOPILOT1, MAV_CMD_SET_MESSAGE_INTERVAL, 0,
                                       (float)w.msgId, (float)w.intervalUs, 0, 0, 0, 0, 0);
    sent_++;
    if (log_) {
        char line[80];
        snprintf(line, sizeof(line), "[streams] asked for %s at %g Hz", w.name, 1000000.0 / w.intervalUs);
        log_(line);
    }
    return mavlink_msg_to_send_buffer(out, &msg);
}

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

    if (autopilot_) asker_.saw(msg.msgid, millis());

    switch (msg.msgid) {
        case MAVLINK_MSG_ID_COMMAND_ACK: {
            mavlink_command_ack_t ack;
            mavlink_msg_command_ack_decode(&msg, &ack);
            if (ack.command != MAV_CMD_SET_MESSAGE_INTERVAL ||
                (ack.target_system != MY_SYSTEM && ack.target_system != 0)) break;
            bool ok = ack.result == MAV_RESULT_ACCEPTED;
            if (ok) accepted_++;
            if (log_) { // the reply doesn't say which message it is about
                char line[64];
                if (ok) snprintf(line, sizeof(line), "[streams] reply: accepted");
                else    snprintf(line, sizeof(line), "[streams] reply: refused (MAV_RESULT %u)", (unsigned)ack.result);
                log_(line);
            }
            break;
        }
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
            vehicle_ = msg.sysid;
            asker_.heartbeat(millis());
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
