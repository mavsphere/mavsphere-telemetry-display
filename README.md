# ESP32-C3 Round Instrument Cluster

One firmware source tree covering a set of round 1.28" 240x240 ESP32-C3
LVGL displays — an artificial horizon plus separate airspeed / ground
speed / altitude dials — all fed by the same LR868-F ground radio telemetry
link. Which instrument a given board runs is chosen at **build time**, not
at runtime: flash each physical board with its own PlatformIO environment.

## Building

```
pio run -e horizon         # artificial horizon board
pio run -e airspeed        # airspeed dial board
pio run -e groundspeed     # ground speed dial board
pio run -e altitude        # altitude dial board
```

Then `pio run -e <name> -t upload` to flash that board specifically.

## What's here

- `platformio.ini` — one shared `[env]` base (LVGL, TFT_eSPI/GC9A01, the
  official MAVLink v2 C headers from `github.com/mavlink/c_library_v2`),
  extended by four `[env:*]` sections that each just add one
  `INSTRUMENT_*` build flag.
- `src/mavlink_link.h/.cpp` — **shared by every instrument.** Reads the
  UART from the LoRa radio, parses MAVLink using the official
  `mavlink_parse_char()` state machine, keeps a live telemetry snapshot.
  Field selection (`ATTITUDE`, `VFR_HUD`, `GLOBAL_POSITION_INT`) mirrors
  what `mavsphere-mav-agent` already pulls, so every board reads
  consistently with the rest of MavSphere.
- `src/horizon_ui.h/.cpp` — used only by the `horizon` build. Custom LVGL
  canvas doing a per-pixel sky/ground render, since a rotating background
  doesn't fit LVGL's needle-based widgets.
- `src/gauge_ui.h/.cpp` — used by the `airspeed`/`groundspeed`/`altitude`
  builds. One generic single-needle instrument built on LVGL's built-in
  `lv_meter` widget — the actual "don't reinvent the wheel" piece, since
  `lv_meter` already handles needle rotation, scale ticks, and arcs
  natively.
- `src/instrument_configs.h` — the only per-instrument-specific code: a
  `GaugeConfig` (title, unit, min/max range, tick spacing) and a small
  value-getter function per gauge, pulling the right field out of the
  shared telemetry snapshot. **Ranges here are placeholders** — tune to
  RoadRunner's real stall/cruise speeds and realistic altitude ceiling
  once you've flown it and know actual numbers.
- `src/main.cpp` — shared entry point. Which `#include`/object gets
  compiled in is selected by the `INSTRUMENT_*` macro set per PlatformIO
  environment.

## Things I could NOT verify and you should, before flashing

I don't have your actual board or radio in front of me, so the following
are informed assumptions, not confirmed facts:

1. **Display driver chip.** Assumed GC9A01 (the most common controller for
   this class of round display). Check the listing or the flex cable
   printing on your actual panel — if it's different, change the
   `*_DRIVER=1` line in `platformio.ini`.
2. **All GPIO pin numbers** in `platformio.ini` (TFT pins) and
   `main.cpp` (`LORA_RX_PIN`/`LORA_TX_PIN`) are placeholders. ESP32-C3
   boards vary in what they break out, and several pins (commonly
   GPIO2/8/9) are strapping pins that shouldn't be reused. Confirm your
   board's actual pinout before wiring or flashing.
3. **Roll rotation direction.** The horizon should rotate opposite the
   aircraft's bank direction (standard ADI convention). `ROLL_SIGN` in
   `horizon_ui.cpp` may need flipping — bench-test by hand-tilting the
   airframe and watching the display before trusting it in the air.
4. **This hasn't been compiled.** I don't have network access to
   PlatformIO's package index in this environment, so I couldn't do a test
   build. Run `pio run` yourself as the first step and expect to fix any
   library-version snags (LVGL/TFT_eSPI APIs shift slightly between
   versions).

## Wiring & power — answering your question directly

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

## First bring-up steps

1. Confirm pinout/driver assumptions above.
2. `pio run -e horizon` (or whichever board you're starting with) to
   build, fix any dependency version issues.
3. Flash with LoRa radio *disconnected* first — confirm the display comes
   up, horizon board shows level with "NO LINK" visible, gauge boards
   show their needle at rest with "NO LINK" in the center.
4. Connect the LoRa UART, power the FC/air-side radio, confirm "NO LINK"
   clears and numbers/needles start moving on all boards together.
5. Bench-test the horizon's roll direction by hand-tilting the airframe
   before flying.
6. Once you've got real flight numbers, revisit the placeholder ranges in
   `instrument_configs.h` and tighten them to RoadRunner's actual
   envelope — a dial that only ever uses the bottom third of its range
   isn't as easy to read at a glance as one properly scaled to your
   aircraft.
