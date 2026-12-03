# Using the instruments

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

## Settings menu

Speed units (m/s, mph, km/h, knots), altitude units (m, ft), overspeed alert,
altitude alert, low-battery alert, LED strip brightness, screen brightness,
radio baud rate, reset max values, Wi-Fi and system info (access point name,
address, firmware, link status), and save and exit. Settings are kept through
power cycles. Relay builds can change the same settings from the web page.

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
draw about 0.5 A, so the brightest level is for daylight.

## Status page

Shows flight mode and armed state, battery volts and percent, GPS fix and
satellites, radio signal (from the radio's own link-quality message), climb
rate, distance and bearing to home, and time since arming. Home is where the
aircraft armed.

## What the flight controller must send

The display only listens, it does not request anything. For ArduPilot set the
stream rates for the radio's serial port so that ATTITUDE (Extra1), VFR_HUD
(Extra2) and GLOBAL_POSITION_INT (Position) are sent. The status page and
battery alert also need SYS_STATUS and GPS_RAW_INT, which is `SRx_EXT_STAT`.
Radio signal shows `--` if your radio doesn't send RADIO_STATUS.

## Calibration notes

- Dial ranges (for example 0-80 mph) are fixed per unit and live in `src/settings.h` and `src/instrument_configs.h`. Edit them for your aircraft.
- Bench-test roll and pitch direction by tilting the airframe before flying.
- If red and blue are swapped on your screen, add `-D TFT_RGB_ORDER=TFT_BGR` (or `TFT_RGB`).
- If the T-Display picture is upside down, set `DISPLAY_ROTATION` to 3 in `src/display_config.h`.

## First bring-up

1. Flash with the radio disconnected: the instrument shows "NO LINK".
2. Tap or press through all five pages, power-cycle, check the choice is kept.
3. Connect the radio and power the air side: "NO LINK" clears and values move.
4. Tilt the airframe and check the horizon before flying.
