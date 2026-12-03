#include "update_mode.h"
#include "fw_id.h"
#include "ota_image.h"
#include "update_page.h"
#include "input.h"
#include "display_config.h"
#include <lvgl.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <esp_system.h>
#include <stdio.h>

static constexpr uint32_t IDLE_LIMIT_MS = 10 * 60 * 1000;
static constexpr uint32_t IGNORE_INPUT_MS = 1000; // the press that got us here
static constexpr uint32_t RESTART_DELAY_MS = 2000; // let the reply reach the browser

static const char MARKER[] = FW_MARKER_TEXT;

static WebServer server(80);
static DNSServer dns;
static ImageCheck check;
static bool active = false;
static bool receiving = false, haveFile = false, writeFailed = false;
static uint32_t startedMs = 0, activityMs = 0, restartAtMs = 0, drawnKb = 0;
static char password[9] = {0};
static lv_obj_t *lblTitle, *lblText, *lblStatus;

const char *firmwareMarker() { return MARKER; }
bool updateModeActive() { return active; }
const char *updateModePassword() { return password; }

static void status(const char *text, bool bad = false) {
    lv_label_set_text(lblStatus, text);
    lv_obj_set_style_text_color(lblStatus, lv_palette_main(bad ? LV_PALETTE_RED : LV_PALETTE_GREEN), 0);
    lv_timer_handler(); // an upload keeps loop() from running
}

static void handlePage() {
    activityMs = millis();
    server.send_P(200, "text/html", UPDATE_PAGE);
}

static void handleElsewhere() { // captive portal: any other address leads here
    server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/update");
    server.send(302, "text/plain", "");
}

// Called by the web server for each piece of the uploaded file.
static void handleUpload() {
    HTTPUpload &up = server.upload();
    activityMs = millis();
    if (up.status == UPLOAD_FILE_START) {
        if (receiving) Update.abort();
        check.begin();
        receiving = haveFile = true;
        drawnKb = 0;
        writeFailed = !Update.begin(UPDATE_SIZE_UNKNOWN); // the spare firmware slot
        status("Receiving...");
    } else if (up.status == UPLOAD_FILE_WRITE && receiving) {
        check.feed(up.buf, up.currentSize);
        if (!writeFailed && Update.write(up.buf, up.currentSize) != up.currentSize) writeFailed = true;
        uint32_t kb = check.size() / 1024;
        if (kb >= drawnKb + 64) {
            drawnKb = kb;
            char text[32];
            snprintf(text, sizeof(text), "Receiving %lu KB", (unsigned long)kb);
            status(text);
        }
    } else if (up.status == UPLOAD_FILE_ABORTED) {
        Update.abort();
        receiving = haveFile = false;
        status("Upload interrupted", true);
    }
}

static void refuse(const char *why) {
    Update.abort(); // the running firmware stays as it is
    server.send(400, "text/plain", why);
    status("Not installed", true);
    Serial.printf("[update] refused: %s\n", why);
}

// Called once the whole request has arrived.
static void handleInstall() {
    activityMs = millis();
    bool had = haveFile;
    receiving = haveFile = false;
    if (!had) {
        server.send(400, "text/plain", "No file received");
        return;
    }
    ImageVerdict v = check.finish(FW_BUILD_ID, FW_CHIP_ID, server.hasArg("force"));
    if (v != ImageVerdict::OK) {
        refuse(imageVerdictText(v));
    } else if (writeFailed || !Update.end(true)) { // end() checks the whole image
        refuse(Update.errorString());
    } else {
        server.send(200, "text/plain", "Installed. The unit is restarting.");
        status("Installed\nrestarting");
        restartAtMs = millis() + RESTART_DELAY_MS;
        if (!restartAtMs) restartAtMs = 1;
    }
}

static lv_obj_t *line(lv_obj_t *parent, const lv_font_t *font, int y) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_white(), 0);
    lv_obj_set_width(l, SCREEN_ROUND ? 200 : SCREEN_W - 8);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    lv_label_set_text(l, "");
    return l;
}

void updateModeBegin() {
    active = true;
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr, lv_color_black(), LV_PART_MAIN);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    lblTitle = line(scr, &lv_font_montserrat_14, SCREEN_ROUND ? 28 : 2);
    lblText = line(scr, &lv_font_montserrat_14, SCREEN_ROUND ? 54 : 20);
    lblStatus = line(scr, &lv_font_montserrat_14, SCREEN_ROUND ? 162 : 94);
    lv_label_set_text(lblTitle, "FIRMWARE UPDATE");
    lv_obj_set_style_text_color(lblTitle, lv_palette_main(LV_PALETTE_AMBER), 0);
    lv_scr_load(scr);

    WiFi.mode(WIFI_AP); // the radio must be on for a good random number
    snprintf(password, sizeof(password), "%08lu", (unsigned long)(esp_random() % 100000000UL));
    bool ok = WiFi.softAP(UPDATE_AP_NAME, password);

    char text[160];
    snprintf(text, sizeof(text), "Wi-Fi " UPDATE_AP_NAME "\nPassword %s\nthen browse to\n%s/update",
             password, WiFi.softAPIP().toString().c_str());
    lv_label_set_text(lblText, text);

    dns.start(53, "*", WiFi.softAPIP());
    if (MDNS.begin("mavsphere")) MDNS.addService("http", "tcp", 80);
    server.on("/", HTTP_GET, handlePage);
    server.on("/update", HTTP_GET, handlePage);
    server.on("/update", HTTP_POST, handleInstall, handleUpload);
    server.onNotFound(handleElsewhere);
    server.begin();

    startedMs = activityMs = millis();
    restartAtMs = 0;
    status(ok ? "Press to cancel" : "Wi-Fi failed", !ok);
    Serial.printf("[update] %s, access point %s\n", MARKER, ok ? "up" : "FAILED");
}

void updateModeLoop() {
    dns.processNextRequest();
    server.handleClient();
    InputEvent ev = inputPoll();
    uint32_t now = millis();
    if (restartAtMs) {
        if ((int32_t)(now - restartAtMs) >= 0) ESP.restart();
    } else if (((ev.type == PressType::SHORT || ev.type == PressType::LONG) && // acted on at release: restarting
                now - startedMs > IGNORE_INPUT_MS) ||                       // with BOOT held would stop in download mode
               (!receiving && now - activityMs > IDLE_LIMIT_MS)) {
        ESP.restart(); // back to normal
    }
    lv_timer_handler();
    delay(5);
}
