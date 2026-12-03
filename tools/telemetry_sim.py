#!/usr/bin/env python3
"""Fake aircraft telemetry over UDP for the tdisplay_wifi / instrument_wifi builds.

Sends HEARTBEAT, ATTITUDE, VFR_HUD and GLOBAL_POSITION_INT at 10 Hz, flying a
gentle loop: banking left/right, pitching, climbing and speeding up/down.

  pip install pymavlink
  python3 tools/telemetry_sim.py --target 192.168.137.255     # broadcast on a Windows hotspot
  python3 tools/telemetry_sim.py --target 192.168.4.1         # or one device's IP

Add --protocol nmea to send what a bare GPS module sends (GGA, RMC and VTG,
1 Hz unless --rate says otherwise) instead of MAVLink, to try the GPS-only
display; --nmea is short for it. --protocol crsf, ltm or sport sends those
instead (pymavlink is only needed for MAVLink). Add --serial COM5 (or
/dev/ttyUSB0) to write to a serial port, e.g. to the unit's radio pins through
a USB-serial adapter, instead of UDP (pip install pyserial; use --baud to match).
S.Port is an inverted signal: over a serial port it needs an inverter (or an
adapter set to invert TX). Over UDP it needs nothing.
"""
import argparse, math, socket, struct, time

ap = argparse.ArgumentParser()
ap.add_argument("--target", default="255.255.255.255", help="UDP destination (broadcast or device IP)")
ap.add_argument("--port", type=int, default=14550)
ap.add_argument("--rate", type=float, help="Hz (default 10, or 1 for NMEA)")
ap.add_argument("--dropout", type=float, default=0,
                help="every N seconds stop sending for 5 s to test NO LINK (0 = never)")
ap.add_argument("--protocol", choices=("mavlink", "nmea", "crsf", "ltm", "sport"), default="mavlink")
ap.add_argument("--nmea", dest="protocol", action="store_const", const="nmea", help="same as --protocol nmea")
ap.add_argument("--serial", help="write to this serial port instead of UDP")
ap.add_argument("--baud", type=int, default=57600)
a = ap.parse_args()
if a.rate is None:
    a.rate = 1.0 if a.protocol == "nmea" else 10.0
if a.rate <= 0:
    ap.error("--rate must be more than 0")

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
if a.protocol == "mavlink":
    from pymavlink.dialects.v20 import common as mavlink2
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

def crsf(kind, payload):
    body = bytes([kind]) + payload
    crc = 0
    for x in body:
        crc ^= x
        for _ in range(8):
            crc = ((crc << 1) ^ 0xD5) & 0xFF if crc & 0x80 else (crc << 1) & 0xFF
    emit(bytes([0xC8, len(body) + 1]) + body + bytes([crc]))

def ltm(func, payload):
    x = 0
    for b in payload: x ^= b
    emit(b"$T" + func.encode() + payload + bytes([x]))

def sport(data_id, value, sensor=0x1B):
    body = struct.pack("<BHI", 0x10, data_id, value & 0xFFFFFFFF)
    total = 0
    for b in body:
        total += b
        total = (total + (total >> 8)) & 0xFF
    out = bytearray([0x7E, sensor])
    for b in body + bytes([0xFF - total]):
        out += bytes([0x7D, b ^ 0x20]) if b in (0x7D, 0x7E) else bytes([b])
    emit(bytes(out))

t0 = time.time(); last_hb = 0
print(f"Sending {a.protocol} to {a.serial or f'{a.target}:{a.port}'} at {a.rate} Hz - Ctrl+C to stop")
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
    lat, lon = 54.85 + 0.001 * math.sin(t / 10), -1.83 + 0.0017 * math.cos(t / 10)
    climb = 80 / 15 * math.cos(t / 15)         # m/s
    volts, amps, mah = 12.4 - t / 600, 14.0, t * 14000 / 3600
    if a.protocol == "nmea":
        hhmmss = time.strftime("%H%M%S", time.gmtime())
        frac = int((time.time() % 1) * 100)
        nmea(f"GNGGA,{hhmmss}.{frac:02d},{coord(lat,2)},N,{coord(lon,3)},W,1,12,0.8,{alt + 200:.1f},M,48.0,M,,")
        nmea(f"GNRMC,{hhmmss}.{frac:02d},A,{coord(lat,2)},N,{coord(lon,3)},W,{gnd * 1.94384:.2f},{yaw:.1f},021226,,,A")
        nmea(f"GNVTG,{yaw:.1f},T,,M,{gnd * 1.94384:.2f},N,{gnd * 3.6:.2f},K,A")
    elif a.protocol == "crsf":
        rad = lambda d: int(math.radians((d + 180) % 360 - 180) * 10000)
        crsf(0x1E, struct.pack(">hhh", rad(pitch), rad(roll), rad(yaw)))
        crsf(0x02, struct.pack(">iiHHHB", int(lat * 1e7), int(lon * 1e7), int(gnd * 36),
                               int(yaw * 100), int(alt + 200 + 1000), 12))
        crsf(0x09, struct.pack(">Hh", int(10000 + alt * 10), int(climb * 100)))
        crsf(0x0A, struct.pack(">H", int(air * 36)))
        crsf(0x08, struct.pack(">HH", int(volts * 10), int(amps * 10)) + int(mah).to_bytes(3, "big") + bytes([70]))
        crsf(0x14, bytes([60, 60, 98, 8, 0, 2, 3, 65, 95, 7]))
        crsf(0x21, b"ANGL\0")
    elif a.protocol == "ltm":
        ltm("A", struct.pack("<hhh", int(pitch), int(roll), int(yaw)))
        ltm("G", struct.pack("<iiBiB", int(lat * 1e7), int(lon * 1e7), int(gnd), int(alt * 100), (12 << 2) | 3))
        ltm("S", struct.pack("<HHBBB", int(volts * 1000), int(mah), 220, int(air), (17 << 2) | 1))
    elif a.protocol == "sport":
        knots = 1.94384
        sport(0x0100, int(alt * 100))
        sport(0x0110, int(climb * 100))
        sport(0x0210, int(volts * 100))
        sport(0x0200, int(amps * 10))
        sport(0x0600, 70)
        sport(0x0830, int(gnd * knots * 1000))
        sport(0x0840, int(yaw * 100))
        sport(0x0A00, int(air * knots * 10))
        sport(0x0800, int(abs(lat) * 600000) | (0x40000000 if lat < 0 else 0))
        sport(0x0800, int(abs(lon) * 600000) | 0x80000000 | (0x40000000 if lon < 0 else 0))
        sport(0x0820, int((alt + 200) * 100))
        sport(0xF101, 80)
    if a.protocol != "mavlink":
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
