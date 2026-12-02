# ESP32 flight instruments

One firmware for two displays: the ESP32-2424S012 (ESP32-C3, 1.28" round 240x240) and the
LilyGo T-Display (ESP32, 240x135). It shows
an artificial horizon, airspeed, ground speed or altitude from MAVLink received
over an LR868-F telemetry radio.

## Controls

| Press | In normal use | In the settings menu |
|---|---|---|
| Short (tap / button) | Next page | Change the value |
| Hold 1.5 s | Reset the recorded maximums | Next item (round board) |
| Hold 3 s | Open the settings menu | Save and exit (round board) |

Pages, in order: artificial horizon, airspeed, ground speed, altitude, status.
The choice is saved, so each unit restarts on its own page. Don't hold BOOT
while powering up: that enters download mode.

**T-Display** has two buttons. Either one steps through the pages. In the
menu, **A** (left, GPIO0) changes the value (hold: change it back) and **B**
(right, GPIO35) goes to the next item (hold: save and exit). Open the menu by
holding **B** for 3 seconds.

The menu has: speed units (m/s, mph, km/h, knots), altitude units (m, ft),
overspeed alert, altitude alert, low-battery alert, LED strip brightness,
screen brightness, radio baud rate, reset max values, Wi-Fi and system info (access
point name, address, firmware, link status), and save and exit. Settings
are kept through power cycles.

Airspeed, ground speed and altitude each show their highest value since
power-up (or the last reset) as `MAX` text and an amber mark on the dial. A
glitch, or blowing into the pitot tube, will record a false maximum, so reset
after pre-flight checks.

## Alerts and the LED strip

Set an overspeed speed, an altitude ceiling (above the arm point) or a
low-battery percentage in the menu (Off by default). When one trips, its number
turns red and the LED strip flashes:

| Alert | LED strip |
|---|---|
| Overspeed (airspeed) | all red, fast flash |
| Altitude above ceiling | all magenta |
| Battery below threshold | all yellow, slow flash |
| Link lost (only after it was up) | amber, alternating halves |

The T-Display builds drive a WS2812 / NeoPixel strip of 8 LEDs on GPIO27
(change `LED_PIN` and `LED_COUNT` in `platformio.ini`). 8 LEDs at full white
draw about 0.5 A, so the brightest level is for daylight. Alerts need the data
to arrive: battery needs the flight controller's `SRx_EXT_STAT` stream.

## Status page

Shows flight mode and armed state, battery volts and percent, GPS fix and
satellites, radio signal (from the radio's own link-quality message), climb
rate, distance and bearing to home, and time since arming. Home is where the
aircraft armed. Battery and GPS come from the SYS_STATUS and GPS_RAW_INT
messages, so set `SRx_EXT_STAT` on the radio's port. Radio signal shows `--` if
your radio doesn't send RADIO_STATUS.

## Web page (relay builds)

`instrument_relay` and `tdisplay_relay` also serve a web page at
`http://192.168.4.1/` on their own Wi-Fi network: live horizon, dials, status
and a settings form, in any browser. It runs in its own task so a slow browser
can't hold up the display or the radio. Anyone on the network can change
settings, and the network has no password (see below).

## Displays

| Display | Builds | Notes |
|---|---|---|
| Round 240x240 | `instrument`, `instrument_relay`, `instrument_wifi` | Large dial, number and max inside it |
| T-Display 240x135 | `tdisplay`, `tdisplay_relay`, `tdisplay_wifi` | Small dial on the left, big number and max on the right. The horizon fills the screen |

T-Display: assumes the original ESP32 T-Display (ST7789 135x240, buttons on
GPIO0 and GPIO35). The T-Display S3 needs different settings. The radio goes on
GPIO25 (RX, from radio TX) and GPIO26 (TX, to radio RX), leaving GPIO27 for the LED strip. If the picture is
upside down, set `DISPLAY_ROTATION` to 3 in `src/display_config.h`.

## Building

```
pio run                 # build
pio run -t upload       # flash over USB-C
pio device monitor      # debug output
```

## Radio connection (P1 header, 1.0 mm JST-SH)

| Board | Radio |
|---|---|
| GPIO20 (RX) | TX |
| GPIO21 (TX) | RX |
| GND | GND |

P1 also has 3V3. Check the radio's supply voltage and current before powering
it from the board.

On the flight controller, set the stream rates for the radio's port so that
ATTITUDE (Extra1), VFR_HUD (Extra2) and GLOBAL_POSITION_INT (Position) are
sent. For the status page and battery alert also set Ext Stat
(SYS_STATUS, GPS_RAW_INT). Nothing here requests them.

## Sharing telemetry over Wi-Fi

The relay's access point is **open: no password**, so there is nothing to type
on a laptop or phone, but anyone in range can join, read the telemetry and
change the unit's settings. Its name defaults to `mavsphere-telemetry`. Change
it in the settings menu or on the web page (Wi-Fi name); the access point
restarts and everyone rejoins under the new name.

The Wi-Fi *receiver* builds (`instrument_wifi`, `tdisplay_wifi`) join by name
set at build time: `mavsphere-telemetry` unless you add
`-DTELEMETRY_WIFI_SSID=\"other-name\"` to their `build_flags` (see
`src/wifi_config.h`). If you rename a relay, rebuild receivers with the same
name. The old `include/wifi_credentials.h` is no longer used; delete it.

| Build | Use |
|---|---|
| `pio run -e instrument` | Wired to the radio only |
| `pio run -e instrument_relay` | Wired to the radio, and relays it as a Wi-Fi access point |
| `pio run -e instrument_wifi` | No radio: joins the relay and receives |
| `pio run -e gateway` | Screenless relay on a plain ESP32 (radio TX -> GPIO16) |

Only one unit needs the radio. A laptop joins the same network and listens for
UDP on port 14550 to get the raw MAVLink stream. Not tested on hardware: check
that the relay unit keeps drawing smoothly, and test the Wi-Fi range.

## Code

- `src/main.cpp` - screens, switching, menu, saved choice
- `src/settings.*`, `src/config_ui.*` - saved settings, units, on-device menu
- `src/alerts.*`, `src/leds.*`, `src/backlight.*` - alert logic, LED strip, screen brightness
- `src/status_ui.*`, `src/modes.*` - status page, flight mode names
- `src/webui.*`, `src/state_json.*`, `src/web_page.h` - web page on the relay unit
- `tools/telemetry_sim.py` - fake telemetry over UDP for the Wi-Fi builds
- `src/relay.*`, `src/wifi_source.*`, `src/gateway_main.cpp` - Wi-Fi relay, receiver and screenless gateway
- `src/display_config.h` - screen size for each display
- `src/input.*` - touch and buttons: tap or press, and hold
- `src/mavlink_link.*` - MAVLink parsing and stale-data detection
- `src/horizon_ui.*`, `src/gauge_ui.*` - drawing
- `src/instrument_configs.h` - dial ranges (placeholders: tune to your aircraft)

## Not yet verified on hardware

- Pin numbers come from published pinouts for this board, not from your unit.
- If red and blue are swapped, add `-D TFT_RGB_ORDER=TFT_BGR` (or `TFT_RGB`).
- Bench-test roll and pitch direction by tilting the airframe.
- The settings menu, LED strip, status page and web page were tested on a host build, not yet on hardware.
- Dial ranges (e.g. 0-80 mph) are fixed per unit; edit `src/settings.h` to change them.

## Wiring & power

**Yes, one supply can power both the display board and the ground radio
module** — most of these boards accept 5V in (via USB or a VIN pin) and
regulate down internally, and the radio module's JST-GH connector
typically also runs at 5V. Sharing a battery/regulator between them is
fine.

**The part to get right is the UART logic level, not the power.** The
JST-GH connector on Pixhawk-style telemetry radios commonly carries the
UART TX/RX lines at whatever the radio's logic level is — check this
against your specific module's datasheet. ESP32 GPIOs are **3.3V-only
and not 5V-tolerant**: if the radio's TX line is a genuine 5V logic
output, wiring it directly into the ESP32-C3's RX pin can damage the
input. If the datasheet says 3.3V logic (many of these actually are,
even on a 5V-powered board — the 5V pin is just for power), you're fine
to wire directly. If it says 5V logic, add a simple level shifter (or at
minimum a voltage divider) on that one line before it reaches the C3.

Match three settings across the whole chain or you'll get silence, not
garbled data — MAVLink's CRC will just drop mismatched packets:
- Radio UART baud rate (module default 57600)
- `LORA_BAUD` in `main.cpp`
- The flight controller's `SERIALx_BAUD` param on whichever port the
  radio is plugged into

## Feeding telemetry to multiple boards from one radio

You only need one ground radio for all the boards. A single UART TX
output can drive several RX inputs in parallel — wire the radio's TX pin
out to all boards' RX pins simultaneously, common GND across everything.
This is generally fine electrically for short wire runs at these baud
rates; if you see garbled data on a longer run, that's the point to add a
simple buffer/repeater chip, but try direct parallel wiring first.

## First bring-up

1. Flash with the radio disconnected: the instrument shows "NO LINK".
2. Tap or press BOOT through all five pages, power-cycle, check the choice is kept.
3. Connect the radio and power the air side: "NO LINK" clears and values move.
4. Tilt the airframe and check the horizon before flying.

## Raw GPS from a bare module (no flight controller)

The unit also understands plain NMEA text (GGA, RMC, VTG), so an aircraft with
no autopilot can send a GPS module's serial output (for example a u-blox M10)
straight through the telemetry radio. MAVLink and NMEA are decoded at the same
time, so nothing needs switching.

In this mode the instruments show what a GPS knows: **ground speed**,
**altitude above the start point**, climb rate, satellites, and distance and
bearing to the start point. The airspeed dial and horizon have no data (the
round display's left number shows ground speed, labelled GS), and the status
page reads GPS ONLY. There is no mode, armed state, battery or radio quality.

- Altitude is measured from where the first fix was. Press-and-hold to **Reset
  max values** (or the web Reset button) on the ground to zero the altitude
  and move the start point to the current position.
- Wire the GPS module's TX to the sending radio's serial RX, and set the
  radio's serial speed to the module's baud (an M10 defaults to 9600 or 38400).
  Then set **Radio baud rate** in the menu to the same value (9600, 19200,
  38400, 57600 or 115200).
- GPS altitude is a few metres noisy, and the module sends once a second, so
  speed and altitude update at 1 Hz.
- To try it without hardware: `python3 tools/telemetry_sim.py --nmea`.
