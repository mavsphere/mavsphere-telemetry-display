#pragma once
// Telemetry Wi-Fi network. The relay's access point is open (no password) unless
// one is set on the unit. Its name is changed on the unit (settings menu or web
// page); TELEMETRY_WIFI_SSID is
// its default name, and the name the Wi-Fi *receiver* builds join. To use
// another receiver name, add to the env in platformio.ini:
//   build_flags = ... -DTELEMETRY_WIFI_SSID=\"my-name\"
#ifndef TELEMETRY_WIFI_SSID
#define TELEMETRY_WIFI_SSID "mavsphere-telemetry"
#endif
// The relay's password: set it here for Wi-Fi receiver builds if the relay has
// one, and for the screenless gateway to give its network one (8+ characters).
#ifndef TELEMETRY_WIFI_PASS
#define TELEMETRY_WIFI_PASS ""
#endif
#ifndef TELEMETRY_WIFI_UDP_PORT
#define TELEMETRY_WIFI_UDP_PORT 14550
#endif
