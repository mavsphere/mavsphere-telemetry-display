#include "gauge_ui.h"
#include <stdio.h>

// Standard aviation-style sweep: 270 degrees of scale with a gap at the
// bottom, needle sweeping clockwise. This is the same layout convention
// LVGL's own meter examples use for a "speedometer" — matches what most
// analog instrument faces look like, nothing custom needed here.
static constexpr int SCALE_ANGLE_RANGE = 270;
static constexpr int SCALE_ROTATION = 135;

void GaugeUI::begin(lv_obj_t *parent, const GaugeConfig &cfg) {
    cfg_ = cfg;

    meter_ = lv_meter_create(parent);
    // Strip the default style first: doing it later would also wipe the size.
    lv_obj_remove_style(meter_, NULL, LV_PART_MAIN);
    lv_obj_set_size(meter_, 232, 232);
    lv_obj_center(meter_);
    lv_obj_set_style_pad_all(meter_, 4, LV_PART_MAIN);
    lv_obj_set_style_bg_color(meter_, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(meter_, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(meter_, LV_RADIUS_CIRCLE, LV_PART_MAIN);

    lv_obj_set_style_text_color(meter_, lv_color_white(), LV_PART_TICKS);
    scale_ = lv_meter_add_scale(meter_);
    // Both ends of the scale get a tick, hence the +1.
    int tickCount = (int)(cfg_.maxVal - cfg_.minVal) / cfg_.tickStep + 1;
    lv_meter_set_scale_ticks(meter_, scale_, tickCount, 2, 8,
                              lv_palette_main(LV_PALETTE_GREY));
    lv_meter_set_scale_major_ticks(meter_, scale_, cfg_.majorEvery,
                                    3, 14, lv_color_white(), 12);
    lv_meter_set_scale_range(meter_, scale_, (int32_t)cfg_.minVal, (int32_t)cfg_.maxVal,
                              SCALE_ANGLE_RANGE, SCALE_ROTATION);

    needle_ = lv_meter_add_needle_line(meter_, scale_, 4,
                                        lv_palette_main(LV_PALETTE_RED), -8);

    // Title, top of the dial face.
    lv_obj_t *lblTitle = lv_label_create(meter_);
    lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblTitle, lv_color_white(), 0);
    lv_label_set_text(lblTitle, cfg_.title);
    lv_obj_align(lblTitle, LV_ALIGN_CENTER, 0, -38);

    // Digital readout, bottom of the dial — a small digital value next to
    // the needle is standard on most modern replica gauges and much
    // faster to read precisely than the needle position alone.
    lblValue_ = lv_label_create(meter_);
    lv_obj_set_style_text_font(lblValue_, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lblValue_, lv_color_white(), 0);
    lv_label_set_text(lblValue_, "--");
    lv_obj_align(lblValue_, LV_ALIGN_BOTTOM_MID, 0, -28);

    lblLinkWarn_ = lv_label_create(parent);
    lv_obj_set_style_text_font(lblLinkWarn_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblLinkWarn_, lv_palette_main(LV_PALETTE_RED), 0);
    lv_label_set_text(lblLinkWarn_, "NO LINK");
    lv_obj_align(lblLinkWarn_, LV_ALIGN_CENTER, 0, 36);
    lv_obj_add_flag(lblLinkWarn_, LV_OBJ_FLAG_HIDDEN);
}

void GaugeUI::update(const TelemetrySnapshot &data, bool linkAlive) {
    bool valid = linkAlive && cfg_.isValid(data);
    float value = valid ? cfg_.getValue(data) : cfg_.minVal;

    // Clamp for the needle so an out-of-range or bad-packet value doesn't
    // slam the needle to a nonsensical position off the dial.
    float clamped = value;
    if (!(clamped >= cfg_.minVal)) clamped = cfg_.minVal; // also catches NaN
    if (clamped > cfg_.maxVal) clamped = cfg_.maxVal;
    lv_meter_set_indicator_value(meter_, needle_, (int32_t)clamped);

    char buf[24];
    if (valid) snprintf(buf, sizeof(buf), "%.0f %s", value, cfg_.unit);
    else       snprintf(buf, sizeof(buf), "-- %s", cfg_.unit);
    lv_label_set_text(lblValue_, buf);

    if (valid) {
        lv_obj_add_flag(lblLinkWarn_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_label_set_text(lblLinkWarn_, linkAlive ? "NO DATA" : "NO LINK");
        lv_obj_clear_flag(lblLinkWarn_, LV_OBJ_FLAG_HIDDEN);
    }
}
