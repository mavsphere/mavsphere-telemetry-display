#!/usr/bin/env python3
"""Configure a u-blox M10 GPS for the display's raw GPS mode.

Sets the UART baud rate and navigation rate, turns on only the sentences the
display reads (GGA, RMC, VTG) and saves the result. Connect the module to the
computer through a 3.3 V USB-serial adapter (module TX -> adapter RX, module
RX -> adapter TX).

  pip install pyserial
  python3 tools/m10_setup.py COM5                      # 57600 baud, 5 Hz
  python3 tools/m10_setup.py /dev/ttyUSB0 --rate 10 --no-vtg
  python3 tools/m10_setup.py --dry-run                 # just print the bytes

"Save" goes to battery-backed RAM and, if the module has one, flash. Many small
M10 boards have no flash: they keep the settings only while their backup
battery or supercapacitor holds. The script says which happened.
"""
import argparse, struct, sys, time

# Configuration keys, from the u-blox M10 SPG 5.10 interface description.
UART1_BAUDRATE = 0x40520001  # U4
RATE_MEAS = 0x30210001       # U2, milliseconds
MSGOUT = {                   # U1, output every Nth navigation solution on UART1
    "GGA": 0x209100BB, "GLL": 0x209100CA, "GSA": 0x209100C0,
    "GSV": 0x209100C5, "RMC": 0x209100AC, "VTG": 0x209100B1,
}
RAM, BBR, FLASH = 1, 2, 4
BAUDS = (9600, 38400, 57600, 115200, 19200)


def ubx(cls, mid, payload):
    body = bytes([cls, mid]) + struct.pack("<H", len(payload)) + payload
    a = b = 0
    for x in body:
        a = (a + x) & 0xFF
        b = (b + a) & 0xFF
    return b"\xb5\x62" + body + bytes([a, b])


def valset(layers, items):
    """UBX-CFG-VALSET. The size of each value is encoded in its key."""
    payload = bytes([0, layers, 0, 0])
    for key, value in items:
        size = {1: 1, 2: 1, 3: 2, 4: 4}[(key >> 28) & 7]
        payload += struct.pack("<I", key) + value.to_bytes(size, "little")
    return ubx(0x06, 0x8A, payload)


def settings(rate_hz, vtg):
    items = [(RATE_MEAS, int(round(1000 / rate_hz)))]
    for name, key in MSGOUT.items():
        items.append((key, 1 if name in ("GGA", "RMC") or (name == "VTG" and vtg) else 0))
    return items


def listen(port, seconds):
    end, data = time.time() + seconds, b""
    while time.time() < end:
        data += port.read(512)
    return data


def find_baud(port):
    for baud in BAUDS:
        port.baudrate = baud
        port.reset_input_buffer()
        data = listen(port, 1.5)
        if b"$G" in data or b"\xb5\x62" in data:
            return baud
    return None


def acked(port, message):
    port.reset_input_buffer()
    port.write(message)
    port.flush()
    reply = listen(port, 1.0)
    if b"\xb5\x62\x05\x01\x02\x00\x06\x8a" in reply:
        return True
    return False


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("port", nargs="?", help="serial port, e.g. COM5 or /dev/ttyUSB0")
    ap.add_argument("--baud", type=int, default=57600, help="new module baud rate (default 57600)")
    ap.add_argument("--rate", type=float, default=5, help="fixes per second (default 5)")
    ap.add_argument("--no-vtg", action="store_true", help="drop VTG (RMC already carries speed)")
    ap.add_argument("--dry-run", action="store_true", help="print the messages without a module")
    a = ap.parse_args()
    if not 1 <= a.rate <= 10:
        ap.error("--rate must be between 1 and 10")

    items = settings(a.rate, not a.no_vtg)
    per_fix = 75 + 72 + (0 if a.no_vtg else 42)  # typical sentence lengths, bytes
    need = per_fix * a.rate
    print(f"About {need:.0f} bytes/s; {a.baud} baud carries {a.baud / 10:.0f} bytes/s.")
    if need > a.baud / 10 * 0.8:
        sys.exit("That does not fit. Use a higher --baud, a lower --rate or --no-vtg.")

    if a.dry_run:
        print("messages (RAM + battery-backed RAM):", valset(RAM | BBR, items).hex(" "))
        print("baud rate:", valset(RAM | BBR, [(UART1_BAUDRATE, a.baud)]).hex(" "))
        return
    if not a.port:
        ap.error("give a serial port, or --dry-run")

    import serial
    port = serial.Serial(a.port, 9600, timeout=0.1)
    current = find_baud(port)
    if not current:
        sys.exit("No output from the module at any usual baud rate. Check wiring and power.")
    print(f"Module found at {current} baud.")

    # Change the speed first, so the faster output has room.
    port.write(valset(RAM | BBR, [(UART1_BAUDRATE, a.baud)]))
    port.flush()
    time.sleep(0.5)
    port.baudrate = a.baud
    if not acked(port, valset(RAM | BBR, items)):
        sys.exit("The module did not accept the settings. Is it really an M9 or M10?")
    print("Settings applied and kept in battery-backed RAM.")

    if acked(port, valset(FLASH, items + [(UART1_BAUDRATE, a.baud)])):
        print("Saved to flash as well.")
    else:
        print("No flash on this module: settings last only while its backup supply holds.")

    port.reset_input_buffer()
    data = listen(port, 3.0)
    for name in ("GGA", "RMC", "VTG", "GSV"):
        n = data.count(name.encode() + b",")
        print(f"  {name}: {n / 3.0:.1f} per second")


if __name__ == "__main__":
    main()
