#pragma once
// Which build this is. The text marker is compiled into every display firmware
// so that an update over Wi-Fi can refuse a file meant for another board.
// The ids are the PlatformIO environment names.

#if defined(DISPLAY_TDISPLAY)
    #define FW_BOARD "tdisplay"
    #define FW_CHIP_ID 0x0000 // ESP32, as written in an image's header
#elif defined(DISPLAY_S032)
    #define FW_BOARD "s032"
    #define FW_CHIP_ID 0x0000 // ESP32
#else
    #define FW_BOARD "instrument"
    #define FW_CHIP_ID 0x0005 // ESP32-C3
#endif

#if defined(RELAY_WIFI)
    #define FW_ROLE "_relay"
#elif defined(TELEMETRY_VIA_WIFI)
    #define FW_ROLE "_wifi"
#elif defined(TELEMETRY_VIA_ESPNOW)
    #define FW_ROLE "_espnow"
#else
    #define FW_ROLE ""
#endif

#define FW_BUILD_ID FW_BOARD FW_ROLE
#define FW_MARKER_PREFIX "MVSFW1:"
#define FW_MARKER_TEXT FW_MARKER_PREFIX FW_BUILD_ID ";"
