#include "config_ui.h"
#include "display_config.h"
#include "ranges.h"
#include "flight_log.h"
#include "touch_layout.h"
#include <esp_system.h>
#include <math.h>
#include <stdio.h>

enum ConfigItem : uint8_t {
    CI_SPEED, CI_ALT, CI_SPEEDRANGE, CI_ALTRANGE,
    CI_OVERSPEED, CI_ALTALERT, CI_MINHEIGHT, CI_BATT, CI_BATTV, CI_MAH, CI_SIGNAL, CI_GPSLOST,
    CI_LED, CI_BUZZER, CI_VARIOBEEP, CI_SCREEN, CI_PAGES, CI_AUTOFIND, CI_PROTOCOL, CI_BAUD, CI_STREAMS,
    CI_RESETMAX, CI_INFO, CI_WIFIPASS, CI_WEBLOCK, CI_UPDATE, CI_LOG, CI_LOGERASE, CI_BACK, CI_EXIT,
    CI_G_DISPLAY, CI_G_ALERTS, CI_G_LIGHTS, CI_G_RADIO, CI_G_SYSTEM, CI_COUNT
};

static const char *ITEM_NAMES[CI_COUNT] = {
    "Speed units", "Altitude units", "Speed dial max", "Altitude dial max",
    "Overspeed alert", "Altitude alert", "Min height alert", "Low battery alert", "Low voltage alert",
    "Used mAh alert", "Weak signal alert", "GPS lost alert",
    "LED strip", "Buzzer / vibration", "Vario tones", "Screen brightness", "Extra pages", "Auto find page", "Protocol", "Radio baud rate",
    "Ask for streams",
    "Reset max values", "Wi-Fi & system info",
    "Wi-Fi password", "Web settings lock", "Firmware update", "Flight log", "Erase flight log", "Back", "Save & exit",
    "Display", "Alerts", "Lights & sound", "Radio", "System",
};

// ---- The menu: a top level of groups, each ending in "Back" -----------------
static const uint8_t TOP_ITEMS[] = {CI_G_DISPLAY, CI_G_ALERTS, CI_G_LIGHTS, CI_G_RADIO, CI_G_SYSTEM, CI_RESETMAX, CI_EXIT};
static const uint8_t DISPLAY_ITEMS[] = {CI_SPEED, CI_ALT, CI_SPEEDRANGE, CI_ALTRANGE, CI_SCREEN, CI_PAGES, CI_AUTOFIND, CI_BACK};
static const uint8_t ALERT_ITEMS[] = {CI_OVERSPEED, CI_ALTALERT, CI_MINHEIGHT, CI_BATT, CI_BATTV, CI_MAH, CI_SIGNAL, CI_GPSLOST, CI_BACK};
static const uint8_t LIGHT_ITEMS[] = {CI_LED, CI_BUZZER, CI_VARIOBEEP, CI_BACK};
static const uint8_t RADIO_ITEMS[] = {CI_PROTOCOL, CI_BAUD, CI_STREAMS, CI_BACK};
static const uint8_t SYSTEM_ITEMS[] = {CI_INFO, CI_WIFIPASS, CI_WEBLOCK, CI_UPDATE, CI_LOG, CI_LOGERASE, CI_BACK};

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

struct MenuList {
    const char *title;
    const uint8_t *items;
    uint8_t count;
};
// 0 is the top level; the groups follow in CI_G_ order.
static const MenuList MENUS[] = {
    {"SETTINGS", TOP_ITEMS, ARRAY_LEN(TOP_ITEMS)},
    {"DISPLAY", DISPLAY_ITEMS, ARRAY_LEN(DISPLAY_ITEMS)},
    {"ALERTS", ALERT_ITEMS, ARRAY_LEN(ALERT_ITEMS)},
    {"LIGHTS", LIGHT_ITEMS, ARRAY_LEN(LIGHT_ITEMS)},
    {"RADIO", RADIO_ITEMS, ARRAY_LEN(RADIO_ITEMS)},
    {"SYSTEM", SYSTEM_ITEMS, ARRAY_LEN(SYSTEM_ITEMS)},
};

