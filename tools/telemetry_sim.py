#!/usr/bin/env python3
"""Fake aircraft telemetry over UDP for the tdisplay_wifi / instrument_wifi builds.

Sends HEARTBEAT, ATTITUDE, VFR_HUD and GLOBAL_POSITION_INT at 10 Hz, flying a
gentle loop: banking left/right, pitching, climbing and speeding up/down.

  pip install pymavlink
  python3 tools/telemetry_sim.py --target 192.168.137.255     # broadcast on a Windows hotspot
  python3 tools/telemetry_sim.py --target 192.168.4.1         # or one device's IP

Add --nmea to send what a bare GPS module sends (GGA, RMC and VTG at 1 Hz)
instead of MAVLink, to try the GPS-only display. Add --serial COM5 (or
/dev/ttyUSB0) to write to a serial port, e.g. to the unit's radio pins through
a USB-serial adapter, instead of UDP (pip install pyserial; use --baud to match).
"""
import argparse, math, socket, time
from pymavlink.dialects.v20 import common as mavlink2

ap = argparse.ArgumentParser()
ap.add_argument("--target", default="255.255.255.255", help="UDP destination (broadcast or device IP)")
ap.add_argument("--port", type=int, default=14550)
ap.add_argument("--rate", type=float, default=10.0, help="Hz")
ap.add_argument("--dropout", type=float, default=0,
                help="every N seconds stop sending for 5 s to test NO LINK (0 = never)")
ap.add_argument("--nmea", action="store_true", help="send raw NMEA GPS sentences instead of MAVLink")
ap.add_argument("--serial", help="write to this serial port instead of UDP")
ap.add_argument("--baud", type=int, default=57600)
a = ap.parse_args()
if a.nmea and a.rate > 1:
    a.rate = 1.0  # a GPS module sends once a second

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
mav = mavlink2.MAVLink(None, srcSystem=1, srcComponent=1)  # component 1 = autopilot

port = None
if a.serial:
    import serial
    port = serial.Serial(a.serial, a.baud)

def emit(data):
    if port: port.write(data)
    else: sock.sendto(data, (a.target, a.port))

def send(msg):
    emit(msg.pack(mav))

def nmea(body):
    cs = 0
    for ch in body: cs ^= ord(ch)
    emit(f"${body}*{cs:02X}\r\n".encode())

def coord(v, width):
    d = int(abs(v)); m = (abs(v) - d) * 60
    return f"{d:0{width}d}{m:07.4f}"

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
    if a.nmea:
        lat, lon = 54.85, -1.83
        hhmmss = time.strftime("%H%M%S", time.gmtime())
        nmea(f"GNGGA,{hhmmss}.00,{coord(lat,2)},N,{coord(lon,3)},W,1,12,0.8,{alt + 200:.1f},M,48.0,M,,")
        nmea(f"GNRMC,{hhmmss}.00,A,{coord(lat,2)},N,{coord(lon,3)},W,{gnd * 1.94384:.2f},{yaw:.1f},021226,,,A")
        nmea(f"GNVTG,{yaw:.1f},T,,M,{gnd * 1.94384:.2f},N,{gnd * 3.6:.2f},K,A")
        time.sleep(1 / a.rate)
        continue
    if time.time() - last_hb > 1:
        last_hb = time.time()
        send(mav.heartbeat_encode(mavlink2.MAV_TYPE_FIXED_WING, mavlink2.MAV_AUTOPILOT_ARDUPILOTMEGA,
                                  0, 0, mavlink2.MAV_STATE_ACTIVE))
    send(mav.attitude_encode(ms, math.radians(roll), math.radians(pitch), math.radians(yaw), 0, 0, 0))
    send(mav.vfr_hud_encode(air, gnd, int(yaw), 60, alt, 0))
    send(mav.global_position_int_encode(ms, int(54.85e7), int(-1.83e7), int((alt + 200) * 1000),
                                        int(alt * 1000), int(gnd * 100), 0, 0, int(yaw * 100)))
    time.sleep(1 / a.rate)
