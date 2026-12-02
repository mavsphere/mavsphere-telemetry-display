#include <Arduino.h>
#include <lvgl.h>
#include <TFT_eSPI.h>
#include <Preferences.h>

#include "mavlink_link.h"
#include "horizon_ui.h"
#include "gauge_ui.h"
#include "instrument_configs.h"
#include "input.h"
#include "display_config.h"

// ---- Telemetry source, chosen per build (see platformio.ini) ------------
//   default           wired radio only
//   RELAY_WIFI        wired radio, plus this unit relays it over Wi-Fi
//   TELEMETRY_VIA_WIFI  no radio: receives the relay's stream over Wi-Fi
#if defined(RELAY_WIFI) || defined(TELEMETRY_VIA_WIFI)
    #include "wifi_credentials.h"
#endif
#if defined(RELAY_WIFI)
    #include "relay.h"
    static Relay relay;
    static void relayTap(const uint8_t *d, size_t n) { relay.send(d, n); }
#endif
#if defined(TELEMETRY_VIA_WIFI)
    #include "wifi_source.h"
    static WifiSource wifiSource;
#endif

// ---- UART to the ground LoRa radio --------------------------------------
#if defined(DISPLAY_TDISPLAY)
static constexpr int LORA_RX_PIN = 27; // header pin: ESP32 RX <- radio TX
static constexpr int LORA_TX_PIN = 26; // header pin: ESP32 TX -> radio RX
#else
static constexpr int LORA_RX_PIN = 20; // P1 header: ESP32 RX <- radio TX
static constexpr int LORA_TX_PIN = 21; // P1 header: ESP32 TX -> radio RX
#endif
static constexpr uint32_t LORA_BAUD = 57600; // must match radio + FC port baud

// ---- Instruments, in the order a tap steps through them ----------------
enum Instrument : uint8_t { HORIZON, AIRSPEED, GROUNDSPEED, ALTITUDE, INSTRUMENT_COUNT };

static HorizonUI horizon;
static GaugeUI airspeed, groundspeed, altitude;
static lv_obj_t *screens[INSTRUMENT_COUNT];
static uint8_t current = HORIZON;

static Preferences prefs;
static TFT_eSPI tft = TFT_eSPI();
static lv_disp_draw_buf_t drawBuf;
static lv_color_t lvBuf1[SCREEN_W * 30]; // partial LVGL render buffer (not the horizon canvas)
static MavlinkLink mavlink;

static void dispFlush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p) {
    uint32_t w = area->x2 - area->x1 + 1;
    uint32_t h = area->y2 - area->y1 + 1;

    tft.startWrite();
    tft.setAddrWindow(area->x1, area->y1, w, h);
    tft.pushColors((uint16_t *)color_p, w * h, true);
    tft.endWrite();

    lv_disp_flush_ready(disp);
}

static lv_obj_t *newScreen() {
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr, lv_color_black(), LV_PART_MAIN);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    return scr;
}

// Only the instrument on screen is redrawn.
static void updateCurrent() {
    const TelemetrySnapshot &d = mavlink.data();
    bool link = mavlink.isLinkAlive();

    switch (current) {
        case HORIZON:     horizon.update(d, link);     break;
        case AIRSPEED:    airspeed.update(d, link);    break;
        case GROUNDSPEED: groundspeed.update(d, link); break;
        case ALTITUDE:    altitude.update(d, link);    break;
    }
}

static void showInstrument(uint8_t index) {
    current = index;
    updateCurrent(); // draw before loading, so old values never flash up
    lv_scr_load(screens[current]);
}

void setup() {
    Serial.begin(115200);

    tft.init();
    tft.setRotation(DISPLAY_ROTATION);
    tft.fillScreen(TFT_BLACK);

    lv_init();
    lv_disp_draw_buf_init(&drawBuf, lvBuf1, nullptr, SCREEN_W * 30);

    static lv_disp_drv_t dispDrv;
    lv_disp_drv_init(&dispDrv);
    dispDrv.hor_res = SCREEN_W;
    dispDrv.ver_res = SCREEN_H;
    dispDrv.flush_cb = dispFlush;
    dispDrv.draw_buf = &drawBuf;
    lv_disp_drv_register(&dispDrv);

    for (int i = 0; i < INSTRUMENT_COUNT; i++) screens[i] = newScreen();
    horizon.begin(screens[HORIZON]);
    airspeed.begin(screens[AIRSPEED], airspeedConfig());
    groundspeed.begin(screens[GROUNDSPEED], groundspeedConfig());
    altitude.begin(screens[ALTITUDE], altitudeConfig());

    inputBegin();
#if defined(TELEMETRY_VIA_WIFI)
    wifiSource.begin(TELEMETRY_WIFI_SSID, TELEMETRY_WIFI_PASSWORD, TELEMETRY_WIFI_UDP_PORT);
#else
    mavlink.begin(Serial1, LORA_BAUD, LORA_RX_PIN, LORA_TX_PIN);
  #if defined(RELAY_WIFI)
    relay.begin(TELEMETRY_WIFI_SSID, TELEMETRY_WIFI_PASSWORD, TELEMETRY_WIFI_UDP_PORT);
    mavlink.setTap(relayTap);
  #endif
#endif

    prefs.begin("instrument", false);
    uint8_t saved = prefs.getUChar("page", HORIZON);
    showInstrument(saved < INSTRUMENT_COUNT ? saved : HORIZON);

    Serial.println("Instrument booted.");
}

void loop() {
#if defined(TELEMETRY_VIA_WIFI)
    wifiSource.poll(mavlink);
#else
    mavlink.poll();
  #if defined(RELAY_WIFI)
    relay.poll();
  #endif
#endif

    switch (inputPoll()) {
        case InputEvent::NEXT:
            showInstrument((current + 1) % INSTRUMENT_COUNT);
            prefs.putUChar("page", current);
            break;
        case InputEvent::RESET_MAX:
            mavlink.resetMax();
            updateCurrent();
            break;
        default:
            break;
    }

    static uint32_t lastUiUpdate = 0;
    uint32_t now = millis();
    if (now - lastUiUpdate >= 100) { // ~10 Hz is plenty for a glance instrument
        lastUiUpdate = now;
        updateCurrent();
    }

    lv_timer_handler();
    delay(5);
}
