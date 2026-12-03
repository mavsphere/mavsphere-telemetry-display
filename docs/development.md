# Development

## Code layout

- `src/main.cpp` - screens, switching, menu, saved choice
- `src/settings.*`, `src/config_ui.*` - saved settings, units, on-device menu
- `src/alerts.*`, `src/leds.*`, `src/backlight.*` - alert logic, LED strip, screen brightness
- `src/status_ui.*`, `src/modes.*` - status page, flight mode names
- `src/mavlink_link.*` - MAVLink parsing, stale-data detection, merge of MAVLink and NMEA data
- `src/nmea.*` - NMEA 0183 parser (GGA, RMC, VTG) with checksum check
- `src/horizon_ui.*`, `src/gauge_ui.*` - drawing (LVGL)
- `src/instrument_configs.h` - dial ranges and what each dial shows
- `src/display_config.h` - screen size per display
- `src/input.*` - touch and buttons: tap or press, and hold
- `src/relay.*`, `src/wifi_source.*`, `src/wifi_config.h`, `src/gateway_main.cpp` - Wi-Fi relay, receiver, name, screenless gateway
- `src/webui.*`, `src/state_json.*`, `src/web_page.h` - web page and its JSON on the relay unit
- `test/host/` - PC test harness and screenshot generator
- `tools/telemetry_sim.py` - fake MAVLink or NMEA over UDP or a serial port

## Things to know

- Arduino-ESP32 core 2.0.x (PlatformIO `espressif32` 6.x), GCC 8: the default is `-std=gnu++11`, so no aggregate initialisation of structs with default member initialisers.
- On the original ESP32, static RAM is about 124 KB: large buffers (the horizon canvas, LVGL's memory) are allocated from the heap.
- The ESP32 SDK defines a `STATUS` type, which is why the status page enum is called `STATUS_PAGE`.
- The web server runs in its own FreeRTOS task and only touches mutex-guarded copies of the data.
- Settings live in NVS (`Preferences`, namespace `instrument`).

## Simulator

`python3 tools/telemetry_sim.py --target <relay or receiver IP> [--nmea] [--dropout N]`
sends a flight loop (banking, climbing, speeding up) so you can develop the
display without an aircraft. See [wifi-relay.md](wifi-relay.md).

## Screenshots

The images in `docs/images` are produced by running the real UI code and web
page on a PC with a framebuffer stub and simulated telemetry. Regenerate them
with `test/host/run.sh tdisplay_relay round_relay` then
`python3 test/host/screenshots.py` (see `test/host/README.md`).

## Tests

`test/host/run.sh` builds and runs the firmware logic on a PC (parsers,
settings, alerts, menu, LEDs, web routes, GPS-only mode) for four build
variants, and a GitHub Actions workflow runs it on every push. It does not
replace testing on the boards.
