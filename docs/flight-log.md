# Flight log and replay

A unit can record what it receives to its own flash memory, so a problem at the
field can be looked at afterwards, or played back into a display at home. No SD
card or extra hardware. **Off by default.**

## Turning it on

**System > Flight log** on the unit (or the same setting on the relay's web page):

| Choice | Records |
|---|---|
| **Off** | nothing |
| **Flights** | while armed. Without a way to tell (bare GPS, S.Port), while moving: over 3 m/s ground speed or 5 m/s airspeed |
| **Always** | whenever the link is up, for bench testing |

| Round | T-Display |
|:--:|:--:|
| ![](images/round-flight-log.png) | ![](images/tdisplay-flight-log.png) |

Two samples a second: mode, armed, airspeed, ground speed, height, climb,
attitude, heading, position, battery, GPS and link quality. There is room for
about **27 minutes**; after that the oldest part is overwritten.

A flight ends 5 s after disarming (30 s after stopping, if arming is unknown). A
lost link is recorded as such and stays in the same flight for up to a minute.
There is no clock on board: times are seconds since the unit was powered.

## Getting it off the unit

- **Relay builds:** join its Wi-Fi, open the web page and press **Download flight log (CSV)**, or go to `http://mavsphere.local/log.csv`. Anyone who can open the page can download it, and it includes positions; set a Wi-Fi password if that matters.
- **Any screen build, over USB:** run `pio device monitor -b 115200`, type `log` and press Enter (what you type may not be shown). Save everything from `[log] begin` to `[log] end`. Disarm first: the display pauses while it prints.

To save straight to a file:

```sh
pio device monitor -b 115200 | tee flight-log.csv
```

The CSV opens in any spreadsheet. An empty cell means the value wasn't arriving.

## Erasing

**System > Erase flight log**, pressed twice. Not while armed.

## Replaying in the simulator

[`tools/telemetry_sim.py`](../tools/telemetry_sim.py) sends a recorded flight
back out as MAVLink, over Wi-Fi to a receiver unit or over a serial adapter to a
unit's radio pins:

```sh
pip install pymavlink
python3 tools/telemetry_sim.py --replay flight-log.csv --list
python3 tools/telemetry_sim.py --replay flight-log.csv --target 192.168.4.1
python3 tools/telemetry_sim.py --replay flight-log.csv --flight 3 --speed 4 --serial COM5
```

Link dropouts are replayed as silence. This reproduces what the display
**understood**, not the bytes the radio delivered, whatever protocol they came
in, and mode names other than ArduPlane's come back as MANUAL.
