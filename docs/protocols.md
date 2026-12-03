# Telemetry protocols

| Protocol | Typical source | Horizon | Airspeed | Armed / mode | Battery | Radio signal |
|---|---|:--:|:--:|:--:|:--:|:--:|
| MAVLink | ArduPilot, PX4 | yes | yes | yes | yes | yes (RADIO_STATUS) |
| NMEA | a bare GPS ([gps-only.md](gps-only.md)) | no | no | no | no | no |
| CRSF | Crossfire, ExpressLRS | yes | if sent | from the mode name | yes | yes |
| LTM | iNav and others | yes | if fitted | yes | volts and mAh | yes |
| FrSky S.Port | FrSky receivers | no | if fitted | no | yes | yes (RSSI) |

**Only MAVLink has been used on real hardware with this display. NMEA, CRSF, LTM
and S.Port have been tested only against generated data on a PC.** Compare every value with your transmitter before relying on it.

## Choosing

**Protocol** in the menu or web page defaults to **Auto**:

- MAVLink and NMEA have strong checksums and are believed at once.
- CRSF, LTM and S.Port have 8-bit checks, so one must deliver three good frames within 3 s before it is believed, and they are ignored while MAVLink or NMEA is arriving.
- Picking a protocol makes the display listen to that one only. **S.Port must be picked**, see below.

## Wiring and speed

Connect the source's serial output to the display's radio RX pin and set
**Radio baud rate** to match.

| Protocol | Baud | Notes |
|---|---|---|
| CRSF | usually 420000 from a receiver or flight controller; some outputs use other speeds | A direct wire. An LR868-F serial port tops out at 115200, so it can't carry a 420000 stream |
| LTM | often 2400 to 19200 | Set the same speed on the flight controller's LTM port |
| S.Port | 57600 | Choosing FrSky S.Port inverts the display's serial signal. Connect S.Port to RX only and leave TX unconnected. 3.3 V logic only, see [hardware.md](hardware.md) |

## Things to check

- **CRSF attitude signs** vary between firmwares. Betaflight's pitch in particular may be reversed. Tilt the airframe and look before flying.
- **CRSF armed state** is a guess from the flight mode text: a trailing `*`, or `OK`, `WAIT` or `!ERR`, means disarmed.
- **CRSF GPS** carries no fix type: five or more satellites counts as a fix.
- **S.Port** has no attitude, armed state or satellite count, and individual cell voltages are not decoded. Flight time counts time spent moving. The display only listens: it relies on the receiver polling the sensors.
- Without an armed state, flight time is shown as **MOVING**.

## Trying it without a receiver

```sh
python3 tools/telemetry_sim.py --protocol crsf --target 192.168.4.255
python3 tools/telemetry_sim.py --protocol ltm --serial /dev/ttyUSB0 --baud 19200
```

`--protocol` is `mavlink`, `nmea`, `crsf`, `ltm` or `sport`. S.Port over a serial
adapter needs the adapter's TX inverted; over Wi-Fi it needs nothing.
