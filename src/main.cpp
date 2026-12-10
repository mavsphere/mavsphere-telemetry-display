#include <Arduino.h>
#include <lvgl.h>
#include <TFT_eSPI.h>
#include <Preferences.h>

#include "telemetry_link.h"
#include "horizon_ui.h"
#include "gauge_ui.h"
#include "status_ui.h"
#include "config_ui.h"
#include "pages_ui.h"
#include "find_ui.h"
#include "lost.h"
#include "buzzer.h"
#include "instrument_configs.h"
#include "input.h"
#include "display_config.h"
#include "settings.h"
#include "alerts.h"
#include "leds.h"
#include "backlight.h"
#include "webui.h"
#include "update_mode.h"
#include "fw_id.h"
#include "flight_log.h"

#ifndef FW_VERSION
#define FW_VERSION "1.5"
#endif

// ---- Telemetry source, chosen per build (see platformio.ini) ------------
//   default           wired radio only
//   RELAY_WIFI        wired radio, plus this unit relays it over Wi-Fi
//   TELEMETRY_VIA_WIFI  no radio: receives the relay's stream over Wi-Fi
//   TELEMETRY_VIA_ESPNOW  no radio: receives the relay's ESP-NOW broadcast
#if defined(TELEMETRY_VIA_WIFI) || defined(TELEMETRY_VIA_ESPNOW)
    #define TELEMETRY_RECEIVER 1
#endif
#if defined(RELAY_WIFI) || defined(TELEMETRY_RECEIVER)
    #include "wifi_config.h"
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
#if defined(TELEMETRY_VIA_ESPNOW)
    #include "espnow_source.h"
    static EspNowSource espNowSource;
#endif

// ---- UART to the ground LoRa radio --------------------------------------
#if defined(DISPLAY_TDISPLAY)
static constexpr int LORA_RX_PIN = 25; // header pin: ESP32 RX <- radio TX
static constexpr int LORA_TX_PIN = 26; // header pin: ESP32 TX -> radio RX
#elif defined(DISPLAY_S032)
static constexpr int LORA_RX_PIN = 35; // P3 header (input-only pin, fine for RX): ESP32 RX <- radio TX
static constexpr int LORA_TX_PIN = 22; // P3 header: ESP32 TX -> radio RX
#else
static constexpr int LORA_RX_PIN = 20; // P1 header: ESP32 RX <- radio TX
static constexpr int LORA_TX_PIN = 21; // P1 header: ESP32 TX -> radio RX
#endif

// ---- Instruments, in the order a tap steps through them ----------------
// Vario, summary and battery are the extra pages, which the settings menu can
// hide. Saved by number, so new pages go on the end.
enum Instrument : uint8_t {
    HORIZON, AIRSPEED, GROUNDSPEED, ALTITUDE, STATUS_PAGE, VARIO_PAGE, SUMMARY_PAGE, BATTERY_PAGE, FIND_PAGE, MAP_PAGE,
    INSTRUMENT_COUNT
};
static constexpr uint8_t BASIC_PAGES = VARIO_PAGE;

static HorizonUI horizon;
static GaugeUI airspeed, groundspeed, altitude;
static StatusUI status;
static VarioUI vario;
static SummaryUI summary;
static BatteryUI battery;
static FindUI finder;
static MapUI mapCode;
static LostTracker lostTracker;
static bool autoShown = false;     // the find page came up by itself
static uint8_t returnPage = HORIZON; // and where to go back to
static lv_obj_t *banner; // alert name, over whichever page is showing
static ConfigUI config;
static lv_obj_t *screens[INSTRUMENT_COUNT];
static lv_obj_t *configScreen;
static uint8_t current = HORIZON;

static bool inConfig = false;
static Settings settings;
static AlertState alerts;

static Preferences prefs;
static TFT_eSPI tft = TFT_eSPI();
static lv_disp_draw_buf_t drawBuf;
static lv_color_t lvBuf1[SCREEN_W * 30]; // partial LVGL render buffer (not the horizon canvas)
static TelemetryLink telemetry;

