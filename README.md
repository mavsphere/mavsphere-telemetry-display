# ESP32-C3 round flight instrument

One firmware for the ESP32-2424S012 (ESP32-C3, 1.28" 240x240 GC9A01). It shows
an artificial horizon, airspeed, ground speed or altitude from MAVLink received
over an LR868-F telemetry radio.

**Tap the screen** (touch version) **or press BOOT** to change instrument. The
choice is saved, so each unit restarts on its own instrument. Don't hold BOOT
while powering up: that enters download mode.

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
sent. Nothing here requests them.

## Sharing telemetry over Wi-Fi

Copy `include/wifi_credentials.h.example` to `include/wifi_credentials.h` and
edit it (it is git-ignored). Every unit must use the same values. Without that
file the three Wi-Fi builds fail with "wifi_credentials.h: No such file";
plain `pio run` builds only `instrument`, so it is not needed for that.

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

- `src/main.cpp` - screens, switching, saved choice
- `src/relay.*`, `src/wifi_source.*`, `src/gateway_main.cpp` - Wi-Fi relay, receiver and screenless gateway
- `src/input.*` - touch and BOOT button
- `src/mavlink_link.*` - MAVLink parsing and stale-data detection
- `src/horizon_ui.*`, `src/gauge_ui.*` - drawing
- `src/instrument_configs.h` - dial ranges (placeholders: tune to your aircraft)

## Not yet verified on hardware

- Pin numbers come from published pinouts for this board, not from your unit.
- If red and blue are swapped, add `-D TFT_RGB_ORDER=TFT_BGR` (or `TFT_RGB`).
- Bench-test roll and pitch direction by tilting the airframe.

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
2. Tap or press BOOT through all four, power-cycle, check the choice is kept.
3. Connect the radio and power the air side: "NO LINK" clears and values move.
4. Tilt the airframe and check the horizon before flying.
