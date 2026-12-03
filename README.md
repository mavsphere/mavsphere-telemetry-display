# MavSphere Telemetry Display

Small ESP32 flight instruments for RC aircraft, rovers and boats. They take
MAVLink from a telemetry radio (or raw NMEA from a plain GPS module) and show an
artificial horizon, airspeed, ground speed, altitude and a status page on a
tiny round or rectangular screen you can wear, clip to a transmitter or
stick on a goggle strap. A unit can also relay what it hears over Wi-Fi, so a
laptop with Mission Planner, a phone browser, or more displays can join.

Part of the [MavSphere](https://github.com/mavsphere) project.

![Round display: horizon, airspeed, altitude and status](docs/images/round-overview.png)

## What it does

- **Instruments:** artificial horizon, airspeed, ground speed, altitude (height above the arm point) and a status page. Each dial remembers its maximum.
- **Units:** m/s, mph, km/h or knots; metres or feet. Changed on the unit.
- **Alerts:** overspeed, altitude ceiling and low battery turn the number red and flash an optional WS2812 LED strip. A lost link is flagged too.
- **Status page:** flight mode, armed state, battery, GPS fix and satellites, radio signal, climb rate, distance and bearing to home, flight time.
- **Settings menu on the unit** (hold a button for 3 s): units, alert limits, LED and screen brightness, radio baud rate, Wi-Fi info.
- **Wi-Fi relay:** one unit with the radio becomes an access point and re-broadcasts the telemetry. Other displays, Mission Planner or QGroundControl listen on UDP 14550.
- **Phone web page:** the relay serves a live dashboard and settings form at `http://192.168.4.1/`.
- **Raw GPS mode:** no flight controller? Send a u-blox (or any NMEA) GPS module's output over the same radio and get ground speed, altitude and distance to the start point.

Both MAVLink and NMEA are detected automatically. Nothing to switch.

## Screenshots

Round 240x240 display (ESP32-2424S012):

| Horizon | Airspeed | Altitude | Overspeed alert | Settings |
|:--:|:--:|:--:|:--:|:--:|
| ![](docs/images/round-horizon.png) | ![](docs/images/round-airspeed.png) | ![](docs/images/round-altitude.png) | ![](docs/images/round-overspeed-alert.png) | ![](docs/images/round-settings.png) |

LilyGo T-Display 240x135:

![T-Display pages](docs/images/tdisplay-overview.png)

Phone web page (served by the relay unit):

| Flying with a flight controller | GPS-only aircraft |
|:--:|:--:|
| <img src="docs/images/web-flight-top.png" width="320"> | <img src="docs/images/web-gps-top.png" width="320"> |

GPS-only view on the round display (airspeed has no data, ground speed and altitude work, status reads GPS ONLY):

![Round display, GPS only](docs/images/round-gps-only.png)

*The screenshots are rendered by the real firmware UI code on a PC with simulated telemetry, so they match what the hardware draws.*

## Hardware

| Display | Chip | Notes |
|---|---|---|
| ESP32-2424S012 | ESP32-C3, 1.28" round 240x240, touch | Radio on the P1 header (GPIO20 RX, GPIO21 TX) |
| LilyGo T-Display (original) | ESP32, 1.14" 240x135, two buttons | Radio on GPIO25 RX, GPIO26 TX. LED strip on GPIO27. Not the S3 version |

Radio: an LR868-F LoRa radio pair (air unit on the aircraft, ground unit on the
display). Any serial MAVLink radio that gives you 3.3 V logic should work.
Wiring, power and level-shifting notes are in [docs/hardware.md](docs/hardware.md).

## Quick start

You need [PlatformIO](https://platformio.org/) (VS Code extension or CLI).

```sh
git clone https://github.com/mavsphere/mavsphere-telemetry-display
cd mavsphere-telemetry-display

# Round display, radio only:
pio run -e instrument -t upload

# T-Display that also relays Wi-Fi and serves the web page:
pio run -e tdisplay_relay -t upload
```

Environments (pick the one for your board and role):

| Build | Display | Use |
|---|---|---|
| `instrument` | round | Wired to the radio only |
| `instrument_relay` | round | Wired to the radio, plus Wi-Fi access point and web page |
| `instrument_wifi` | round | No radio: joins the relay's Wi-Fi and receives |
| `tdisplay` | T-Display | Wired to the radio only |
| `tdisplay_relay` | T-Display | Wired to the radio, plus Wi-Fi access point and web page |
| `tdisplay_wifi` | T-Display | No radio: joins the relay's Wi-Fi and receives |
| `gateway` | none | Screenless relay on a plain ESP32 |

Careful: the build must match the chip. The round board is an ESP32-C3 and the
T-Display is an original ESP32, and flashing the wrong one will not run. VS Code's
Upload button uses the default environment (`instrument`), so choose the
environment in the PlatformIO toolbar first.

Then on the flight controller, send the telemetry streams the display needs
(ATTITUDE, VFR_HUD, GLOBAL_POSITION_INT, and for the status page and battery
alert SYS_STATUS and GPS_RAW_INT: set `SRx_EXT_STAT`). Details in [docs/usage.md](docs/usage.md).

## Documentation

- [Using it: controls, menu, alerts, status page](docs/usage.md)
- [Hardware: wiring, power, multiple displays](docs/hardware.md)
- [Wi-Fi relay, web page and receivers](docs/wifi-relay.md)
- [Raw GPS without a flight controller](docs/gps-only.md)
- [Ideas and roadmap](docs/ideas.md)
- [Development: code layout, simulator, host tests](docs/development.md)

## Status

Tested on real hardware: both displays, the LR868-F radio link, the Wi-Fi relay
and a T-Display relay build. The settings menu, LED strip, status page, web
page and the GPS-only mode were verified in a PC build with simulated data;
if you hit something on real hardware, please open an issue.

## Contributing

Issues and pull requests are welcome, see [CONTRIBUTING.md](CONTRIBUTING.md).

## License

[MIT](LICENSE). Built on [LVGL](https://lvgl.io/) (MIT), [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI),
the [MAVLink C library](https://github.com/mavlink/c_library_v2) (MIT) and the
[Adafruit NeoPixel library](https://github.com/adafruit/Adafruit_NeoPixel) (LGPL).
