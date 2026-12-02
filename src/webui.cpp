#include "webui.h"

#if defined(RELAY_WIFI)
#include <WebServer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include "state_json.h"
#include "web_page.h"

static WebServer server(80);
static SemaphoreHandle_t lock;

// Shared state, guarded by `lock`.
static TelemetrySnapshot snap;
static bool snapLink = false;
static Settings snapSettings, pendingSettings;
static AlertState snapAlerts;
static bool settingsPending = false, resetPending = false;

static void handleRoot() {
    server.send_P(200, "text/html", WEB_PAGE);
}

static void handleState() {
    static char json[1100];
    xSemaphoreTake(lock, portMAX_DELAY);
    buildStateJson(json, sizeof(json), snap, snapLink, snapSettings, snapAlerts);
    xSemaphoreGive(lock);
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", json);
}

static void handleSet() {
    xSemaphoreTake(lock, portMAX_DELAY);
    Settings s = settingsPending ? pendingSettings : snapSettings;
    static const char *keys[] = {"su", "au", "os", "aa", "ba", "led", "scr", "bd", "ap"};
    for (const char *k : keys) {
        if (server.hasArg(k)) settingsApply(s, k, server.arg(k).c_str());
    }
    pendingSettings = s;
    settingsPending = true;
    xSemaphoreGive(lock);
    server.send(200, "text/plain", "ok");
}

static void handleResetMax() {
    xSemaphoreTake(lock, portMAX_DELAY);
    resetPending = true;
    xSemaphoreGive(lock);
    server.send(200, "text/plain", "ok");
}

static void webTask(void *) {
    server.on("/", HTTP_GET, handleRoot);
    server.on("/api/state", HTTP_GET, handleState);
    server.on("/api/set", HTTP_POST, handleSet);
    server.on("/api/resetmax", HTTP_POST, handleResetMax);
    server.onNotFound([]() { server.send(404, "text/plain", "not found"); });
    server.begin();
    for (;;) {
        server.handleClient();
        vTaskDelay(pdMS_TO_TICKS(3));
    }
}

void webBegin() {
    lock = xSemaphoreCreateMutex();
    xTaskCreatePinnedToCore(webTask, "web", 8192, nullptr, 1, nullptr, 0);
}

void webPublish(const TelemetrySnapshot &d, bool linkAlive, const Settings &s, const AlertState &a) {
    if (xSemaphoreTake(lock, 0) != pdTRUE) return; // skip this update rather than wait
    snap = d;
    snapLink = linkAlive;
    snapSettings = s;
    snapAlerts = a;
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
void webPublish(const TelemetrySnapshot &, bool, const Settings &, const AlertState &) {}
bool webTakeSettings(Settings &) { return false; }
bool webTakeResetMax() { return false; }
#endif
