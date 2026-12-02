#include "config_ui.h"
#include "display_config.h"
#include <stdio.h>

enum ConfigItem : uint8_t {
    CI_SPEED, CI_ALT, CI_OVERSPEED, CI_ALTALERT, CI_BATT, CI_LED, CI_SCREEN, CI_BAUD,
    CI_RESETMAX, CI_INFO, CI_EXIT, CI_COUNT
};

static const char *ITEM_NAMES[CI_COUNT] = {
    "Speed units", "Altitude units", "Overspeed alert", "Altitude alert",
    "Low battery alert", "LED strip", "Screen brightness", "Radio baud rate", "Reset max values",
    "Wi-Fi & system info", "Save & exit",
};

void ConfigUI::begin(lv_obj_t *parent, InfoProvider info) {
    info_ = info;

    lblTitle_ = lv_label_create(parent);
    lv_obj_set_style_text_font(lblTitle_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblTitle_, lv_palette_main(LV_PALETTE_GREY), 0);

    lblName_ = lv_label_create(parent);
    lv_obj_set_style_text_font(lblName_, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lblName_, lv_color_white(), 0);

    lblValue_ = lv_label_create(parent);
    lv_obj_set_style_text_font(lblValue_, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(lblValue_, lv_palette_main(LV_PALETTE_CYAN), 0);

    lblInfo_ = lv_label_create(parent);
    lv_obj_set_style_text_font(lblInfo_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblInfo_, lv_palette_main(LV_PALETTE_CYAN), 0);

    lblHint_ = lv_label_create(parent);
    lv_obj_set_style_text_font(lblHint_, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lblHint_, lv_palette_main(LV_PALETTE_GREY), 0);

    if (SCREEN_ROUND) {
        lv_obj_set_width(lblHint_, 170);
        lv_obj_set_style_text_align(lblHint_, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_width(lblInfo_, 190);
        lv_obj_set_style_text_align(lblInfo_, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_width(lblName_, 190);
        lv_obj_set_style_text_align(lblName_, LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_long_mode(lblName_, LV_LABEL_LONG_CLIP);
        lv_obj_align(lblTitle_, LV_ALIGN_TOP_MID, 0, 30);
        lv_obj_align(lblName_, LV_ALIGN_TOP_MID, 0, 52);
        lv_obj_align(lblValue_, LV_ALIGN_TOP_MID, 0, 92);
        lv_obj_align(lblInfo_, LV_ALIGN_TOP_MID, 0, 84);
        lv_obj_align(lblHint_, LV_ALIGN_BOTTOM_MID, 0, -28);
        lv_label_set_text(lblHint_, "tap: change   hold: next\nhold 3 s: save & exit");
    } else {
        lv_obj_align(lblTitle_, LV_ALIGN_TOP_LEFT, 6, 3);
        lv_obj_align(lblName_, LV_ALIGN_TOP_LEFT, 6, 20);
        lv_obj_align(lblValue_, LV_ALIGN_TOP_LEFT, 6, 50);
        lv_obj_align(lblInfo_, LV_ALIGN_TOP_LEFT, 6, 44);
        lv_obj_align(lblHint_, LV_ALIGN_BOTTOM_LEFT, 6, -3);
        lv_label_set_text(lblHint_, "A:change  B:next  hold B:save");
    }
}

void ConfigUI::open(const Settings &s) {
    item_ = 0;
    infoPage_ = 0;
    doneUntilMs_ = 0;
    render(s);
}

static void onOff(char *buf, size_t n, float si, float scale, const char *unit) {
    if (si <= 0) snprintf(buf, n, "Off");
    else         snprintf(buf, n, "%.0f %s", si * scale, unit);
}

void ConfigUI::render(const Settings &s) {
    char buf[200];
    snprintf(buf, sizeof(buf), "SETTINGS  %d/%d", item_ + 1, (int)CI_COUNT);
    lv_label_set_text(lblTitle_, buf);
    lv_label_set_text(lblName_, ITEM_NAMES[item_]);

    bool showInfo = item_ == CI_INFO;
    if (showInfo) {
        lv_obj_clear_flag(lblInfo_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(lblValue_, LV_OBJ_FLAG_HIDDEN);
        if (info_) info_(infoPage_, buf, sizeof(buf)); else buf[0] = 0;
        lv_label_set_text(lblInfo_, buf);
        return;
    }
    lv_obj_add_flag(lblInfo_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(lblValue_, LV_OBJ_FLAG_HIDDEN);

    switch (item_) {
        case CI_SPEED:     snprintf(buf, sizeof(buf), "%s", speedUnitName(s.speedUnit)); break;
        case CI_ALT:       snprintf(buf, sizeof(buf), "%s", altUnitName(s.altUnit)); break;
        case CI_OVERSPEED: onOff(buf, sizeof(buf), s.overspeedMps, speedScale(s.speedUnit), speedUnitName(s.speedUnit)); break;
        case CI_ALTALERT:  onOff(buf, sizeof(buf), s.altAlertM, altScale(s.altUnit), altUnitName(s.altUnit)); break;
        case CI_BATT:
            if (s.battAlertPct == 0) snprintf(buf, sizeof(buf), "Off");
            else                     snprintf(buf, sizeof(buf), "below %u%%", s.battAlertPct);
            break;
        case CI_LED:
            if (s.ledLevel == 0) snprintf(buf, sizeof(buf), "Off");
            else                 snprintf(buf, sizeof(buf), "Level %u", s.ledLevel);
            break;
        case CI_SCREEN:    snprintf(buf, sizeof(buf), "Level %u", s.screenLevel); break;
        case CI_BAUD:      snprintf(buf, sizeof(buf), "%lu", (unsigned long)BAUD_RATES[s.baudIdx]); break;
        case CI_RESETMAX:
            snprintf(buf, sizeof(buf), millis() < doneUntilMs_ ? "Done" : "Press to reset");
            break;
        default:           snprintf(buf, sizeof(buf), "Press to save"); break;
    }
    lv_label_set_text(lblValue_, buf);
}

ConfigOutcome ConfigUI::handle(const InputEvent &ev, Settings &s) {
    ConfigOutcome out;
    int dir = 0;
    bool next = false;

    if (INPUT_HAS_SECOND_BUTTON) {
        if (ev.button == 0) {
            if (ev.type == PressType::SHORT) next = true;
            else out.exit = true;                       // B long: save and exit
        } else {
            if (ev.type == PressType::SHORT) dir = +1;  // A short: change
            else if (ev.type == PressType::LONG) dir = -1; // A long: change back
        }
    } else {
        if (ev.type == PressType::SHORT) dir = +1;
        else if (ev.type == PressType::LONG) next = true;
        else if (ev.type == PressType::VLONG) out.exit = true;
    }

    if (next) {
        item_ = (item_ + 1) % CI_COUNT;
        infoPage_ = 0;
    }
    if (dir != 0) {
        switch (item_) {
            case CI_SPEED:
                s.speedUnit = (s.speedUnit + SPD_UNIT_COUNT + dir) % SPD_UNIT_COUNT;
                out.changed = true; break;
            case CI_ALT:
                s.altUnit = (s.altUnit + ALT_UNIT_COUNT + dir) % ALT_UNIT_COUNT;
                out.changed = true; break;
            case CI_OVERSPEED:
                s.overspeedMps = cycleThreshold(s.overspeedMps, speedScale(s.speedUnit),
                                                speedStep(s.speedUnit), speedGaugeMax(s.speedUnit), dir);
                out.changed = true; break;
            case CI_ALTALERT:
                s.altAlertM = cycleThreshold(s.altAlertM, altScale(s.altUnit),
                                             altStep(s.altUnit), altGaugeMax(s.altUnit), dir);
                out.changed = true; break;
            case CI_BATT:
                s.battAlertPct = cycleBattery(s.battAlertPct, dir);
                out.changed = true; break;
            case CI_LED:
                s.ledLevel = (s.ledLevel + 6 + dir) % 6;
                out.changed = true; break;
            case CI_SCREEN:
                s.screenLevel = (uint8_t)((s.screenLevel - 1 + 5 + dir) % 5 + 1);
                out.changed = true; break;
            case CI_BAUD:
                s.baudIdx = cycleBaud(s.baudIdx, dir);
                out.changed = true; break;
            case CI_RESETMAX:
                out.resetMax = true;
                doneUntilMs_ = millis() + 1500;
                break;
            case CI_INFO:
                infoPage_ = (infoPage_ + 1) % CONFIG_INFO_PAGES;
                break;
            case CI_EXIT:
                out.exit = true; break;
        }
    }
    render(s);
    return out;
}

void ConfigUI::tick(const Settings &s) {
    if (item_ == CI_INFO || item_ == CI_RESETMAX) render(s);
}
