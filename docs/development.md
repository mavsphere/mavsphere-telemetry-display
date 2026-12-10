# Development

## Code layout

- `src/main.cpp` - screens, switching, menu, saved choice
- `src/settings.*`, `src/config_ui.*` - saved settings, units, on-device menu
- `src/alerts.*`, `src/leds.*`, `src/backlight.*` - alert logic, LED strip, screen brightness
- `src/status_ui.*`, `src/modes.*` - status page, flight mode names
- `src/telemetry.h`, `src/telemetry_store.*` - protocol-independent vehicle state, source priority, staleness, derived values
- `src/telemetry_link.*` - reads the UART, picks the protocol
- `src/parsers.h`, `src/parser_*.cpp` - one decoder each for MAVLink, NMEA, CRSF, LTM and S.Port
- `src/nmea.*` - NMEA 0183 parser (GGA, RMC, VTG) with checksum check
- `src/horizon_ui.*`, `src/gauge_ui.*`, `src/pages_ui.*` - drawing (LVGL)
- `src/instrument_configs.h`, `src/ranges.*` - what each dial shows, and its ranges
- `src/buzzer.*` - buzzer / vibration patterns
- `src/stream_request.*` - when to ask the flight controller for a missing message (the frame is built in `parser_mavlink.cpp`)
- `src/lost.*`, `src/find_ui.*` - last-seen position, find and map pages
- `src/flight_log.*` - flight recorder in the spare flash partition, and its CSV export ([flight-log.md](flight-log.md))
- `src/espnow_*` - ESP-NOW packet format and receiver
- `src/display_config.h` - screen size per display
- `src/input.*`, `src/touch_tracker.h`, `src/touch_layout.h` - buttons and the touch panel. `TouchTracker` turns finger samples into taps, holds and swipes (no hardware in it, so the host tests run it directly); `touch_layout.h` has the menu's button rectangles, shared by the drawing and the hit test
- `src/relay.*`, `src/wifi_source.*`, `src/wifi_config.h`, `src/gateway_main.cpp` - Wi-Fi relay, receiver, name, screenless gateway
- `src/webui.*`, `src/state_json.*`, `src/web_page.h` - web page and its JSON on the relay unit
- `src/update_mode.*`, `src/update_page.h`, `src/ota_image.*`, `src/fw_id.h` - update over Wi-Fi ([updating.md](updating.md)). A new build environment needs a matching id in `fw_id.h`, or CI rejects it
- `test/host/` - PC test harness and screenshot generator
- `tools/telemetry_sim.py` - fake telemetry (any supported protocol) over UDP or a serial port
- `tools/m10_setup.py` - configures a u-blox M10 GPS
- `tools/package_firmware.py`, `.github/workflows/firmware.yml` - CI builds, releases and the browser flasher ([releases.md](releases.md))

## Adding a protocol

Subclass `TelemetryParser` (`feed()` returns true on a checksum-valid frame,
`apply()` writes it into the store using the setters and a priority), add it to
`TelemetrySourceId`, `sourceName()` and the list in `TelemetryLink::feedByte`.
UI code only reads `TelemetrySnapshot`.

## Things to know

- Radio data is untrusted: `TelemetryStore` is where NaN and absurd values are refused, so give new values a bound there.
- Both firmware and host builds compile with warnings on (`-Wall`); the host check treats them as errors.
- Arduino-ESP32 core 2.0.x (PlatformIO `espressif32` 6.x), GCC 8: the default is `-std=gnu++11`, so no aggregate initialisation of structs with default member initialisers.
- On the original ESP32, static RAM is about 124 KB: large buffers (the horizon canvas, LVGL's memory) are allocated from the heap.
- The ESP32 SDK defines a `STATUS` type, which is why the status page enum is called `STATUS_PAGE`.
- The web server runs in its own FreeRTOS task and only touches mutex-guarded copies of the data.
- Settings live in NVS (`Preferences`, namespace `instrument`).

## Touch panel orientation

The round board's CST816D reports raw X and Y, and a panel mounted differently
can swap or mirror them. Swipes would then go the wrong way. Add to the
environment's `build_flags` in `platformio.ini` (try one at a time):

```
-D TOUCH_FLIP_X=1
-D TOUCH_FLIP_Y=1
-D TOUCH_SWAP_XY=1
-D TOUCH_DEBUG=1      ; prints "[touch] x= y=" for every sample on the USB serial port
```

With `TOUCH_DEBUG`, touch the top, bottom, left and right edges: X should run
0 to 239 left to right, and Y 0 to 239 top to bottom. The menu's buttons are
hit-tested at those screen positions.

## Simulator

`python3 tools/telemetry_sim.py --target <relay or receiver IP> [--protocol P] [--rate HZ] [--dropout N]`
sends a flight loop (banking, climbing, speeding up) so you can develop the
display without an aircraft. See [wifi-relay.md](wifi-relay.md).

## Screenshots

The images in `docs/images` are produced by running the real UI code and web
page on a PC with a framebuffer stub and simulated telemetry. Regenerate them
with `test/host/run.sh tdisplay_relay round_relay` then
`python3 test/host/screenshots.py` (see `test/host/README.md`).

## Tests

`test/host/run.sh` builds and runs the firmware logic on a PC (parsers,
settings, alerts, menu, LEDs, buzzer, web routes, ESP-NOW, GPS-only mode) for
five build variants, includes a `-std=gnu++11` syntax check, and a GitHub Actions workflow runs it on every push. It does not
replace testing on the boards.

## Fuzzing

`test/host/fuzz.sh [rounds] [seed ...]` throws random, damaged and
correctly-checksummed-but-senseless frames at the five parsers, the ESP-NOW
filter, the update file check, the web page's settings and the flight log's
reader, under AddressSanitizer and UndefinedBehaviorSanitizer. It stops on a bad
memory access or impossible conversion, and fails if a value outside sensible
bounds gets through. CI runs it on every push. A failure prints its seed; the
same seed and rounds reproduce it.

## Round board: TFT_eSPI patch (ESP32-C3)

TFT_eSPI 2.5.x uses `SPI_PORT = SPI2_HOST` (1) on the ESP32-C3, but the Arduino-ESP32 2.0.x
headers only know SPI port 2 (`REG_SPI_BASE(i)` is 0 for any other value). The first display write
then stores to address `0x10`: a `Store access fault` inside `tft.init()`, a boot loop and a black
screen. `tools/patch_tft_espi.py` runs before the build (round-board envs only) and changes that one
line in the downloaded library copy to `2`. It does nothing if the line is not there. Do **not**
add `USE_HSPI_PORT` for the C3: the core has no second user SPI bus, so the TFT would get no bus.
