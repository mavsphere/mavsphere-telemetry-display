#pragma once
#include <lvgl.h>
#include "telemetry.h"
#include "settings.h"
#include "alerts.h"

// A text page: mode, battery, GPS, radio link, climb rate, distance to home
// and flight time.
class StatusUI {
public:
    void begin(lv_obj_t *parent);
    void update(const TelemetrySnapshot &d, bool linkAlive, const Settings &s, const AlertState &a);

private:
    lv_obj_t *label_ = nullptr;
};
