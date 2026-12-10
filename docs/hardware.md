# Hardware and wiring

<img src="images/setup-ground.jpg" width="320" alt="Telemetry radio wired to the round display">

*Illustrations only: markings, connectors and wire colours differ from real parts. Wire from the pin tables, not from these pictures.*

## Boards

| Board | Radio pins | Notes |
|---|---|---|
| ESP32-2424S012 (ESP32-C3, round, touch) | GPIO20 (RX) from radio TX, GPIO21 (TX) to radio RX, via the 1.0 mm JST-SH P1 header | Debug serial runs over native USB, which leaves these pins free. P1 also has 3V3 |
| LilyGo T-Display (original ESP32) | GPIO25 (RX), GPIO26 (TX) | LED strip data on GPIO27, buzzer on GPIO32. Buttons on GPIO0 (A) and GPIO35 (B). The T-Display S3 needs different settings |
| ESP32-2432S032**C** (original ESP32, 3.2", capacitive touch) | GPIO35 (RX) from radio TX, GPIO22 (TX) to radio RX, on the P3 header | See [below](#esp32-2432s032) |
| Plain ESP32 (`gateway` build) | GPIO16 (RX2) | Listens only; relays over Wi-Fi |

Pin numbers come from published pinouts. If something doesn't match your unit,
change them at the top of `src/main.cpp` (or `src/gateway_main.cpp`).

The TX wire to the radio is only used if you turn on **Ask for streams**
([usage.md](usage.md#letting-the-display-ask-for-its-data)); everything else is
listen only. The `gateway` build never transmits.

## ESP32-2432S032

The 3.2" board sold as ESP32-2432S032 comes in three versions: **N** (no touch),
**R** (resistive touch, XPT2046) and **C** (capacitive touch, GT911). Only **C**
is supported. **This port comes from the maker's schematic and demo code and has
not been tried on a unit yet.** Builds: `s032`, `s032_relay`, `s032_wifi`,
`s032_espnow`.

| Function | Pin |
|---|---|
| Radio RX (from the radio's TX) | GPIO35, P3 header (an input-only pin, which is fine for RX) |
| Radio TX | GPIO22, P3 header |
| Touch (GT911) | I2C SDA GPIO33, SCL GPIO32, address 0x5D (or 0x14) |
| Screen (ST7789) | SPI: CS 15, DC 2, SCLK 14, MOSI 13, MISO 12, backlight 27 |
| Alert tone | GPIO26, the speaker amplifier. **Connect a small speaker to the P4 connector**; nothing sounds without one |
| BOOT button | GPIO0 (a short press is a tap, as on the round board) |

- **Layout.** The screens are drawn for a 240x240 round face, so the 320x240
  panel shows that in the middle, with a black bar either side. Swipes work
  anywhere on the panel; a tap on a bar counts as the nearest edge of the picture.
- **Touch controls** are the same as the round board: [usage.md](usage.md#round-board-touch-screen).
- **Colours or swipes wrong?** If red and blue are swapped, change
  `TFT_RGB_ORDER=TFT_BGR` to `TFT_RGB` in `platformio.ini`. If swipes go the
  wrong way, see [development.md](development.md#touch-panel-orientation).
- **Unused so far:** the RGB LED (GPIO17, 4, 16), the light sensor (GPIO34), the
  SD slot (CS 5, MOSI 23, MISO 19, CLK 18) and the battery charger. There is no
  LED strip pin; the alerts use the tone.
- **Radio on GPIO35 and 22.** GPIO21 is shared with the touch interrupt line,
  so it is left alone.

## Parts

Where to start looking, **not a recommendation or a promise that it will work for
you**. Sellers change listings, one page often offers several variants, and
boards with the same name can differ. Check the exact model before ordering.

| Part | Choose | Link | Status |
|---|---|---|---|
| Rectangular display | LilyGo / TTGO T-Display, the original ESP32. **Not** the S3 | [AliExpress](https://www.aliexpress.com/item/1005006087124634.html) | Bought from this listing |
| Round display | ESP32-2424S012 (ESP32-C3, 1.28" 240x240), case optional | [AliExpress](https://www.aliexpress.com/item/1005008268789940.html) | Bought from this listing |
| Radio pair | MicoAir LR868-F for the UK (the page also sells other versions) | [AliExpress](https://www.aliexpress.com/item/1005006776092504.html) | Bought from this listing |
| LED strip, optional, T-Display builds | 8-LED WS2812B bar, 5 V | [AliExpress](https://www.aliexpress.com/item/1005006344542138.html) | Bought from this listing; LED alerts working on a T-Display |
| GPS, only for [use without a flight controller](gps-only.md) | Foxeer M10Q, for example the 180 size | [AliExpress](https://www.aliexpress.com/item/1005010145138418.html) | **Not tried with this project** |

- **Radio rules:** the LR868-F is sold as a 500 mW radio. Check what power,
  frequencies and duty cycle are allowed where you fly, and set it up to suit,
  before using it.
- **LED strip:** data on GPIO27, with a common ground; see
  [LED strip](#led-strip) for power. A 5 V strip driven by a 3.3 V data line
  often works but isn't guaranteed.
- **Foxeer GPS:** retailers list it as starting at 115200 baud and 10 Hz, so it
  needs [setting up](gps-only.md#setting-up-an-m10) first. Whether it can save
  those settings permanently has not been checked; the setup script reports it.
  Its compass wires aren't used.
- **Weight in the aircraft:** retailers list about 8 g for the radio module and
  7.5 g for the 180 size GPS. Weigh your own, with antenna and wiring.

## Power

One supply can power both the display board and the ground radio, as long as
you stay within what each can take. Most of these boards accept 5 V in (USB or
a VIN pin) and regulate it down. Check the radio's supply voltage and current
before powering it from the board's 3V3 pin.

## UART logic level: the part to get right

ESP32 GPIOs are **3.3 V only and not 5 V tolerant**. If your radio's TX line is
a real 5 V logic output, wiring it straight to the ESP32's RX can damage the
input; use a level shifter (or at minimum a voltage divider) on that line. If
the datasheet says 3.3 V logic, wire directly. Many radios power from 5 V but
use 3.3 V logic. Check yours.

## Baud rate and silence

Match these across the chain or you get silence, not garbled data (MAVLink's
CRC drops mismatched packets):

- the radio's UART baud rate (the module default is 57600)
- the **Radio baud rate** setting on the display (default 57600)
- the flight controller's `SERIALx_BAUD` for the port the air radio uses

## Several displays from one radio

One ground radio can feed several boards: wire its TX to all the boards' RX
pins in parallel with a common ground (but connect at most one board's TX to the
radio). That is fine for short wires at these
speeds. If a longer run is garbled, add a buffer chip. Or use the Wi-Fi relay
instead, see [wifi-relay.md](wifi-relay.md).

## LED strip

An 8-LED WS2812 strip on GPIO27 for the T-Display builds. 8 LEDs at full white
draw about 0.5 A, so use a proper supply and a common ground; a 330 ohm series
resistor on the data line is good practice.

## Buzzer or vibration motor

The T-Display builds drive GPIO32 high to sound. Use either an **active** buzzer
(one that beeps on DC) or a small vibration motor, in both cases through a
transistor or driver module: a GPIO can't power a motor. With a bare motor, add
a flyback diode across it.

The round board has no free pin assigned. If yours has one, add
`-D BUZZER_PIN=<gpio>` to its `build_flags`. Without the define the buzzer
settings do nothing.

## Flash partitions

The display builds use `min_spiffs.csv` (a 1.9 MB app partition) as the firmware
has outgrown the default. Upload over USB; saved settings are kept.
