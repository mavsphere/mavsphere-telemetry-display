#include "mavlink_link.h"

// Official MAVLink v2 headers (pulled by platformio.ini from
// github.com/mavlink/c_library_v2). mavlink_parse_char() is the standard,
// battle-tested framing/CRC/signing state machine — deliberately NOT
// hand-rolled here, since getting a manual MAVLink parser subtly wrong
// (wrong CRC_EXTRA table, wrong header length) fails silently and is a
// miserable thing to debug on hardware.
#include <common/mavlink.h>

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
    return snapshot_;
}

bool MavlinkLink::isLinkAlive(uint32_t staleAfterMs) const {
    if (!snapshot_.heartbeatSeen) return false;
    return (millis() - snapshot_.lastHeartbeatMs) < staleAfterMs;
}

void MavlinkLink::poll() {
    if (!uart_) return;

    mavlink_message_t msg;
    mavlink_status_t status;

    while (uart_->available() > 0) {
        uint8_t c = (uint8_t)uart_->read();

        if (mavlink_parse_char(MAVLINK_COMM_0, c, &msg, &status)) {
            // Ignore anything not from the flight controller (GCS, radio,
            // gimbal...), so their heartbeats can't make a dead link look alive.
            if (msg.compid != MAV_COMP_ID_AUTOPILOT1) continue;

            uint32_t now = millis();

            switch (msg.msgid) {
                case MAVLINK_MSG_ID_HEARTBEAT: {
                    snapshot_.heartbeatSeen = true;
                    snapshot_.lastHeartbeatMs = now;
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
                    // vfr.alt is barometric alt (AMSL, from EKF) — the FC's
                    // best altitude estimate. Handy as a cross-check against
                    // GLOBAL_POSITION_INT below.
                    snapshot_.lastVfrHudMs = now;
                    break;
                }

                case MAVLINK_MSG_ID_GLOBAL_POSITION_INT: {
                    mavlink_global_position_int_t pos;
                    mavlink_msg_global_position_int_decode(&msg, &pos);
                    snapshot_.altMslM = pos.alt / 1000.0f;          // mm -> m, AMSL
                    snapshot_.altRelM = pos.relative_alt / 1000.0f; // mm -> m, above home
                    snapshot_.lastPosMs = now;
                    break;
                }

                default:
                    break; // ignore everything else
            }
        }
    }
}
