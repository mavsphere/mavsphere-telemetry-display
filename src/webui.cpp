#include "webui.h"

#if defined(RELAY_WIFI)
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include "state_json.h"
#include "web_page.h"
#include "flight_log.h"

#ifndef WEB_HOSTNAME
#define WEB_HOSTNAME "mavsphere" // http://mavsphere.local/
#endif

static WebServer server(80);
static DNSServer dns; // answers every name with this unit, so phones open the page
static SemaphoreHandle_t lock;

// Shared state, guarded by `lock`.
static TelemetrySnapshot snap;
static bool snapLink = false;
static Settings snapSettings, pendingSettings;
static AlertState snapAlerts;
static LastSeen snapLast;
static bool settingsPending = false, resetPending = false;

static void handleRoot() {
    server.send_P(200, "text/html", WEB_PAGE);
}

static void handleState() {
    static char json[2000];
    xSemaphoreTake(lock, portMAX_DELAY);
    buildStateJson(json, sizeof(json), snap, snapLink, snapSettings, snapAlerts, snapLast);
    xSemaphoreGive(lock);
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", json);
}

static bool locked() {
    xSemaphoreTake(lock, portMAX_DELAY);
    bool l = snapSettings.webLock;
    xSemaphoreGive(lock);
    if (l) server.send(403, "text/plain", "Settings are locked on the unit");
    return l;
}

static void handleSet() {
    if (locked()) return;
    if (server.hasArg("pw") && server.arg("pw").length() > 0 && !validApPass(server.arg("pw").c_str())) {
        server.send(400, "text/plain", "The password needs 8 to 63 characters");
        return;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    Settings s = settingsPending ? pendingSettings : snapSettings;
    static const char *keys[] = {"su", "au", "os", "aa", "ba", "led", "scr", "bd", "ap", "pr",
                                 "sr", "ar", "mn", "bv", "mh", "lq", "ga", "bz", "vb", "xp", "af", "pw", "pwoff", "rq", "fl"};
    for (const char *k : keys) {
        if (server.hasArg(k)) settingsApply(s, k, server.arg(k).c_str());
    }
    pendingSettings = s;
    settingsPending = true;
    xSemaphoreGive(lock);
    server.send(200, "text/plain", "ok");
}

static void handleResetMax() {
    if (locked()) return;
    xSemaphoreTake(lock, portMAX_DELAY);
    resetPending = true;
    xSemaphoreGive(lock);
    server.send(200, "text/plain", "ok");
}

// The flight log, sent a kilobyte or so at a time.
struct LogChunk { char text[1200]; size_t n; };
static void sendChunk(LogChunk &c) {
    if (!c.n) return;
    c.text[c.n] = 0;
    server.sendContent(c.text);
    c.n = 0;
}
static void handleLog() {
    static LogChunk chunk;
    chunk.n = 0;
    server.sendHeader("Content-Disposition", "attachment; filename=\"flight-log.csv\"");
    server.sendHeader("Cache-Control", "no-store");
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200, "text/csv", "");
    flightLog.exportCsv([](void *, const char *text, size_t n) {
        if (chunk.n + n >= sizeof(chunk.text)) sendChunk(chunk);
        if (n < sizeof(chunk.text)) {
            memcpy(chunk.text + chunk.n, text, n);
            chunk.n += n;
        }
    }, nullptr);
    sendChunk(chunk);
    server.sendContent(""); // the end
}

// Any other address, including the ones phones probe to look for a sign-in
// page, goes to the dashboard.
static void handleElsewhere() {
    String home = String("http://") + WiFi.softAPIP().toString() + "/";
    server.sendHeader("Location", home);
    server.send(302, "text/plain", "see the telemetry page");
}

static void webTask(void *) {
    server.on("/", HTTP_GET, handleRoot);
    server.on("/api/state", HTTP_GET, handleState);
    server.on("/log.csv", HTTP_GET, handleLog);
    server.on("/api/set", HTTP_POST, handleSet);
    server.on("/api/resetmax", HTTP_POST, handleResetMax);
    server.onNotFound(handleElsewhere);
    server.begin();
    dns.start(53, "*", WiFi.softAPIP());
    if (MDNS.begin(WEB_HOSTNAME)) MDNS.addService("http", "tcp", 80);
    for (;;) {
        dns.processNextRequest();
        server.handleClient();
        vTaskDelay(pdMS_TO_TICKS(3));
    }
}

void webBegin() {
    lock = xSemaphoreCreateMutex();
    xTaskCreatePinnedToCore(webTask, "web", 8192, nullptr, 1, nullptr, 0);
}

void webPublish(const TelemetrySnapshot &d, bool linkAlive, const Settings &s, const AlertState &a, const LastSeen &last) {
    if (xSemaphoreTake(lock, 0) != pdTRUE) return; // skip this update rather than wait
    snap = d;
    snapLink = linkAlive;
    snapSettings = s;
    snapAlerts = a;
    snapLast = last;
    xSemaphoreGive(lock);
}

bool webTakeSettings(Settings &s) {
    bool got = false;
    xSemaphoreTake(lock, portMAX_DELAY);
    if (settingsPending) {
        s = pendingSettings;
        settingsPending = false;
        got = true;
    }
    xSemaphoreGive(lock);
    return got;
}

bool webTakeResetMax() {
    bool got = false;
    xSemaphoreTake(lock, portMAX_DELAY);
    got = resetPending;
    resetPending = false;
    xSemaphoreGive(lock);
    return got;
}

#else
void webBegin() {}
void webPublish(const TelemetrySnapshot &, bool, const Settings &, const AlertState &, const LastSeen &) {}
bool webTakeSettings(Settings &) { return false; }
bool webTakeResetMax() { return false; }
#endif
