#pragma once
#include <lvgl.h>
#include "mavlink_link.h"
#include "settings.h"

// A text page: mode, battery, GPS, radio link, climb rate, distance to home
// and flight time.
class StatusUI {
public:
    void begin(lv_obj_t *parent);
    void update(const TelemetrySnapshot &d, bool linkAlive, const Settings &s);

private:
    lv_obj_t *label_ = nullptr;
};
