# MavSphere Telemetry Display

Small ESP32 flight instruments for RC aircraft, rovers and boats. They take
telemetry from a radio or receiver (MAVLink, CRSF/ELRS, LTM, FrSky S.Port, or raw
NMEA from a plain GPS module) and show an artificial horizon, airspeed, ground
speed, altitude, status, vario, flight summary and battery pages on a
tiny round or rectangular screen you can wear, clip to a transmitter or
stick on a goggle strap. A unit can also relay what it hears over Wi-Fi, so a
laptop with Mission Planner, a phone browser, or more displays can join.

Part of the [MavSphere](https://github.com/mavsphere) project.

![Round display: horizon, airspeed, altitude and status](docs/images/round-overview.png)

## The hardware

| Ground: radio and round display | Air, without a flight controller: M10 GPS and radio |
|:--:|:--:|
| <img src="docs/images/setup-ground.jpg" width="300" alt="Telemetry radio wired to the round display showing airspeed"> | <img src="docs/images/setup-air-gps.jpg" width="440" alt="M10 GPS module wired to an 868 MHz LoRa radio"> |

*Illustrations only: markings, connectors and wire colours differ from real parts. Wire from the pin tables, not from these pictures.* Wiring is in [docs/hardware.md](docs/hardware.md) and [docs/gps-only.md](docs/gps-only.md).

## What it does

- **Instruments:** artificial horizon, airspeed, ground speed, altitude (height above the arm point) and a status page. Each dial remembers its maximum.
- **Units:** m/s, mph, km/h or knots; metres or feet. Changed on the unit.
- **Dial ranges:** standard, fixed or auto-ranging.
- **Alerts:** overspeed, altitude ceiling, minimum height, low battery (percent, volts or mAh used), GPS lost, weak radio signal and lost link. Shown on screen, on an optional WS2812 LED strip and on a buzzer or vibration motor.
- **More pages:** vario with optional tones, flight summary and battery detail.
- **Find a lost aircraft:** the last position is kept and saved, shown as distance and bearing, coordinates and a QR code that opens a map.
- **Status page:** flight mode, armed state, battery, GPS fix and satellites, radio signal, climb rate, distance and bearing to home, flight time.
- **Settings menu on the unit** (hold a button for 3 s), in groups: units, dial ranges, alerts, LED and screen brightness, protocol, radio baud rate, Wi-Fi info.
- **Ask for streams (optional):** a unit wired to the radio can request the MAVLink data it needs, instead of you setting stream rates. Off by default, as it transmits.
- **Flight log (optional):** about 27 minutes of flights recorded in the unit's own flash, downloaded as CSV and replayable in the simulator.
- **Update over Wi-Fi:** screen builds take new firmware from a browser, from a page the unit serves itself.
- **Optional protection:** a Wi-Fi password and a lock on the web page's settings. Both off by default.
- **Wi-Fi relay:** one unit with the radio becomes an access point and re-broadcasts the telemetry. Other displays, Mission Planner or QGroundControl listen on UDP 14550; any number of displays can instead listen to its ESP-NOW broadcast.
- **Phone web page:** the relay serves a live dashboard and settings form at `http://mavsphere.local/` (or `192.168.4.1`), and phones are offered it on joining.
- **Raw GPS mode:** no flight controller? Send a u-blox (or any NMEA) GPS module's output over the same radio and get ground speed, altitude and distance to the start point.

The protocol is detected automatically (S.Port has to be selected). See [docs/protocols.md](docs/protocols.md).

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

Vario, flight summary, battery and the newer pages on the T-Display:

![T-Display extra pages](docs/images/tdisplay-extra-pages.png)

Finding a lost aircraft:

![Find and map pages](docs/images/round-find.png)

## Hardware

| Display | Chip | Notes |
|---|---|---|
| ESP32-2424S012 | ESP32-C3, 1.28" round 240x240, touch | Radio on the P1 header (GPIO20 RX, GPIO21 TX) |
| LilyGo T-Display (original) | ESP32, 1.14" 240x135, two buttons | Radio on GPIO25 RX, GPIO26 TX. LED strip on GPIO27. Not the S3 version |

Radio: an LR868-F LoRa radio pair (air unit on the aircraft, ground unit on the
display). Any serial MAVLink radio that gives you 3.3 V logic should work.
Wiring, power and level-shifting notes are in [docs/hardware.md](docs/hardware.md).

## Quick start

To flash a published release without installing anything, see
[docs/releases.md](docs/releases.md). To build it yourself:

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
| `instrument_espnow` | round | No radio: receives the relay's ESP-NOW broadcast |
| `tdisplay` | T-Display | Wired to the radio only |
| `tdisplay_relay` | T-Display | Wired to the radio, plus Wi-Fi access point and web page |
| `tdisplay_wifi` | T-Display | No radio: joins the relay's Wi-Fi and receives |
| `tdisplay_espnow` | T-Display | No radio: receives the relay's ESP-NOW broadcast |
| `gateway` | none | Screenless relay on a plain ESP32 |

Careful: the build must match the chip. The round board is an ESP32-C3 and the
T-Display is an original ESP32, and flashing the wrong one will not run. VS Code's
Upload button uses the default environment (`instrument`), so choose the
environment in the PlatformIO toolbar first.

Then on the flight controller, send the telemetry streams the display needs
(ATTITUDE, VFR_HUD, GLOBAL_POSITION_INT, and for the status page and battery
alert SYS_STATUS and GPS_RAW_INT: set `SRx_EXT_STAT`), or turn on **Ask for
streams** so the display requests them. Details in [docs/usage.md](docs/usage.md).

## Documentation

- [Using it: controls, menu, alerts, status page](docs/usage.md)
- [Hardware: wiring, power, multiple displays](docs/hardware.md)
- [Wi-Fi relay, web page and receivers](docs/wifi-relay.md)
- [Raw GPS without a flight controller, and M10 setup](docs/gps-only.md)
- [Protocols: MAVLink, NMEA, CRSF, LTM, S.Port](docs/protocols.md)
- [Updating over Wi-Fi](docs/updating.md)
- [Flight log and replay](docs/flight-log.md)
- [Installing releases, and publishing them](docs/releases.md)
- [Ideas and roadmap](docs/ideas.md)
- [Development: code layout, simulator, host tests](docs/development.md)

## Status

Tested on real hardware: both displays, the LR868-F radio link, the Wi-Fi relay,
a T-Display relay build and update over Wi-Fi. The settings menu, LED strip, status page, web
page and the GPS-only mode were verified in a PC build with simulated data. The
menu has since been regrouped.

**Not yet tried on hardware:** CRSF, LTM and S.Port, ESP-NOW, the captive portal
and `mavsphere.local`, the new alerts, buzzer and pages, auto-ranging, the find
and map pages, the Wi-Fi password and settings lock, the grouped menu, asking for streams, the flight log, and the M10 setup script. If you hit something on real hardware, please open an issue.

## Contributing

Issues and pull requests are welcome, see [CONTRIBUTING.md](CONTRIBUTING.md).

## License

[MIT](LICENSE). Built on [LVGL](https://lvgl.io/) (MIT), [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI),
the [MAVLink C library](https://github.com/mavlink/c_library_v2) (MIT) and the
[Adafruit NeoPixel library](https://github.com/adafruit/Adafruit_NeoPixel) (LGPL).
