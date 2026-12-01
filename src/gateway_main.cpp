// Screenless gateway: a plain ESP32 wired to the LoRa radio, relaying its
// MAVLink over Wi-Fi. Built by `pio run -e gateway`.
#include <Arduino.h>
#include "relay.h"

#if __has_include("wifi_credentials.h")
    #include "wifi_credentials.h"
#else
    #error "Copy include/wifi_credentials.h.example to include/wifi_credentials.h and edit it."
#endif

static constexpr int LORA_RX_PIN = 16; // radio TX -> this pin (RX2 on esp32dev)
static constexpr uint32_t LORA_BAUD = 57600; // must match radio + FC port baud

static Relay relay;

void setup() {
    Serial.begin(115200);
    Serial2.setRxBufferSize(1024);
    Serial2.begin(LORA_BAUD, SERIAL_8N1, LORA_RX_PIN, -1); // listen only
    relay.begin(TELEMETRY_WIFI_SSID, TELEMETRY_WIFI_PASSWORD, TELEMETRY_WIFI_UDP_PORT);
    Serial.println("Gateway running.");
}

void loop() {
    uint8_t chunk[128];
    size_t n = 0;
    while (Serial2.available() > 0 && n < sizeof(chunk)) chunk[n++] = (uint8_t)Serial2.read();
    if (n) relay.send(chunk, n);
    relay.poll();
}
