#include "gauge_ui.h"
#include "display_config.h"
#include <math.h>
#include <stdio.h>

// 270 degrees of scale with the gap at the bottom, sweeping clockwise.
static constexpr int SCALE_ANGLE_RANGE = 270;
static constexpr int SCALE_ROTATION = 135;

static lv_color_t amber() { return lv_palette_main(LV_PALETTE_AMBER); }

// Two layouts, same widgets:
//   round 240x240: one big dial, number and max inside it
//   240x135:       a smaller dial on the left, big number and max on the right
void GaugeUI::begin(lv_obj_t *parent, const GaugeConfig &cfg) {
    cfg_ = cfg;
    parent_ = parent;
    lblUnit_ = nullptr;
    const int dial = SCREEN_ROUND ? 232 : 127;

    meter_ = lv_meter_create(parent);
    // Strip the default style first: doing it later would also wipe the size.
    lv_obj_remove_style(meter_, NULL, LV_PART_MAIN);
    lv_obj_set_size(meter_, dial, dial);
    if (SCREEN_ROUND) lv_obj_center(meter_);
    else              lv_obj_align(meter_, LV_ALIGN_LEFT_MID, 3, 0);
    lv_obj_set_style_pad_all(meter_, 4, LV_PART_MAIN);
    lv_obj_set_style_bg_color(meter_, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(meter_, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(meter_, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_text_color(meter_, lv_color_white(), LV_PART_TICKS);
    lv_obj_set_style_text_font(meter_, SCREEN_ROUND ? &lv_font_montserrat_14 : &lv_font_montserrat_12,
                               LV_PART_TICKS);

    scale_ = lv_meter_add_scale(meter_);
    // Both ends of the scale get a tick, hence the +1.
    int tickCount = (int)(cfg_.maxVal - cfg_.minVal) / cfg_.tickStep + 1;
    lv_meter_set_scale_ticks(meter_, scale_, tickCount, 2, SCREEN_ROUND ? 8 : 5,
                             lv_palette_main(LV_PALETTE_GREY));
    lv_meter_set_scale_major_ticks(meter_, scale_, cfg_.majorEvery, 3, SCREEN_ROUND ? 14 : 9,
                                   lv_color_white(), SCREEN_ROUND ? 12 : 6);
    lv_meter_set_scale_range(meter_, scale_, (int32_t)cfg_.minVal, (int32_t)cfg_.maxVal,
                             SCALE_ANGLE_RANGE, SCALE_ROTATION);

    // Drawn in this order: the max mark first, so the needle sits on top.
    maxMark_ = lv_meter_add_arc(meter_, scale_, SCREEN_ROUND ? 6 : 4, amber(), 0);
    needle_ = lv_meter_add_needle_line(meter_, scale_, SCREEN_ROUND ? 4 : 3,
                                       lv_palette_main(LV_PALETTE_RED), -8);

    lv_obj_t *lblTitle = lv_label_create(SCREEN_ROUND ? meter_ : parent);
    lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblTitle, lv_color_white(), 0);
    lv_label_set_text(lblTitle, cfg_.title);

    lblValue_ = lv_label_create(SCREEN_ROUND ? meter_ : parent);
    lv_obj_set_style_text_color(lblValue_, lv_color_white(), 0);
    lv_label_set_text(lblValue_, "--");

    lblMax_ = lv_label_create(SCREEN_ROUND ? meter_ : parent);
    lv_obj_set_style_text_color(lblMax_, amber(), 0);
    lv_label_set_text(lblMax_, "MAX --");

    lblLinkWarn_ = lv_label_create(SCREEN_ROUND ? meter_ : parent);
    lv_obj_set_style_text_font(lblLinkWarn_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblLinkWarn_, lv_palette_main(LV_PALETTE_RED), 0);
    lv_label_set_text(lblLinkWarn_, "NO LINK");
    lv_obj_add_flag(lblLinkWarn_, LV_OBJ_FLAG_HIDDEN);

    if (SCREEN_ROUND) {
        // The unit sits in the number's text; nothing separate.
        lv_obj_set_style_text_font(lblValue_, &lv_font_montserrat_20, 0);
        lv_obj_set_style_text_font(lblMax_, &lv_font_montserrat_14, 0);
        lv_obj_align(lblTitle, LV_ALIGN_CENTER, 0, -38);
        lv_obj_align(lblValue_, LV_ALIGN_BOTTOM_MID, 0, -46);
        lv_obj_align(lblMax_, LV_ALIGN_BOTTOM_MID, 0, -24);
        lv_obj_align(lblLinkWarn_, LV_ALIGN_CENTER, 0, -64);
    } else {
        const int x = 140; // right-hand column
        lv_obj_set_style_text_font(lblValue_, &lv_font_montserrat_40, 0);
        lv_obj_set_style_text_font(lblMax_, &lv_font_montserrat_20, 0);
        lv_obj_align(lblTitle, LV_ALIGN_TOP_LEFT, x, 4);
        lv_obj_align(lblValue_, LV_ALIGN_TOP_LEFT, x, 22);
        lblUnit_ = lv_label_create(parent);
        lv_obj_set_style_text_font(lblUnit_, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(lblUnit_, lv_palette_main(LV_PALETTE_GREY), 0);
        lv_label_set_text(lblUnit_, cfg_.unit);
        lv_obj_align(lblUnit_, LV_ALIGN_TOP_LEFT, x, 72);
        lv_obj_align(lblLinkWarn_, LV_ALIGN_TOP_LEFT, x, 72); // takes the unit's place
        lv_obj_align(lblMax_, LV_ALIGN_TOP_LEFT, x, 102);
    }
}

void GaugeUI::rebuild(const GaugeConfig &cfg) {
    lv_obj_clean(parent_); // removes the old meter and labels
    begin(parent_, cfg);
}

void GaugeUI::setConfig(const GaugeConfig &cfg) {
    if (cfg.maxVal != cfg_.maxVal || cfg.tickStep != cfg_.tickStep || cfg.unit != cfg_.unit) rebuild(cfg);
}

void GaugeUI::update(const TelemetrySnapshot &data, bool linkAlive, bool alert) {
    bool valid = linkAlive && cfg_.isValid(data);
    float value = valid ? cfg_.getValue(data) * cfg_.scale : cfg_.minVal;

    // Clamp for the needle so an out-of-range or bad-packet value doesn't
    // slam the needle to a nonsensical position off the dial.
    float clamped = value;
    if (!(clamped >= cfg_.minVal)) clamped = cfg_.minVal; // also catches NaN
    if (clamped > cfg_.maxVal) clamped = cfg_.maxVal;
    lv_meter_set_indicator_value(meter_, needle_, (int32_t)clamped);

    char buf[24];
    if (SCREEN_ROUND) {
        if (valid) snprintf(buf, sizeof(buf), "%.0f %s", value, cfg_.unit);
        else       snprintf(buf, sizeof(buf), "-- %s", cfg_.unit);
    } else {
        if (valid) snprintf(buf, sizeof(buf), "%.0f", value);
        else       snprintf(buf, sizeof(buf), "--");
    }
    lv_label_set_text(lblValue_, buf);
    lv_obj_set_style_text_color(lblValue_, alert ? lv_palette_main(LV_PALETTE_RED) : lv_color_white(), 0);

    // Max: kept even when the link drops. A short amber mark on the scale.
    float mx = cfg_.getMax(data) * cfg_.scale;
    if (isnan(mx)) {
        lv_meter_set_indicator_start_value(meter_, maxMark_, (int32_t)cfg_.minVal);
        lv_meter_set_indicator_end_value(meter_, maxMark_, (int32_t)cfg_.minVal);
        snprintf(buf, sizeof(buf), "MAX --");
    } else {
        float m = mx < cfg_.minVal ? cfg_.minVal : (mx > cfg_.maxVal ? cfg_.maxVal : mx);
        float span = (cfg_.maxVal - cfg_.minVal) / 40.0f;
        float end = m + span > cfg_.maxVal ? cfg_.maxVal : m + span;
        lv_meter_set_indicator_start_value(meter_, maxMark_, (int32_t)m);
        lv_meter_set_indicator_end_value(meter_, maxMark_, (int32_t)end);
        if (SCREEN_ROUND) snprintf(buf, sizeof(buf), "MAX %.0f %s", mx, cfg_.unit);
        else              snprintf(buf, sizeof(buf), "MAX %.0f", mx);
    }
    lv_label_set_text(lblMax_, buf);

    if (valid) {
        lv_obj_add_flag(lblLinkWarn_, LV_OBJ_FLAG_HIDDEN);
        if (lblUnit_) lv_obj_clear_flag(lblUnit_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_label_set_text(lblLinkWarn_, linkAlive ? "NO DATA" : "NO LINK");
        lv_obj_clear_flag(lblLinkWarn_, LV_OBJ_FLAG_HIDDEN);
        if (lblUnit_) lv_obj_add_flag(lblUnit_, LV_OBJ_FLAG_HIDDEN);
    }
}
