# Raw GPS from a bare module (no flight controller)

The unit understands plain NMEA text (GGA, RMC, VTG), so an aircraft with no
autopilot can send a GPS module's serial output (for example a u-blox M10)
straight through the telemetry radio. The protocol is detected automatically
([protocols.md](protocols.md)), so nothing needs switching. If MAVLink arrives
too, it takes priority wherever both report the same value.

![Round display, GPS only](images/round-gps-only.png)

## What you get

**Ground speed**, **altitude above the start point**, climb rate, satellites,
and distance and bearing to the start point. The airspeed dial and horizon have
no data (the round display's left number shows ground speed, labelled GS), and
the status page reads GPS ONLY. There is no mode, armed state, battery or radio
quality, because a GPS module doesn't know them.

## Setup

![M10 GPS module wired to an 868 MHz LoRa radio](images/setup-air-gps.jpg)

*Illustrations only: markings, connectors and wire colours differ from real parts. Wire from the pin tables, not from these pictures.*

1. Wire the GPS module's TX to the air radio's serial RX (and share power and ground).
2. Make the module's baud rate match the air radio's serial port. An LR868-F defaults to 57600; an M10 usually starts at 9600 or 38400. Configure the module as below.
3. Check **Radio baud rate** on the display (menu or web page) matches the ground radio's serial speed (default 57600).

## Setting up an M10

Aim for **57600 baud, 5 Hz, only GGA, RMC and VTG, saved**. The extra sentences
an M10 sends by default (GSV above all) waste radio bandwidth.

Connect the module to a computer through a 3.3 V USB-serial adapter: module TX
to adapter RX, module RX to adapter TX, plus power and ground.

### Option 1: the script

```sh
pip install pyserial
python3 tools/m10_setup.py COM5                      # 57600 baud, 5 Hz
python3 tools/m10_setup.py COM5 --rate 10 --no-vtg   # faster, less traffic
```

It finds the module's current speed, applies the settings, tries to save them to
flash, says whether that worked, and prints how often each sentence arrives. In
WSL the adapter has to be passed through (`usbipd`), so running it with Windows
Python on the `COM` port is usually easier.

### Option 2: u-center

Open the module's port, then set these configuration keys (in classic u-center
they are in the Generation 9 configuration view under advanced configuration).
Write them to the **RAM, BBR and Flash** layers.

| Key | Value |
|---|---|
| `CFG-RATE-MEAS` | 200 (ms, so 5 Hz) |
| `CFG-MSGOUT-NMEA_ID_GGA_UART1` | 1 |
| `CFG-MSGOUT-NMEA_ID_RMC_UART1` | 1 |
| `CFG-MSGOUT-NMEA_ID_VTG_UART1` | 1 |
| `CFG-MSGOUT-NMEA_ID_GLL_UART1` | 0 |
| `CFG-MSGOUT-NMEA_ID_GSA_UART1` | 0 |
| `CFG-MSGOUT-NMEA_ID_GSV_UART1` | 0 |
| `CFG-UART1-BAUDRATE` | 57600 (set last, then reconnect at 57600) |

### Saving

Many small M10 boards have **no flash**. Writing the Flash layer is then refused,
and the settings last only while the board's backup battery or supercapacitor
holds. After a few days on the shelf the module may be back to its defaults:
check before a flying day, or have the aircraft's own controller configure it.

## Update rate and radio bandwidth

Approximate traffic with typical sentence lengths:

| Rate | GGA + RMC + VTG | GGA + RMC |
|---|---|---|
| 1 Hz | 190 B/s | 150 B/s |
| 5 Hz | 950 B/s | 740 B/s |
| 10 Hz | 1.9 kB/s | 1.5 kB/s |

- **9600 baud** carries only 960 B/s: not enough for 5 Hz.
- The **LR868-F**'s default LoRa data rate is listed as [2.1 kB/s](https://www.rotorama.com/product/micoair-lr868f-5dbi) (0.4 to 3.2 selectable). 5 Hz fits comfortably. 10 Hz with all three sentences is close to the limit, particularly at long range, so drop VTG (RMC carries speed and course too).
- Whether a given M10 board reaches 10 Hz can depend on how many satellite constellations are enabled. Check what the script measures.

## Testing on the real radio

The display's NMEA handling has been tested at 1, 5 and 10 Hz **in simulation
only**. To check a real M10 through the radios, for each rate (1, 5, 10):

1. Configure the module (`--rate 1`, `--rate 5`, `--rate 10 --no-vtg`) and connect it to the air radio.
2. Power a relay unit on the ground radio, join its Wi-Fi from a laptop, and count what gets through (should be close to the rate set):

   ```sh
   python3 -c "import socket,time; s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM); s.bind(('',14550)); s.settimeout(1); t=time.time(); d=b''
   while time.time()-t<20:
       try: d+=s.recv(2048)
       except OSError: pass
   print(d.count(b'GGA,')/20,'GGA per second')"
   ```

3. Outdoors, standing still: speed reads about zero and the climb rate settles near zero.
4. Walk or drive: speed and distance follow without freezing or NO LINK.
5. Repeat at a distance, where a LoRa link has less to spare.

## Notes

- Altitude is measured from where the first fix was. Hold to **Reset max values** (or the web Reset button) on the ground to zero the altitude and move the start point to the current position.
- GPS altitude is a few metres noisy. The climb rate is derived from it and smoothed over a couple of seconds, so it lags a little.
- Try it without hardware: `python3 tools/telemetry_sim.py --nmea --rate 5` (add `--serial /dev/ttyUSB0 --baud 57600` to feed the radio pins through a USB-serial adapter).