static void dispFlush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p) {
    uint32_t w = area->x2 - area->x1 + 1;
    uint32_t h = area->y2 - area->y1 + 1;

    tft.startWrite();
    tft.setAddrWindow(area->x1 + DISPLAY_OFFSET_X, area->y1, w, h);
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

// The alert's name in a red tag. Placed where each layout has room.
static void updateBanner() {
    const char *text = inConfig ? nullptr : alertText(alerts);
    if (!text) {
        lv_obj_add_flag(banner, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_label_set_text(banner, text);
    if (SCREEN_ROUND)                                   lv_obj_align(banner, LV_ALIGN_BOTTOM_MID, 0, -6);
    else if (current >= AIRSPEED && current <= ALTITUDE) lv_obj_align(banner, LV_ALIGN_BOTTOM_LEFT, 18, -2);
    else if (current == HORIZON)                        lv_obj_align(banner, LV_ALIGN_BOTTOM_MID, 0, -4);
    else                                                lv_obj_align(banner, LV_ALIGN_TOP_RIGHT, -3, 3);
    lv_obj_clear_flag(banner, LV_OBJ_FLAG_HIDDEN);
}

// Only the instrument on screen is redrawn. A dial is rebuilt first if its
// range or unit has changed (settings, or auto-ranging).
static void updateCurrent(const TelemetrySnapshot &d, bool link) {
    switch (current) {
        case HORIZON:     horizon.update(d, link, settings, alerts);             break;
        case AIRSPEED:
            airspeed.setConfig(airspeedConfig(settings, d));
            airspeed.update(d, link, alerts.overspeed);
            break;
        case GROUNDSPEED:
            groundspeed.setConfig(groundspeedConfig(settings, d));
            groundspeed.update(d, link);
            break;
        case ALTITUDE:
            altitude.setConfig(altitudeConfig(settings, d));
            altitude.update(d, link, alerts.altitude || alerts.minHeight);
            break;
        case STATUS_PAGE:  status.update(d, link, settings, alerts);             break;
        case VARIO_PAGE:   vario.update(d, link, settings);                      break;
        case SUMMARY_PAGE: summary.update(d, link, settings);                    break;
        case BATTERY_PAGE: battery.update(d, link, settings, alerts);            break;
        case FIND_PAGE:    finder.update(d, link, lostTracker.last(), settings); break;
        case MAP_PAGE:     mapCode.update(d, link, lostTracker.last());          break;
    }
}

static void showInstrument(uint8_t index) {
    current = index;
    updateCurrent(telemetry.data(), telemetry.isLinkAlive()); // draw before loading, so old values never flash up
    updateBanner();
    lv_scr_load(screens[current]);
}

static bool pageShown(uint8_t p) {
    return p < INSTRUMENT_COUNT && (settings.extraPages || p < BASIC_PAGES || p >= FIND_PAGE);
}

static uint8_t nextPage(uint8_t p) {
    do { p = (p + 1) % INSTRUMENT_COUNT; } while (!pageShown(p));
    return p;
}

static uint8_t prevPage(uint8_t p) {
    do { p = (p + INSTRUMENT_COUNT - 1) % INSTRUMENT_COUNT; } while (!pageShown(p));
    return p;
}

// Text for the "Wi-Fi & system info" pages of the settings menu.
static void infoText(uint8_t page, char *buf, size_t n) {
    if (page == 0) {
#if defined(RELAY_WIFI)
        char net[64];
        if (!settings.apPass[0])                 snprintf(net, sizeof(net), "Open Wi-Fi + ESP-NOW\n%s", settings.apName);
        else if (strlen(settings.apPass) <= 16)  snprintf(net, sizeof(net), "%.24s\nPassword %.16s", settings.apName, settings.apPass);
        else                                     snprintf(net, sizeof(net), "%.24s\nPassword set", settings.apName);
        snprintf(buf, n, "%s\nmavsphere.local\nor %s (%d joined)", net,
                 WiFi.softAPIP().toString().c_str(), (int)WiFi.softAPgetStationNum());
#elif defined(TELEMETRY_VIA_ESPNOW)
        snprintf(buf, n, "ESP-NOW receiver\nRelay: %s\nPackets %lu\nMissed %lu", TELEMETRY_WIFI_SSID,
                 (unsigned long)espNowSource.packets(), (unsigned long)espNowSource.lost());
#elif defined(TELEMETRY_VIA_WIFI)
        if (WiFi.status() == WL_CONNECTED) {
            snprintf(buf, n, "Wi-Fi receiver\nNetwork: %s\nIP %s\nSignal %d dBm", TELEMETRY_WIFI_SSID,
                     WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
        } else {
            snprintf(buf, n, "Wi-Fi receiver\nNetwork: %s\nnot connected yet", TELEMETRY_WIFI_SSID);
        }
#else
        snprintf(buf, n, "Wi-Fi off\nRadio wired to\nRX GPIO%d  TX GPIO%d\n%lu baud", LORA_RX_PIN, LORA_TX_PIN,
                 (unsigned long)BAUD_RATES[settings.baudIdx]);
#endif
    } else {
        uint32_t up = millis() / 1000;
        char radio[40];
        const char *link = telemetry.isLinkAlive() ? "OK" : "none";
        if (settings.askStreams) snprintf(radio, sizeof(radio), "Link %s  asked %lu ok %lu", link,
                                          (unsigned long)telemetry.requestsSent(), (unsigned long)telemetry.requestsAccepted());
        else                     snprintf(radio, sizeof(radio), "Radio link: %s", link);
        snprintf(buf, n, "v%s " FW_BUILD_ID "\nBuilt %s\nUp %lu:%02lu:%02lu  heap %luK\n%s", FW_VERSION, __DATE__,
                 (unsigned long)(up / 3600), (unsigned long)(up / 60 % 60), (unsigned long)(up % 60),
                 (unsigned long)(ESP.getFreeHeap() / 1024), radio);
    }
}

static void saveSettings() { settingsSave(prefs, settings); }

// What the hardware is currently running with (set at boot, updated by applyLive).
static char appliedAp[AP_NAME_MAX + 1] = {0};
static char appliedPass[AP_PASS_MAX + 1] = {0};

// Brightness, protocol, baud rate, network name and password take effect straight away.
static void applyLive() {
    backlightSet(settings.screenLevel);
    ledsSetLevel(settings.ledLevel);
    telemetry.configure(BAUD_RATES[settings.baudIdx], settings.protocol); // no-op if unchanged
    telemetry.setAskStreams(settings.askStreams);
#if defined(RELAY_WIFI)
    if (strcmp(appliedAp, settings.apName) != 0 || strcmp(appliedPass, settings.apPass) != 0) {
        strcpy(appliedAp, settings.apName);
        strcpy(appliedPass, settings.apPass);
        relay.rename(appliedAp, appliedPass);
    }
#endif
}

// "log" typed on the USB serial port prints the flight log as CSV.
static void serialCommands() {
    static char line[8];
    static uint8_t len = 0;
    while (Serial.available() > 0) {
        int c = Serial.read();
        if (c != '\r' && c != '\n') {
            if (len < sizeof(line)) line[len++] = (char)c; // too long never matches
            continue;
        }
        bool dump = len == 3 && !memcmp(line, "log", 3);
        len = 0;
        if (!dump) continue;
        if (telemetry.isLinkAlive() && telemetry.data().armedKnown && telemetry.data().armed) {
            Serial.println("[log] disarm first: printing stops the display for a while");
            continue;
        }
#if ARDUINO_USB_CDC_ON_BOOT
        Serial.setTxTimeoutMs(100); // wait for the computer, so no lines go missing
#endif
        Serial.println("[log] begin");
        flightLog.exportCsv([](void *, const char *text, size_t n) { Serial.write((const uint8_t *)text, n); }, nullptr);
        Serial.println("[log] end");
#if ARDUINO_USB_CDC_ON_BOOT
        Serial.setTxTimeoutMs(0);
#endif
    }
}

static void openConfig() {
    config.open(settings);
    lv_scr_load(configScreen);
    inConfig = true;
    updateBanner();
}

static void closeConfig() {
    inConfig = false;
    saveSettings();
    showInstrument(pageShown(current) ? current : (uint8_t)HORIZON);
}

void setup() {
    Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
    Serial.setTxTimeoutMs(0); // built-in USB: never stall the display when nothing is reading
#endif

    prefs.begin("instrument", false);
    settingsLoad(prefs, settings);
    strcpy(appliedAp, settings.apName);
    strcpy(appliedPass, settings.apPass);
    Serial.println(firmwareMarker());
    // Asked for from the menu: one start in update mode. Cleared at once, so
    // anything going wrong there leads back to normal.
    bool update = prefs.getUChar(UPDATE_REQUEST_KEY, 0) != 0;
    if (update) prefs.putUChar(UPDATE_REQUEST_KEY, 0);

    tft.init();
    tft.setRotation(DISPLAY_ROTATION);
    tft.fillScreen(TFT_BLACK);
    backlightBegin(settings.screenLevel);
    ledsBegin(settings.ledLevel);
    buzzerBegin();

    lv_init();
    lv_disp_draw_buf_init(&drawBuf, lvBuf1, nullptr, SCREEN_W * 30);

    static lv_disp_drv_t dispDrv;
    lv_disp_drv_init(&dispDrv);
    dispDrv.hor_res = SCREEN_W;
    dispDrv.ver_res = SCREEN_H;
    dispDrv.flush_cb = dispFlush;
    dispDrv.draw_buf = &drawBuf;
    lv_disp_drv_register(&dispDrv);

    if (update) {
        inputBegin();
        updateModeBegin(); // no instruments, radio or relay in this mode
        return;
    }

    for (int i = 0; i < INSTRUMENT_COUNT; i++) screens[i] = newScreen();
    horizon.begin(screens[HORIZON]);
    airspeed.begin(screens[AIRSPEED], airspeedConfig(settings, telemetry.data()));
    groundspeed.begin(screens[GROUNDSPEED], groundspeedConfig(settings, telemetry.data()));
    altitude.begin(screens[ALTITUDE], altitudeConfig(settings, telemetry.data()));
    status.begin(screens[STATUS_PAGE]);
    vario.begin(screens[VARIO_PAGE]);
    summary.begin(screens[SUMMARY_PAGE]);
    battery.begin(screens[BATTERY_PAGE]);
    finder.begin(screens[FIND_PAGE]);
    mapCode.begin(screens[MAP_PAGE]);
    lostTracker.load(prefs);
    banner = lv_label_create(lv_layer_top());
    lv_obj_set_style_text_font(banner, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(banner, lv_color_white(), 0);
    lv_obj_set_style_bg_color(banner, lv_palette_darken(LV_PALETTE_RED, 2), 0);
    lv_obj_set_style_bg_opa(banner, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(banner, 5, 0);
    lv_obj_set_style_pad_ver(banner, 1, 0);
    lv_obj_set_style_radius(banner, 4, 0);
    lv_obj_add_flag(banner, LV_OBJ_FLAG_HIDDEN);
    configScreen = newScreen();
    config.begin(configScreen, infoText);

    inputBegin();
    flightLog.begin();
    telemetry.setProtocol(settings.protocol);
    telemetry.setAskStreams(settings.askStreams);
    telemetry.setLog([](const char *line) { Serial.println(line); });
#if defined(TELEMETRY_VIA_WIFI)
    wifiSource.begin(TELEMETRY_WIFI_SSID, TELEMETRY_WIFI_UDP_PORT);
#elif defined(TELEMETRY_VIA_ESPNOW)
    espNowSource.begin(TELEMETRY_WIFI_SSID);
#else
    telemetry.begin(Serial1, BAUD_RATES[settings.baudIdx], LORA_RX_PIN, LORA_TX_PIN);
  #if defined(RELAY_WIFI)
    relay.begin(settings.apName, TELEMETRY_WIFI_UDP_PORT, settings.apPass);
    telemetry.setTap(relayTap);
    webBegin();
  #endif
#endif

    uint8_t saved = prefs.getUChar("page", HORIZON);
    showInstrument(pageShown(saved) ? saved : (uint8_t)HORIZON);

    Serial.println("Instrument booted.");
}

void loop() {
    if (updateModeActive()) {
        updateModeLoop();
        return;
    }

#if defined(TELEMETRY_VIA_WIFI)
    wifiSource.poll(telemetry);
#elif defined(TELEMETRY_VIA_ESPNOW)
    espNowSource.poll(telemetry);
#else
    telemetry.poll();
  #if defined(RELAY_WIFI)
    relay.poll();
  #endif
#endif

    serialCommands();

    InputEvent ev = inputPoll();
    if (ev.type != PressType::NONE) {
        autoShown = false; // the user has taken over
        if (inConfig) {
            uint8_t prevLed = settings.ledLevel;
            ConfigOutcome out = config.handle(ev, settings);
            if (out.changed) {
                applyLive();
                if (settings.ledLevel != prevLed) ledsPreview(800); // show the new brightness
            }
            if (out.resetMax) telemetry.resetMax();
            if (out.exit) closeConfig();
            if (out.eraseLog) {
                if (telemetry.isLinkAlive() && telemetry.data().armedKnown && telemetry.data().armed)
                    config.eraseResult(settings, "Disarm first");
                else
                    config.eraseResult(settings, flightLog.erase() ? "Erased" : "Failed");
            }
            if (out.startUpdate) {
                if (telemetry.isLinkAlive() && telemetry.data().armedKnown && telemetry.data().armed) {
                    config.refuseUpdate(settings, "Disarm first");
                } else {
                    saveSettings();
                    prefs.putUChar(UPDATE_REQUEST_KEY, 1);
                    ESP.restart();
                }
            }
        } else if (ev.type == PressType::SHORT || ev.type == PressType::SWIPE_LEFT) {
            showInstrument(nextPage(current)); // a tap, or a swipe left on the touch screen
            prefs.putUChar("page", current);
        } else if (ev.type == PressType::SWIPE_RIGHT) {
            showInstrument(prevPage(current));
            prefs.putUChar("page", current);
        } else if (ev.type == PressType::SWIPE_UP) {
            openConfig();
        } else if (ev.type == PressType::LONG) {
            telemetry.resetMax();
            updateCurrent(telemetry.data(), telemetry.isLinkAlive());
        } else if (ev.type == PressType::VLONG && ev.button == 0) {
            openConfig();
        }
        // SWIPE_DOWN does nothing yet.
    }

    // Changes made from the web page.
    Settings fromWeb = settings;
    if (webTakeSettings(fromWeb) && !settings.webLock) {
        fromWeb.webLock = settings.webLock; // only the unit can change this
        settings = fromWeb;
        applyLive();
        saveSettings();
        if (!inConfig && !pageShown(current)) showInstrument(HORIZON);
    }
    if (webTakeResetMax() && !settings.webLock) telemetry.resetMax();

    static uint32_t lastUiUpdate = 0;
    uint32_t now = millis();
    if (now - lastUiUpdate >= 100) { // ~10 Hz is plenty for a glance instrument
        lastUiUpdate = now;
        const TelemetrySnapshot &d = telemetry.data();
        bool link = telemetry.isLinkAlive();
        alertsUpdate(alerts, d, link, settings);
        lostTracker.update(d, link, now, prefs);
        flightLog.update(d, link, settings.flightLog, now);
        if (!inConfig && settings.autoFind && lostTracker.autoShowDue(now) && current != FIND_PAGE && current != MAP_PAGE) {
            returnPage = current;
            autoShown = true;
            showInstrument(FIND_PAGE); // not saved as the chosen page
        } else if (autoShown && link && !inConfig) {
            autoShown = false;
            showInstrument(returnPage);
        }
        if (inConfig) config.tick(settings);
        else          updateCurrent(d, link);
        updateBanner();
        webPublish(d, link, settings, alerts, lostTracker.last());
    }

    ledsUpdate(alerts);
    buzzerUpdate(alerts, telemetry.data(), telemetry.isLinkAlive(), settings);
    lv_timer_handler();
    delay(5);
}
