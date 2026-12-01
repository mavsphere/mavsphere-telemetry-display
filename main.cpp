#include <Arduino.h>
#include <lvgl.h>
#include <TFT_eSPI.h>

#include "mavlink_link.h"

// ---- Build-time instrument selection ------------------------------------
// Set via platformio.ini build_flags per environment, e.g.:
//   pio run -e horizon        (-D INSTRUMENT_HORIZON)
//   pio run -e airspeed       (-D INSTRUMENT_AIRSPEED)
//   pio run -e groundspeed    (-D INSTRUMENT_GROUNDSPEED)
//   pio run -e altitude       (-D INSTRUMENT_ALTITUDE)
// Same firmware source, same shared MAVLink/UART layer — only the UI
// object and its config differ per board. Flash each physical board with
// its own environment.
#if defined(INSTRUMENT_HORIZON)
    #include "horizon_ui.h"
    HorizonUI ui;
#elif defined(INSTRUMENT_AIRSPEED) || defined(INSTRUMENT_GROUNDSPEED) || defined(INSTRUMENT_ALTITUDE)
    #include "gauge_ui.h"
    #include "instrument_configs.h"
    GaugeUI ui;
#else
    #error "No INSTRUMENT_* build flag set — see platformio.ini environments."
#endif

// ---- UART wired to the ground LoRa radio's JST-GH serial pins ----------
// PLACEHOLDER pins — confirm which GPIOs are actually free on your board
// once you've checked the pinout, and that they don't clash with the
// TFT pins in platformio.ini. Avoid GPIO2/8/9 on most ESP32-C3 boards
// (strapping pins).
static constexpr int LORA_RX_PIN = 20; // ESP32 RX <- radio TX
static constexpr int LORA_TX_PIN = 21; // ESP32 TX -> radio RX
static constexpr uint32_t LORA_BAUD = 57600; // must match radio + FC SERIALx_BAUD

TFT_eSPI tft = TFT_eSPI();
static lv_disp_draw_buf_t drawBuf;
static lv_color_t lvBuf1[240 * 30]; // partial LVGL render buffer (not the horizon canvas)

MavlinkLink mavlink;

static void dispFlush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p) {
    uint32_t w = area->x2 - area->x1 + 1;
    uint32_t h = area->y2 - area->y1 + 1;

    tft.startWrite();
    tft.setAddrWindow(area->x1, area->y1, w, h);
    tft.pushColors((uint16_t *)color_p, w * h, true);
    tft.endWrite();

    lv_disp_flush_ready(disp);
}

void setup() {
    Serial.begin(115200);

    tft.init();
    tft.setRotation(0);
    tft.fillScreen(TFT_BLACK);

    lv_init();
    lv_disp_draw_buf_init(&drawBuf, lvBuf1, nullptr, 240 * 30);

    static lv_disp_drv_t dispDrv;
    lv_disp_drv_init(&dispDrv);
    dispDrv.hor_res = 240;
    dispDrv.ver_res = 240;
    dispDrv.flush_cb = dispFlush;
    dispDrv.draw_buf = &drawBuf;
    lv_disp_drv_register(&dispDrv);

#if defined(INSTRUMENT_HORIZON)
    ui.begin();
#elif defined(INSTRUMENT_AIRSPEED)
    ui.begin(airspeedConfig());
#elif defined(INSTRUMENT_GROUNDSPEED)
    ui.begin(groundspeedConfig());
#elif defined(INSTRUMENT_ALTITUDE)
    ui.begin(altitudeConfig());
#endif

    // Second hardware UART for the LoRa radio (Serial0/USB stays free for
    // debug logging). ESP32-C3 UART pins are freely remappable — this is
    // exactly why we're not trying to reuse the USB-C port for telemetry.
    static HardwareSerial LoraSerial(1);
    LoraSerial.setPins(LORA_RX_PIN, LORA_TX_PIN);
    mavlink.begin(LoraSerial, LORA_BAUD);

    Serial.println("Horizon instrument booted.");
}

void loop() {
    mavlink.poll();

    static uint32_t lastUiUpdate = 0;
    uint32_t now = millis();

    // Redraw at ~10 Hz — plenty for a glance instrument, keeps the
    // per-pixel horizon fill (57,600 pixels) comfortably cheap on the C3.
    if (now - lastUiUpdate >= 100) {
        lastUiUpdate = now;
        ui.update(mavlink.data(), mavlink.isLinkAlive());
    }

    lv_timer_handler();
    delay(5);
}
