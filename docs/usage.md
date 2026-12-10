# Using the instruments

## Controls

### Round board: touch screen

| Gesture | In normal use | In the settings menu |
|---|---|---|
| **Swipe left** | Next page | Change the value back |
| **Swipe right** | Previous page | Change the value forward |
| **Swipe up** | Open the settings menu | Next item |
| **Swipe down** | (nothing yet) | Previous item |
| **Tap** | Next page | Middle of the screen: change the value, or open a group. **<** and **>**: previous / next item. **Back** (**Save** at the top level): go up, or save and exit |
| Hold 1.5 s | Reset the recorded maximums | (nothing: too easy to do by accident) |
| Hold 3 s | Open the settings menu | Back / save and exit |

![Touch settings menu](images/round-touch-menu.png) ![Alert threshold, changed with a swipe](images/round-touch-alerts.png)

A swipe never presses an action: Reset max values, Firmware update, Erase flight
log, groups, Back and Save & exit all need a tap. The BOOT button still works as
a single button (below), so a unit with a dead or badly aligned touch panel is
never stuck. If swipes go the wrong way on your unit, see
[development.md](development.md#touch-panel-orientation).

### One button (BOOT on the round board)

| Press | In normal use | In the settings menu |
|---|---|---|
| Short | Next page | Change the value |
| Hold 1.5 s | Reset the recorded maximums | Next item |
| Hold 3 s | Open the settings menu | Back to the groups, or save and exit |

Pages, in order: artificial horizon, airspeed, ground speed, altitude, status,
vario, flight summary, battery, find, map. Turn **Extra pages** off to leave out
vario, summary and battery.
The choice is saved, so each unit restarts on its own page. Don't hold BOOT
while powering up: that enters download mode.

### T-Display: two buttons

Either button steps through the pages. In the
menu, **A** (left, GPIO0) changes the value (hold: change it back) and **B**
(right, GPIO35) goes to the next item (hold: back to the groups, then save and exit). Open the menu by
holding **B** for 3 seconds.

## Settings menu

Settings are in groups. **Change** on a group opens it, **next** steps through
it. A long hold (hold **B**, or hold 3 s on the round board) goes back to the
groups; the same hold there saves and exits. Changing **Back**, the last entry
of each group, also returns.

| Group | Settings |
|---|---|
| **Display** | speed units (m/s, mph, km/h, knots), altitude units (m, ft), speed dial max, altitude dial max, screen brightness, extra pages, auto find page |
| **Alerts** | overspeed, altitude, min height, low battery, low voltage, used mAh, weak signal, GPS lost |
| **Lights & sound** | LED strip, buzzer / vibration, vario tones |
| **Radio** | protocol ([protocols.md](protocols.md)), radio baud rate, ask for streams (units wired to the radio) |
| **System** | Wi-Fi and system info, Wi-Fi password and web settings lock (relay builds), firmware update, flight log and erase ([flight-log.md](flight-log.md)) |

**Reset max values** and **Save & exit** are at the top level. Settings are kept
through power cycles. Relay builds can change most of the same settings from the
web page.

| Top level | In a group |
|:--:|:--:|
| ![](images/round-menu.png) | ![](images/round-ask-streams.png) |

- **Ask for streams:** see [below](#letting-the-display-ask-for-its-data). Off by default.
- **Wi-Fi password:** change it to switch between an open network and a random 8-digit password, shown there. See [wifi-relay.md](wifi-relay.md).
- **Web settings lock:** the web page still shows everything but can't change settings or reset maximums. Only the unit itself can lock or unlock.
- **Flight log:** record to the unit's flash, off by default. See [flight-log.md](flight-log.md).
- **Firmware update:** press twice to restart into update mode. See [updating.md](updating.md).

Airspeed, ground speed and altitude each show their highest value since
power-up (or the last reset) as `MAX` text and an amber mark on the dial. These
and the flight summary's records are only taken while armed, so bench testing
leaves nothing behind. A bare GPS or S.Port can't say whether it is armed and
records all the time: reset there before flying.

Without a GPS fix no position, home or map is shown, even if the flight
controller sends its own estimate. Once there has been a fix, losing it keeps
the last good position.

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

## Finding a lost aircraft

| While the link is up | After a loss | Map code |
|:--:|:--:|:--:|
| ![](images/round-find-home.png) | ![](images/round-find-lost.png) | ![](images/round-map-lost.png) |

**Find page, link up:** distance home and an arrow towards it. When the aircraft's
heading is known the arrow is relative to its nose (marked **NOSE**): up means
it is pointing home. From a bare GPS or S.Port that needs it to be moving;
otherwise the arrow is a compass bearing (**N** up).

**Find page, link lost:** where it was last seen, as distance and compass bearing
**from home** (the point where it armed), with coordinates, height and how long
ago. The display has no compass, so the arrow can't follow which way you face:
north is always up. Use a compass or your phone to walk the bearing.

**Map page:** a QR code of the same position. Point a phone camera at it to open
it in Google Maps. Relay builds also show it as a link on the web page; opening
the map itself needs mobile data, which a phone may only use once it has left the
relay's network.

- A loss counts if the aircraft was flying: armed, more than 50 m from home, or more than 15 m up. Switching it off beside you doesn't.
- After 10 s without a link the find page comes up by itself, and goes away again if the link returns. Turn off with **Auto find page**.
- The position is saved to flash as the link drops (and every 30 s or so in flight), so it survives switching the display off. It shows as **SAVED** until a new flight replaces it. Resetting the maximums does not erase it.
- It is the last position **received**. The aircraft may have travelled further, particularly if the link dropped while it was high or fast.
- It needs GPS position from the aircraft. With ArduPilot, home also needs GPS_RAW_INT (`SRx_EXT_STAT`).

## Status page

Shows flight mode and armed state, battery volts and percent, GPS fix and
satellites, radio signal (from the radio's own link-quality message), climb
rate, distance and bearing to home, and time since arming. Home is where the
aircraft was when the display saw it arm (before that, its first 3D fix). The
display works this out itself and doesn't read the flight controller's home, so
if it is switched on or restarted in mid-flight, home becomes wherever the
aircraft is then.

## What the flight controller must send

By default the display only listens. For ArduPilot, either
[let it ask](#letting-the-display-ask-for-its-data) or set the
stream rates for the radio's serial port so that ATTITUDE (Extra1), VFR_HUD
(Extra2) and GLOBAL_POSITION_INT (Position) are sent. The status page and
battery alerts also need SYS_STATUS and GPS_RAW_INT, which is `SRx_EXT_STAT`,
and BATTERY_STATUS (`SRx_EXTRA3`) for capacity used.

**ArduPilot 4.7 renamed these** from `SRx_` to `MAVn_`, numbered from 1: `SR0_`
is now `MAV1_` and `SR1_` is `MAV2_`, so `SRx_EXT_STAT` is `MAVn_EXT_STAT`.

Radio signal shows `--` if your radio doesn't send RADIO_STATUS.

## Letting the display ask for its data

With **Radio > Ask for streams** on, a unit wired to the radio asks an ArduPilot
flight controller (4.0 or later) for any of these that isn't arriving, so you
don't need to set the stream rate parameters (`SRx_`, called `MAVn_` from
ArduPilot 4.7, see [above](#what-the-flight-controller-must-send)):

| Message | Rate asked for |
|---|---|
| ATTITUDE | 4 Hz |
| VFR_HUD | 2 Hz |
| GLOBAL_POSITION_INT | 2 Hz |
| GPS_RAW_INT | 1 Hz |
| SYS_STATUS | 1 Hz |
| BATTERY_STATUS | 0.5 Hz |

**This makes the display transmit to the aircraft.** Know what it does before
turning it on:

- It needs the display's TX pin wired to the radio's RX ([hardware.md](hardware.md)).
- It sends only MAVLink `SET_MESSAGE_INTERVAL` commands (as system 253, component 191), and only while it hears the flight controller's heartbeat.
- It sends **no heartbeat** and doesn't use the ground station id 255, so it should not count as a ground station for ArduPilot's GCS failsafe. Confirm that on the bench with your own failsafe settings before flying.
- A message that is already arriving is never asked for, so rates set by parameters or a ground station are left alone. One that stays missing for 5 s is asked for; after three tries, once a minute. A request lasts until the flight controller restarts.
- If the flight controller is set to accept commands only from your ground station's system id, it will ignore these.
- If you also use a ground station through the same radio pair, only one thing can drive the ground radio's serial input. Don't wire the display's TX in parallel with a laptop or a second display.

### Watching it on USB serial

With the unit on USB, `pio device monitor -b 115200`. On a unit wired to the
radio, while it hears a MAVLink flight controller:

```
[streams] flight controller heartbeat heard (system 1)
[streams] asked for ATTITUDE at 4 Hz
[streams] reply: accepted
[streams] asking ON, asked 6, accepted 6. Hz: ATTITUDE 4.0 VFR_HUD 2.0 GLOBAL_POSITION_INT 2.0 GPS_RAW_INT 1.0 SYS_STATUS 1.0 BATTERY_STATUS 0.5
```

The last line repeats every 10 s, whether asking is on or off, and shows what is
actually arriving. A message with a rate but no "asked for" line since the flight
controller started was set up by its stream parameters, a ground station, or an
earlier request. Replies don't say which message they answer. The display never
sends a heartbeat; the one reported is the flight controller's.

Without the monitor, open **System > Wi-Fi & system info** and tap
through to the second page: **asked** counts requests sent and **ok** counts
those the flight controller accepted. Asked rising with ok at 0 means the
requests or the replies aren't getting through: check the TX wire first.

## Calibration notes

- Bench-test roll and pitch direction by tilting the airframe before flying.
- If red and blue are swapped on your screen, add `-D TFT_RGB_ORDER=TFT_BGR` (or `TFT_RGB`).
- If the T-Display picture is upside down, set `DISPLAY_ROTATION` to 3 in `src/display_config.h`.

## First bring-up

1. Flash with the radio disconnected: the instrument shows "NO LINK".
2. Tap or press through all the pages, power-cycle, check the choice is kept.
3. Connect the radio and power the air side: "NO LINK" clears and values move.
4. Tilt the airframe and check the horizon before flying.
