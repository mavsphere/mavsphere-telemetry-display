# Using the instruments

## Controls

| Press | In normal use | In the settings menu |
|---|---|---|
| Short (tap / button) | Next page | Change the value |
| Hold 1.5 s | Reset the recorded maximums | Next item (round board) |
| Hold 3 s | Open the settings menu | Save and exit (round board) |

Pages, in order: artificial horizon, airspeed, ground speed, altitude, status,
vario, flight summary, battery. Turn **Extra pages** off to stop after status.
The choice is saved, so each unit restarts on its own page. Don't hold BOOT
while powering up: that enters download mode.

**T-Display** has two buttons. Either one steps through the pages. In the
menu, **A** (left, GPIO0) changes the value (hold: change it back) and **B**
(right, GPIO35) goes to the next item (hold: save and exit). Open the menu by
holding **B** for 3 seconds.

## Settings menu

In order: speed units (m/s, mph, km/h, knots), altitude units (m, ft), speed dial
max, altitude dial max, overspeed alert, altitude alert, min height alert, low
battery alert, low voltage alert, used mAh alert, weak signal alert, GPS lost
alert, LED strip, buzzer / vibration, vario tones, screen brightness, extra
pages, protocol ([protocols.md](protocols.md)), radio baud rate, reset max
values, Wi-Fi and system info, save and exit. Settings are kept through power
cycles. Relay builds can change the same settings from the web page.

Airspeed, ground speed and altitude each show their highest value since
power-up (or the last reset) as `MAX` text and an amber mark on the dial. A
glitch, or blowing into the pitot tube, will record a false maximum, so reset
after pre-flight checks.

## Dial ranges

**Speed dial max** and **Altitude dial max** are each one of:

- **Std** (default): 80 mph, 40 m/s, 140 km/h or 70 kt; 1000 ft or 300 m.
- **Auto**: the smallest range that fits the highest value so far with a little headroom. Resetting the maximums shrinks it again.
- **A fixed range** from the list.

![Auto-ranging dial](images/round-auto-range.png)

## Alerts, LED strip and buzzer

Apart from link lost, which is always on, they are off by default and set in the
menu or web page. When one trips, the LED strip flashes and the buzzer sounds,
and (except for link lost, already shown on every page) a red banner names it.
If several trip at once, the highest in this table wins.

| Alert | Trips when | LED strip | Buzzer |
|---|---|---|---|
| Overspeed | airspeed above the limit | red, fast | rapid beeps |
| Min height | below the height, after having climbed 20% above it | blue, fast | long, short |
| Altitude | above the ceiling | magenta | two beeps |
| Battery | below the charge %, below the voltage for 2 s, or the used mAh reached | yellow, slow | three beeps |
| GPS lost | a 3D fix is lost | cyan | one long beep |
| Weak signal | radio quality below the % | white | short blip |
| Link lost | nothing heard, after the link was up | amber, alternating halves | two long beeps |

Heights are above the arm or start point. Min height stays quiet while disarmed,
where the source says so; with a bare GPS or S.Port it arms itself once you have
climbed. Test the voltage and mAh alerts on the ground before trusting them, and
don't treat any of this as a replacement for a transmitter's own alarms.

![Minimum height alert](images/round-min-height-alert.png)

The T-Display builds drive a WS2812 / NeoPixel strip of 8 LEDs on GPIO27
(change `LED_PIN` and `LED_COUNT` in `platformio.ini`). 8 LEDs at full white
draw about 0.5 A, so the brightest level is for daylight. For the buzzer see
[hardware.md](hardware.md).

## Extra pages

| Vario | Flight summary | Battery |
|:--:|:--:|:--:|
| ![](images/round-vario.png) | ![](images/round-summary.png) | ![](images/round-battery.png) |

- **Vario:** climb rate on a tape of plus or minus 5 m/s, with height. Turn **Vario tones** on for beeps that quicken with climb (from 0.3 m/s) and a steady tone when sinking at 2 m/s or more.
- **Flight summary:** time, maximum airspeed, ground speed and height, distance travelled, farthest from home, best climb and sink. Reset max values starts it again.
- **Battery:** volts, charge, current, capacity used, lowest voltage, and cell count, weakest cell and temperature where sent. With ArduPilot, capacity used and cells come from BATTERY_STATUS.

## Status page

Shows flight mode and armed state, battery volts and percent, GPS fix and
satellites, radio signal (from the radio's own link-quality message), climb
rate, distance and bearing to home, and time since arming. Home is where the
aircraft armed.

## What the flight controller must send

The display only listens, it does not request anything. For ArduPilot set the
stream rates for the radio's serial port so that ATTITUDE (Extra1), VFR_HUD
(Extra2) and GLOBAL_POSITION_INT (Position) are sent. The status page and
battery alerts also need SYS_STATUS and GPS_RAW_INT, which is `SRx_EXT_STAT`,
and BATTERY_STATUS (`SRx_EXTRA3`) for capacity used.
Radio signal shows `--` if your radio doesn't send RADIO_STATUS.

## Calibration notes

- Bench-test roll and pitch direction by tilting the airframe before flying.
- If red and blue are swapped on your screen, add `-D TFT_RGB_ORDER=TFT_BGR` (or `TFT_RGB`).
- If the T-Display picture is upside down, set `DISPLAY_ROTATION` to 3 in `src/display_config.h`.

## First bring-up

1. Flash with the radio disconnected: the instrument shows "NO LINK".
2. Tap or press through all the pages, power-cycle, check the choice is kept.
3. Connect the radio and power the air side: "NO LINK" clears and values move.
4. Tilt the airframe and check the horizon before flying.