// Pack voltages worth warning at, for 2S to 6S (3.3 to 3.7 V a cell).
static const float VOLT_STEPS[] = {6.6f, 7.0f, 7.4f, 9.9f, 10.5f, 11.1f, 13.2f, 14.0f, 14.8f, 16.5f, 17.5f, 18.5f, 19.8f, 21.0f, 22.2f};
static const float MAH_STEPS[] = {250, 500, 750, 1000, 1300, 1500, 1800, 2000, 2500, 3000, 3500, 4000, 5000, 6000, 8000, 10000};
// Minimum height steps in the displayed unit.
static constexpr float MIN_STEP_M = 5, MIN_MAX_M = 100, MIN_STEP_FT = 20, MIN_MAX_FT = 300;

// Only a relay has a network and a web page to protect; only a unit wired to
// the radio has anything to ask it with.
static bool shown(uint8_t item) {
#if !defined(RELAY_WIFI)
    if (item == CI_WIFIPASS || item == CI_WEBLOCK) return false;
#endif
#if defined(TELEMETRY_VIA_WIFI) || defined(TELEMETRY_VIA_ESPNOW)
    if (item == CI_STREAMS) return false;
#endif
    (void)item;
    return true;
}

// The highest overspeed / ceiling threshold the menu offers: the standard dial,
// or a bigger fixed one.
static float alertMax(float rangeSi, float scale, float standard) {
    float v = rangeSi > 0 ? floorf(rangeSi * scale + 0.5f) : 0;
    return v > standard ? v : standard;
}

