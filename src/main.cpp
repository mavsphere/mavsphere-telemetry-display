#include <Arduino.h>
#include <lvgl.h>
#include <TFT_eSPI.h>
#include <Preferences.h>

#include "mavlink_link.h"
#include "horizon_ui.h"
#include "gauge_ui.h"
#include "instrument_configs.h"
#include "input.h"

// ---- UART to the ground LoRa radio (the board's P1 header) --------------
static constexpr int LORA_RX_PIN = 20; // ESP32 RX <- radio TX
static constexpr int LORA_TX_PIN = 21; // ESP32 TX -> radio RX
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
static lv_color_t lvBuf1[240 * 30]; // partial LVGL render buffer (not the horizon canvas)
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

    for (int i = 0; i < INSTRUMENT_COUNT; i++) screens[i] = newScreen();
    horizon.begin(screens[HORIZON]);
    airspeed.begin(screens[AIRSPEED], airspeedConfig());
    groundspeed.begin(screens[GROUNDSPEED], groundspeedConfig());
    altitude.begin(screens[ALTITUDE], altitudeConfig());

    inputBegin();
    mavlink.begin(Serial1, LORA_BAUD, LORA_RX_PIN, LORA_TX_PIN);

    prefs.begin("instrument", false);
    uint8_t saved = prefs.getUChar("page", HORIZON);
    showInstrument(saved < INSTRUMENT_COUNT ? saved : HORIZON);

    Serial.println("Instrument booted.");
}

void loop() {
    mavlink.poll();

    if (inputNextPressed()) {
        showInstrument((current + 1) % INSTRUMENT_COUNT);
        prefs.putUChar("page", current);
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
