#!/usr/bin/env python3
"""Fake aircraft telemetry over UDP for the tdisplay_wifi / instrument_wifi builds.

Sends HEARTBEAT, ATTITUDE, VFR_HUD and GLOBAL_POSITION_INT at 10 Hz, flying a
gentle loop: banking left/right, pitching, climbing and speeding up/down.

  pip install pymavlink
  python3 tools/telemetry_sim.py --target 192.168.137.255     # broadcast on a Windows hotspot
  python3 tools/telemetry_sim.py --target 192.168.4.1         # or one device's IP
"""
import argparse, math, socket, time
from pymavlink.dialects.v20 import common as mavlink2

ap = argparse.ArgumentParser()
ap.add_argument("--target", default="255.255.255.255", help="UDP destination (broadcast or device IP)")
ap.add_argument("--port", type=int, default=14550)
ap.add_argument("--rate", type=float, default=10.0, help="Hz")
ap.add_argument("--dropout", type=float, default=0,
                help="every N seconds stop sending for 5 s to test NO LINK (0 = never)")
a = ap.parse_args()

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
mav = mavlink2.MAVLink(None, srcSystem=1, srcComponent=1)  # component 1 = autopilot

def send(msg):
    sock.sendto(msg.pack(mav), (a.target, a.port))

t0 = time.time(); last_hb = 0
print(f"Sending to {a.target}:{a.port} at {a.rate} Hz - Ctrl+C to stop")
while True:
    t = time.time() - t0
    if a.dropout and (t % a.dropout) > a.dropout - 5:
        time.sleep(0.2); continue
    roll  = 35 * math.sin(t / 4)
    pitch = 12 * math.sin(t / 6)
    yaw   = (t * 10) % 360
    air   = 18 + 12 * math.sin(t / 9)          # m/s
    gnd   = air + 2 * math.sin(t / 5)
    alt   = 120 + 80 * math.sin(t / 15)        # m
    ms = int(t * 1000) & 0xFFFFFFFF
    if time.time() - last_hb > 1:
        last_hb = time.time()
        send(mav.heartbeat_encode(mavlink2.MAV_TYPE_FIXED_WING, mavlink2.MAV_AUTOPILOT_ARDUPILOTMEGA,
                                  0, 0, mavlink2.MAV_STATE_ACTIVE))
    send(mav.attitude_encode(ms, math.radians(roll), math.radians(pitch), math.radians(yaw), 0, 0, 0))
    send(mav.vfr_hud_encode(air, gnd, int(yaw), 60, alt, 0))
    send(mav.global_position_int_encode(ms, int(54.85e7), int(-1.83e7), int((alt + 200) * 1000),
                                        int(alt * 1000), int(gnd * 100), 0, 0, int(yaw * 100)))
    time.sleep(1 / a.rate)