// A drawn button. Taps are matched against the same rectangle by touchui::zoneAt,
// so this is only the picture. Returns its label.
static lv_obj_t *makeButton(lv_obj_t *parent, const touchui::Rect &r, const char *text) {
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_pos(b, r.x, r.y);
    lv_obj_set_size(b, r.w, r.h);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(b, lv_palette_darken(LV_PALETTE_GREY, 3), 0);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_border_color(b, lv_palette_main(LV_PALETTE_CYAN), 0);
    lv_obj_set_style_radius(b, 14, 0);
    lv_obj_t *l = lv_label_create(b);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(l, lv_color_white(), 0);
    lv_label_set_text(l, text);
    lv_obj_center(l);
    return l;
}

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

    if (SCREEN_ROUND && INPUT_HAS_TOUCH) {
        // Touch layout: the middle is the value, with big buttons below it
        // (see touch_layout.h). No hint line: the buttons say what they do.
        lv_obj_set_width(lblInfo_, 190);
        lv_obj_set_style_text_align(lblInfo_, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_width(lblName_, 190);
        lv_obj_set_style_text_align(lblName_, LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_long_mode(lblName_, LV_LABEL_LONG_CLIP);
        lv_obj_align(lblTitle_, LV_ALIGN_TOP_MID, 0, 22);
        lv_obj_align(lblName_, LV_ALIGN_TOP_MID, 0, 44);
        lv_obj_align(lblValue_, LV_ALIGN_TOP_MID, 0, 80);
        lv_obj_align(lblInfo_, LV_ALIGN_TOP_MID, 0, 72);
        lv_obj_add_flag(lblHint_, LV_OBJ_FLAG_HIDDEN);
        makeButton(parent, touchui::PREV_BTN, LV_SYMBOL_LEFT);
        makeButton(parent, touchui::NEXT_BTN, LV_SYMBOL_RIGHT);
        lblBack_ = makeButton(parent, touchui::BACK_BTN, "Back");
    } else if (SCREEN_ROUND) {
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
    } else {
        lv_obj_align(lblTitle_, LV_ALIGN_TOP_LEFT, 6, 3);
        lv_obj_align(lblName_, LV_ALIGN_TOP_LEFT, 6, 20);
        lv_obj_align(lblValue_, LV_ALIGN_TOP_LEFT, 6, 50);
        lv_obj_align(lblInfo_, LV_ALIGN_TOP_LEFT, 6, 44);
        lv_obj_align(lblHint_, LV_ALIGN_BOTTOM_LEFT, 6, -3);
    }
}

void ConfigUI::open(const Settings &s) {
    menu_ = 0;
    pos_ = topPos_ = 0;
    item_ = MENUS[0].items[0];
    infoPage_ = 0;
    doneUntilMs_ = 0;
    confirmUpdate_ = false;
    refusal_ = nullptr;
    confirmErase_ = false;
    eraseText_ = nullptr;
    render(s);
}

static void onOff(char *buf, size_t n, float si, float scale, const char *unit) {
    if (si <= 0) snprintf(buf, n, "Off");
    else         snprintf(buf, n, "%.0f %s", si * scale, unit);
}

static void rangeText(char *buf, size_t n, float setting, const DialRange &r, const char *unit) {
    if (setting == 0)     snprintf(buf, n, "Std %.0f %s", r.max, unit);
    else if (setting < 0) snprintf(buf, n, "Auto");
    else                  snprintf(buf, n, "%.0f %s", r.max, unit);
}

void ConfigUI::render(const Settings &s) {
    char buf[200];
    const MenuList &m = MENUS[menu_];
    int position = 0, count = 0;
    for (uint8_t i = 0; i < m.count; i++) {
        if (!shown(m.items[i])) continue;
        count++;
        if (i <= pos_) position++;
    }
    snprintf(buf, sizeof(buf), "%s  %d/%d", m.title, position, count);
    lv_label_set_text(lblTitle_, buf);
    lv_label_set_text(lblName_, ITEM_NAMES[item_]);
    if (lblBack_) {
        lv_label_set_text(lblBack_, menu_ ? "Back" : "Save");
        lv_obj_center(lblBack_);
    }
    if (SCREEN_ROUND) lv_label_set_text(lblHint_, menu_ ? "tap: change   hold: next\nhold 3 s: groups"
                                                       : "tap: select   hold: next\nhold 3 s: save & exit");
    else              lv_label_set_text(lblHint_, menu_ ? "A:change  B:next  hold B:groups"
                                                       : "A:open  B:next  hold B:save");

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
        case CI_SPEEDRANGE: rangeText(buf, sizeof(buf), s.speedRange, speedDialRange(s, NAN), speedUnitName(s.speedUnit)); break;
        case CI_ALTRANGE:   rangeText(buf, sizeof(buf), s.altRange, altDialRange(s, NAN), altUnitName(s.altUnit)); break;
        case CI_MINHEIGHT:  onOff(buf, sizeof(buf), s.minAltM, altScale(s.altUnit), altUnitName(s.altUnit)); break;
        case CI_BATTV:
            if (s.battAlertV <= 0) snprintf(buf, sizeof(buf), "Off");
            else                   snprintf(buf, sizeof(buf), "below %.1fV", s.battAlertV);
            break;
        case CI_MAH:
            if (s.mahAlert == 0) snprintf(buf, sizeof(buf), "Off");
            else                 snprintf(buf, sizeof(buf), "%u mAh", s.mahAlert);
            break;
        case CI_SIGNAL:
            if (s.linkAlertPct == 0) snprintf(buf, sizeof(buf), "Off");
            else                     snprintf(buf, sizeof(buf), "below %u%%", s.linkAlertPct);
            break;
        case CI_GPSLOST:   snprintf(buf, sizeof(buf), s.gpsAlert ? "On" : "Off"); break;
        case CI_BUZZER:    snprintf(buf, sizeof(buf), s.buzzer ? "On" : "Off"); break;
        case CI_VARIOBEEP: snprintf(buf, sizeof(buf), s.varioBeep ? "On" : "Off"); break;
        case CI_PAGES:     snprintf(buf, sizeof(buf), s.extraPages ? "On" : "Off"); break;
        case CI_AUTOFIND:  snprintf(buf, sizeof(buf), s.autoFind ? "On" : "Off"); break;
        case CI_PROTOCOL:  snprintf(buf, sizeof(buf), "%s", sourceName(s.protocol)); break;
        case CI_BAUD:      snprintf(buf, sizeof(buf), "%lu", (unsigned long)BAUD_RATES[s.baudIdx]); break;
        case CI_WIFIPASS:  // show a short one, so it can be typed into a phone
            snprintf(buf, sizeof(buf), "%s", !s.apPass[0] ? "Off" : strlen(s.apPass) <= 10 ? s.apPass : "On"); break;
        case CI_WEBLOCK:   snprintf(buf, sizeof(buf), s.webLock ? "Locked" : "Off"); break;
        case CI_UPDATE:    snprintf(buf, sizeof(buf), "%s", refusal_ ? refusal_ : confirmUpdate_ ? "Press again" : "Start"); break;
        case CI_STREAMS:   snprintf(buf, sizeof(buf), s.askStreams ? "On" : "Off"); break;
        case CI_LOG: {
            static const char *n[LOG_MODE_COUNT] = {"Off", "Flights", "Always"};
            snprintf(buf, sizeof(buf), "%s", !flightLog.available() ? "No space" : n[s.flightLog % LOG_MODE_COUNT]); break;
        }
        case CI_LOGERASE:  snprintf(buf, sizeof(buf), "%s", eraseText_ ? eraseText_ : confirmErase_ ? "Press again" : "Start"); break;
        case CI_G_DISPLAY: case CI_G_ALERTS: case CI_G_LIGHTS: case CI_G_RADIO: case CI_G_SYSTEM:
                           snprintf(buf, sizeof(buf), INPUT_HAS_SECOND_BUTTON ? "A: open" : "Tap: open"); break;
        case CI_BACK:      snprintf(buf, sizeof(buf), INPUT_HAS_SECOND_BUTTON ? "Press A" : "Tap"); break;
        case CI_RESETMAX:
            snprintf(buf, sizeof(buf), millis() < doneUntilMs_ ? "Done" : "Press to reset");
            break;
        default:           snprintf(buf, sizeof(buf), "Press to save"); break;
    }
    lv_label_set_text(lblValue_, buf);
}

