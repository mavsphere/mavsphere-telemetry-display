# Wi-Fi relay, web page and receivers

One unit with the radio connected (a `*_relay` build or the screenless `gateway`
build) starts a Wi-Fi access point and re-broadcasts the raw bytes it hears
(MAVLink or any other supported protocol) two ways: as UDP to port 14550 on the
access point's network (192.168.4.0/24), and as an ESP-NOW broadcast.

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

`http://mavsphere.local/` or `http://192.168.4.1/` shows the live horizon and dials, the status table and a
settings form (units, dial ranges, alerts, buzzer, brightness, protocol, radio
baud, Wi-Fi name, reset max), including vario, flight summary and battery cards. It runs in its own task so a slow browser can't hold up the display or
the radio.

<img src="images/web-flight-top.png" width="320">

Joining the network normally makes a phone offer the page itself (a captive
portal): the relay answers every name lookup with its own address and redirects
unknown web requests to the dashboard. A laptop may show a "sign in to network"
prompt for the same reason; Mission Planner is unaffected. `mavsphere.local`
relies on mDNS, which some Android versions don't resolve: use the address.

## ESP-NOW receivers (many displays)

`instrument_espnow` and `tdisplay_espnow` receive the broadcast directly. They
don't join the network, so they start quickly, add no load per display (wear as
many as you like) and leave the access point's few client slots free.

- Set the relay's name at build time, as for the Wi-Fi receivers below. Packets carry a hash of it, so another team's relay is ignored. If two relays share a name, a receiver sticks to one until it goes quiet.
- Everything is on 2.4 GHz channel 6.
- Broadcasts are not acknowledged or retried, so an occasional packet is lost. The menu's info page counts received and missed packets.
- The data is unencrypted and unauthenticated, like the open access point: anyone nearby can read it, or imitate your relay.
- Range and latency have not yet been measured on real boards.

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
python3 tools/telemetry_sim.py --target 192.168.4.255 --protocol crsf
```

Run it from a laptop joined to a relay's network, or point `--target` at a
receiver's IP. `--dropout 30` cuts the signal for 5 s every 30 s to test NO LINK.
