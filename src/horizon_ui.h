#pragma once
#include <lvgl.h>
#include "mavlink_link.h"
#include "settings.h"
#include "alerts.h"
#include "display_config.h"

class HorizonUI {
public:
    // Call once after lv_init() / display driver registration.
    void begin(lv_obj_t *parent);

    // Call whenever you have a fresh telemetry snapshot to render.
    // Cheap enough to call every loop iteration if you prefer — it only
    // redraws the canvas, no allocation.
    void update(const TelemetrySnapshot &data, bool linkAlive, const Settings &s, const AlertState &alerts);

private:
    lv_obj_t *canvas_ = nullptr;
    lv_obj_t *lblAirspeed_ = nullptr;
    lv_obj_t *lblAlt_ = nullptr;
    lv_obj_t *lblAirspeedUnit_ = nullptr;
    lv_obj_t *lblAltUnit_ = nullptr;
    lv_obj_t *lblLinkWarn_ = nullptr;

    // Canvas pixel buffer (RGB565, SCREEN_W x SCREEN_H) — heap-allocated once
    // in begin() and kept for the program's lifetime.
    static lv_color_t *canvasBuf_;

    void drawHorizon(float rollDeg, float pitchDeg);
};
