#pragma once
#include <lvgl.h>
#include "telemetry.h"
#include "settings.h"
#include "alerts.h"

// Vario: a climb-rate tape (zero in the middle, +/-5 m/s), the rate as a number
// and the height.
class VarioUI {
public:
    void begin(lv_obj_t *parent);
    void update(const TelemetrySnapshot &d, bool linkAlive, const Settings &s);

private:
    lv_obj_t *bar_ = nullptr;
    lv_obj_t *lblTitle_ = nullptr;
    lv_obj_t *lblClimb_ = nullptr;
    lv_obj_t *lblUnit_ = nullptr;
    lv_obj_t *lblAlt_ = nullptr;
};

// Flight summary: maximums, time and distance. Stays readable after the link
// drops, so it can be checked after landing.
class SummaryUI {
public:
    void begin(lv_obj_t *parent);
    void update(const TelemetrySnapshot &d, bool linkAlive, const Settings &s);

private:
    lv_obj_t *label_ = nullptr;
};

// Battery detail: voltage, charge, current, capacity used, lowest voltage and
// cells where the source sends them.
class BatteryUI {
public:
    void begin(lv_obj_t *parent);
    void update(const TelemetrySnapshot &d, bool linkAlive, const Settings &s, const AlertState &a);

private:
    lv_obj_t *lblVolts_ = nullptr;
    lv_obj_t *label_ = nullptr;
};