void ConfigUI::goUp() {
    menu_ = 0;
    pos_ = topPos_;
    item_ = MENUS[0].items[pos_];
    infoPage_ = 0;
    confirmUpdate_ = false;
    refusal_ = nullptr;
    confirmErase_ = false;
    eraseText_ = nullptr;
}

// Items that do something rather than hold a value. A swipe never triggers
// these; only a deliberate tap does.
static bool isAction(uint8_t item) {
    switch (item) {
        case CI_RESETMAX: case CI_UPDATE: case CI_LOGERASE: case CI_BACK: case CI_EXIT:
        case CI_G_DISPLAY: case CI_G_ALERTS: case CI_G_LIGHTS: case CI_G_RADIO: case CI_G_SYSTEM:
            return true;
        default:
            return false;
    }
}

void ConfigUI::step(int d) {
    const MenuList &m = MENUS[menu_];
    do { pos_ = (uint8_t)((pos_ + m.count + d) % m.count); } while (!shown(m.items[pos_]));
    item_ = m.items[pos_];
    confirmUpdate_ = false;
    refusal_ = nullptr;
    confirmErase_ = false;
    eraseText_ = nullptr;
    infoPage_ = 0;
}

ConfigOutcome ConfigUI::handle(const InputEvent &ev, Settings &s) {
    ConfigOutcome out;
    int dir = 0;
    bool next = false;
    bool prev = false;
    bool hold = false; // the long hold: up from a group, out from the top

    if (INPUT_HAS_TOUCH && ev.fromTouch()) {
        switch (ev.type) {
            case PressType::SWIPE_UP:    next = true; break;   // the list moves up to the next item
            case PressType::SWIPE_DOWN:  prev = true; break;
            case PressType::SWIPE_RIGHT: dir = +1;    break;
            case PressType::SWIPE_LEFT:  dir = -1;    break;
            case PressType::VLONG:       hold = true; break;   // the old 3 s hold still goes back
            case PressType::SHORT:
                switch (touchui::zoneAt(ev.x, ev.y)) {
                    case touchui::ZONE_PREV:  prev = true; break;
                    case touchui::ZONE_NEXT:  next = true; break;
                    case touchui::ZONE_BACK:  hold = true; break;
                    default:                  dir = +1;    break;
                }
                break;
            default: break; // a LONG press does nothing here: too easy to do by accident
        }
    } else if (INPUT_HAS_SECOND_BUTTON) {
        if (ev.button == 0) {
            if (ev.type == PressType::SHORT) next = true;
            else hold = true;                           // B long
        } else {
            if (ev.type == PressType::SHORT) dir = +1;  // A short: change
            else if (ev.type == PressType::LONG) dir = -1; // A long: change back
        }
    } else {
        if (ev.type == PressType::SHORT) dir = +1;
        else if (ev.type == PressType::LONG) next = true;
        else if (ev.type == PressType::VLONG) hold = true;
    }

    if (hold) {
        if (menu_) goUp();
        else       out.exit = true;
    }

    if (next) step(+1);
    if (prev) step(-1);
    if (dir != 0 && ev.fromTouch() && ev.type != PressType::SHORT && isAction(item_)) dir = 0;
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
                                                speedStep(s.speedUnit),
                                                alertMax(s.speedRange, speedScale(s.speedUnit), speedGaugeMax(s.speedUnit)), dir);
                out.changed = true; break;
            case CI_ALTALERT:
                s.altAlertM = cycleThreshold(s.altAlertM, altScale(s.altUnit),
                                             altStep(s.altUnit),
                                             alertMax(s.altRange, altScale(s.altUnit), altGaugeMax(s.altUnit)), dir);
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
            case CI_SPEEDRANGE: {
                size_t n; const DialRange *t = speedRanges(s.speedUnit, n);
                s.speedRange = cycleRange(s.speedRange, speedScale(s.speedUnit), t, n, dir);
                out.changed = true; break;
            }
            case CI_ALTRANGE: {
                size_t n; const DialRange *t = altRanges(s.altUnit, n);
                s.altRange = cycleRange(s.altRange, altScale(s.altUnit), t, n, dir);
                out.changed = true; break;
            }
            case CI_MINHEIGHT: {
                bool ft = s.altUnit == ALT_FT;
                s.minAltM = cycleThreshold(s.minAltM, altScale(s.altUnit), ft ? MIN_STEP_FT : MIN_STEP_M,
                                           ft ? MIN_MAX_FT : MIN_MAX_M, dir);
                out.changed = true; break;
            }
            case CI_BATTV:
                s.battAlertV = cycleList(s.battAlertV, VOLT_STEPS, ARRAY_LEN(VOLT_STEPS), dir);
                out.changed = true; break;
            case CI_MAH:
                s.mahAlert = (uint16_t)cycleList(s.mahAlert, MAH_STEPS, ARRAY_LEN(MAH_STEPS), dir);
                out.changed = true; break;
            case CI_SIGNAL:
                s.linkAlertPct = cycleLink(s.linkAlertPct, dir);
                out.changed = true; break;
            case CI_GPSLOST:   s.gpsAlert = !s.gpsAlert; out.changed = true; break;
            case CI_BUZZER:    s.buzzer = !s.buzzer; out.changed = true; break;
            case CI_VARIOBEEP: s.varioBeep = !s.varioBeep; out.changed = true; break;
            case CI_PAGES:     s.extraPages = !s.extraPages; out.changed = true; break;
            case CI_AUTOFIND:  s.autoFind = !s.autoFind; out.changed = true; break;
            case CI_PROTOCOL:
                s.protocol = (uint8_t)((s.protocol + SRC_COUNT + dir) % SRC_COUNT);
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
            case CI_WIFIPASS: // a random one; the web page can set your own
                if (s.apPass[0]) s.apPass[0] = 0;
                else snprintf(s.apPass, sizeof(s.apPass), "%08lu", (unsigned long)(esp_random() % 100000000UL));
                out.changed = true; break;
            case CI_WEBLOCK:  s.webLock = !s.webLock; out.changed = true; break;
            case CI_UPDATE:   // asks twice: it stops the instruments
                refusal_ = nullptr;
                if (confirmUpdate_) out.startUpdate = true;
                confirmUpdate_ = !confirmUpdate_;
                break;
            case CI_LOG:
                s.flightLog = (uint8_t)((s.flightLog + LOG_MODE_COUNT + dir) % LOG_MODE_COUNT);
                out.changed = true; break;
            case CI_LOGERASE: // asks twice: there is no undo
                eraseText_ = nullptr;
                if (confirmErase_) out.eraseLog = true;
                confirmErase_ = !confirmErase_;
                break;
            case CI_STREAMS:  s.askStreams = !s.askStreams; out.changed = true; break;
            case CI_G_DISPLAY: case CI_G_ALERTS: case CI_G_LIGHTS: case CI_G_RADIO: case CI_G_SYSTEM:
                topPos_ = pos_;
                menu_ = (uint8_t)(item_ - CI_G_DISPLAY + 1);
                pos_ = 0;
                item_ = MENUS[menu_].items[0];
                break;
            case CI_BACK:
                goUp();
                break;
            case CI_EXIT:
                out.exit = true; break;
        }
    }
    render(s);
    return out;
}

void ConfigUI::refuseUpdate(const Settings &s, const char *why) {
    refusal_ = why;
    confirmUpdate_ = false;
    render(s);
}

void ConfigUI::eraseResult(const Settings &s, const char *text) {
    eraseText_ = text;
    confirmErase_ = false;
    render(s);
}

void ConfigUI::tick(const Settings &s) {
    if (item_ == CI_INFO || item_ == CI_RESETMAX) render(s);
}
