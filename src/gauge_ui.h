#pragma once
#include <lvgl.h>
#include "telemetry.h"

// One reusable gauge widget for any single-needle instrument (airspeed,
// groundspeed, altitude, ...). What makes each instrument different is
// just a GaugeConfig — the rendering code itself doesn't change.
struct GaugeConfig {
    const char *title;   // shown at top, e.g. "AIRSPEED"
    const char *unit;    // shown next to the numeric readout, e.g. "mph"
    float minVal;        // dial range, in the displayed unit
    float maxVal;
    int tickStep;        // units between ticks
    int majorEvery;      // every Nth tick is labelled
    float scale;         // displayed value = value from getValue() * scale

    // Pulls the value this gauge displays out of a telemetry snapshot.
    // Keeps GaugeUI itself generic — swap this function pointer per
    // instrument rather than writing three near-identical classes.
    using ValueGetter = float (*)(const TelemetrySnapshot &);
    ValueGetter getValue;

    // Says whether that value is currently arriving.
    using ValidGetter = bool (*)(const TelemetrySnapshot &);
    ValidGetter isValid;

    // The highest value so far, NAN if none yet.
    ValueGetter getMax;
};

class GaugeUI {
public:
    void begin(lv_obj_t *parent, const GaugeConfig &cfg);
    // Redraw the dial for a new unit or range (deletes and recreates its widgets).
    void rebuild(const GaugeConfig &cfg);
    // Rebuild only if the range or unit differs from what is drawn.
    void setConfig(const GaugeConfig &cfg);
    // alert turns the number red (an over-limit value).
    void update(const TelemetrySnapshot &data, bool linkAlive, bool alert = false);

private:
    GaugeConfig cfg_;
    lv_obj_t *parent_ = nullptr;
    lv_obj_t *meter_ = nullptr;
    lv_meter_scale_t *scale_ = nullptr;
    lv_meter_indicator_t *needle_ = nullptr;
    lv_meter_indicator_t *maxMark_ = nullptr; // amber mark at the highest value
    lv_obj_t *lblUnit_ = nullptr;
    lv_obj_t *lblMax_ = nullptr;
    lv_obj_t *lblValue_ = nullptr;
    lv_obj_t *lblLinkWarn_ = nullptr;
};
