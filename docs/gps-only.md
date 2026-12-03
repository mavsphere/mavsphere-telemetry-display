# Raw GPS from a bare module (no flight controller)

The unit understands plain NMEA text (GGA, RMC, VTG), so an aircraft with no
autopilot can send a GPS module's serial output (for example a u-blox M10)
straight through the telemetry radio. MAVLink and NMEA are decoded at the same
time, so nothing needs switching: whatever arrives is used. If both arrive,
MAVLink takes priority for speed and altitude.

![Round display, GPS only](images/round-gps-only.png)

## What you get

**Ground speed**, **altitude above the start point**, climb rate, satellites,
and distance and bearing to the start point. The airspeed dial and horizon have
no data (the round display's left number shows ground speed, labelled GS), and
the status page reads GPS ONLY. There is no mode, armed state, battery or radio
quality, because a GPS module doesn't know them.

## Setup

1. Wire the GPS module's TX to the air radio's serial RX (and share power and ground).
2. Make the module's baud rate match the air radio's serial port. An M10 usually defaults to 9600 or 38400. Either change the module (u-center, saved to flash) or the radio's serial speed. Check your radio's manual on whether each end's serial speed is independent.
3. Set **Radio baud rate** on the display (menu or web page) to the ground radio's serial speed. Choices: 9600, 19200, 38400, 57600, 115200.

## Notes

- Altitude is measured from where the first fix was. Hold to **Reset max values** (or the web Reset button) on the ground to zero the altitude and move the start point to the current position.
- GPS altitude is a few metres noisy, and the module sends once a second, so speed and altitude update at 1 Hz.
- Try it without hardware: `python3 tools/telemetry_sim.py --nmea` (add `--serial /dev/ttyUSB0 --baud 57600` to feed the radio pins through a USB-serial adapter).
