# Wi-Fi relay, web page and receivers

One unit with the radio connected (a `*_relay` build or the screenless `gateway`
build) starts a Wi-Fi access point and re-broadcasts the raw MAVLink it hears
as UDP to port 14550 on the access point's network (192.168.4.0/24).

## Joining

The access point is **open: no password**, so there is nothing to type, but
anyone in range can join, read the telemetry and (on the web page) change the
unit's settings. Do not use it where that matters. Its name defaults to
`mavsphere-telemetry` and can be changed in the settings menu or on the web
page; the access point restarts and everyone rejoins under the new name. The
Wi-Fi & system info page in the menu shows the name, the address and how many
devices are connected.

## Laptop ground station

Join the network and add a UDP connection on port 14550 in Mission Planner or
QGroundControl. The telemetry is the radio's own stream, read-only: nothing
you send comes back to the aircraft.

## Web page

`http://192.168.4.1/` shows the live horizon and dials, the status table and a
settings form (units, alert limits, brightness, radio baud, Wi-Fi name, reset
max). It runs in its own task so a slow browser can't hold up the display or
the radio.

<img src="images/web-flight-top.png" width="320">

## Wi-Fi receiver builds

`instrument_wifi` and `tdisplay_wifi` have no radio. They join the relay's
network by name and show what it sends. The name is set at build time:
`mavsphere-telemetry` unless you add `-DTELEMETRY_WIFI_SSID=\"other-name\"` to
their `build_flags` (see `src/wifi_config.h`). If you rename a relay, rebuild
the receivers with the same name.

## Trying it without an aircraft

```sh
pip install pymavlink
python3 tools/telemetry_sim.py --target 192.168.4.255      # fake MAVLink flight
python3 tools/telemetry_sim.py --target 192.168.4.255 --nmea   # fake bare GPS
```

Run it from a laptop joined to a relay's network, or point `--target` at a
receiver's IP. `--dropout 30` cuts the signal for 5 s every 30 s to test NO LINK.
