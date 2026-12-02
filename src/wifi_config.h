#pragma once
// Telemetry Wi-Fi network. The relay's access point is OPEN (no password), so
// anything within range can join and read the telemetry. The relay's name is
// changed on the unit (settings menu or web page); TELEMETRY_WIFI_SSID is
// its default name, and the name the Wi-Fi *receiver* builds join. To use
// another receiver name, add to the env in platformio.ini:
//   build_flags = ... -DTELEMETRY_WIFI_SSID=\"my-name\"
#ifndef TELEMETRY_WIFI_SSID
#define TELEMETRY_WIFI_SSID "mavsphere-telemetry"
#endif
#ifndef TELEMETRY_WIFI_UDP_PORT
#define TELEMETRY_WIFI_UDP_PORT 14550
#endif
