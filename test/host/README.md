# Host tests

Runs the real firmware code (screens, protocol decoding, settings,
alerts, LED patterns, web page and its JSON) on a PC, with stubs standing in for
the ESP32 and Arduino parts. LVGL is compiled for real and draws into a
framebuffer, so the screens can be checked pixel for pixel.

```sh
test/host/run.sh                    # all variants (T-Display, round, ESP32-2432S032)
test/host/run.sh tdisplay_relay     # just one
test/host/fuzz.sh                   # fuzz the parsers (see docs/development.md)
```

First run clones LVGL 8.3.11 and the MAVLink C library into `.deps/` and
compiles LVGL (about 40 s). Needs `g++`, `gcc` and `git`.

What it covers: MAVLink, NMEA (at 1, 5 and 10 Hz), CRSF, LTM and S.Port
parsing, protocol detection, dial ranges, ESP-NOW packets, the lost-aircraft tracker, home distance and flight time,
settings and saving, alert hysteresis, the settings menu driven with simulated
button presses, LED strip output, screen brightness, the web routes and
JSON, the Wi-Fi password and settings lock, stream requests, update mode and which files it accepts, the flight log, and GPS-only operation. It also saves screen captures (`.ppm`) and the
state JSON into `build/<variant>/`.

Each variant also gets a `g++ -std=gnu++11 -fsyntax-only` pass, since the ESP32
core builds with it. That is against the stubs, not the real ESP32 headers.

## Regenerating the documentation images

```sh
pip install pillow numpy
test/host/run.sh tdisplay_relay round_relay
python3 test/host/screenshots.py       # writes docs/images (web page images need Chrome)
```

## Notes

- The stubs in `stub/` are minimal and only implement what the firmware calls. They do not model timing or hardware faults, so this does not replace a test on the real boards.
- When you add a function the firmware calls from a new Arduino or ESP32 API, add it to the stubs.
