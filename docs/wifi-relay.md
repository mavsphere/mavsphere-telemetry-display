# Wi-Fi relay, web page and receivers

One unit with the radio connected (a `*_relay` build or the screenless `gateway`
build) starts a Wi-Fi access point and re-broadcasts the raw bytes it hears
(MAVLink or any other supported protocol) two ways: as UDP to port 14550 on the
access point's network (192.168.4.0/24), and as an ESP-NOW broadcast.

## Joining

By default the access point is **open: no password**, so there is nothing to
type, but anyone in range can join, read the telemetry and (on the web page)
change the unit's settings. Its name defaults to
`mavsphere-telemetry` and can be changed in the settings menu or on the web
page; the access point restarts and everyone rejoins under the new name. The
Wi-Fi & system info page in the menu shows the name, the address and how many
devices are connected.

## Password and settings lock

Both are off by default, set per relay, and independent of each other.

- **Password:** menu > **System** > **Wi-Fi password** makes a random 8-digit one and shows it (change it again to go back to open). To choose your own, 8 to 63 characters, use **New Wi-Fi password** on the web page; the info page in the menu shows it if it is 16 characters or fewer. The page never sends the password back.
- **Web settings lock:** menu > **System** > **Web settings lock**. The web page becomes view-only.

![Setting a password on the unit](images/tdisplay-wifi-password.png)

The password protects joining the access point, and so the UDP stream and the
web page. It does **not** protect the ESP-NOW broadcast, which anyone nearby can
still read or imitate.

If you forget your own password, the menu can remove it.

With a password set:

- ESP-NOW receivers work unchanged.
- Wi-Fi receiver builds need it at build time: add `-DTELEMETRY_WIFI_PASS=\"your-password\"` to their `build_flags`. Release receiver files have no password and can't join.
- The screenless `gateway` has no menu: the same build flag gives its network a password.

## Laptop ground station

Join the network and add a UDP connection on port 14550 in Mission Planner or
QGroundControl. The telemetry is the radio's own stream, read-only: nothing
you send comes back to the aircraft.

## Web page

`http://mavsphere.local/` or `http://192.168.4.1/` shows the live horizon and dials, the status table and a
settings form (units, dial ranges, alerts, buzzer, brightness, protocol, radio
baud, Wi-Fi name and password, reset max), including vario, flight summary and battery cards. It runs in its own task so a slow browser can't hold up the display or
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
- The data is unencrypted and unauthenticated, whether or not the access point has a password: anyone nearby can read it, or imitate your relay.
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
