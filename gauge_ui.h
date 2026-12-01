#pragma once
#include <lvgl.h>
#include "mavlink_link.h"

// One reusable gauge widget for any single-needle instrument (airspeed,
// groundspeed, altitude, ...). What makes each instrument different is
// just a GaugeConfig — the rendering code itself doesn't change.
struct GaugeConfig {
    const char *title;   // shown at top, e.g. "AIRSPEED"
    const char *unit;    // shown next to the numeric readout, e.g. "m/s"
    float minVal;
    float maxVal;
    int majorTickStep;   // labeled tick every N units, e.g. 20
    int minorTicksTotal; // total tick count around the full scale

    // Pulls the value this gauge displays out of a telemetry snapshot.
    // Keeps GaugeUI itself generic — swap this function pointer per
    // instrument rather than writing three near-identical classes.
    using ValueGetter = float (*)(const TelemetrySnapshot &);
    ValueGetter getValue;
};

class GaugeUI {
public:
    void begin(const GaugeConfig &cfg);
    void update(const TelemetrySnapshot &data, bool linkAlive);

private:
    GaugeConfig cfg_;
    lv_obj_t *meter_ = nullptr;
    lv_meter_scale_t *scale_ = nullptr;
    lv_meter_indicator_t *needle_ = nullptr;
    lv_obj_t *lblValue_ = nullptr;
    lv_obj_t *lblLinkWarn_ = nullptr;
};
