#include "status_ui.h"
#include "display_config.h"
#include "format.h"
#include <stdio.h>

// LVGL recolor: "#rrggbb text#" colours that text.
#define RED   "#FF4040 "
#define GREEN "#40E060 "
#define AMBER "#FFB000 "
#define END   "#"

void StatusUI::begin(lv_obj_t *parent) {
    label_ = lv_label_create(parent);
    lv_label_set_recolor(label_, true);
    lv_obj_set_style_text_font(label_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(label_, lv_color_white(), 0);
    lv_obj_set_style_text_line_space(label_, SCREEN_ROUND ? 5 : 1, 0);
    lv_label_set_text(label_, "--");
    if (SCREEN_ROUND) {
        lv_obj_set_width(label_, 190);
        lv_obj_set_style_text_align(label_, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(label_, LV_ALIGN_TOP_MID, 0, 34);
    } else {
        lv_obj_align(label_, LV_ALIGN_TOP_LEFT, 6, 2);
    }
}

static const char *gpsFixName(uint8_t f) {
    switch (f) {
        case 0: return "NO GPS";
        case 1: return "NO FIX";
        case 2: return "2D";
        case 3: return "3D";
        case 4: return "DGPS";
        case 5: return "RTK FLT";
        case 6: return "RTK FIX";
        default: return "?";
    }
}

void StatusUI::update(const TelemetrySnapshot &d, bool linkAlive, const Settings &s, const AlertState &a) {
    char text[320];
    char line[64];
    int n = 0;

    if (!linkAlive) {
        snprintf(text, sizeof(text), RED "NO LINK" END "\n\nwaiting for the\nflight controller\nor GPS data");
        lv_label_set_text(label_, text);
        return;
    }

    bool gpsOnly = d.source == SRC_NMEA && !d.heartbeatOk;

    // Mode and arming (a bare GPS module has neither)
    if (gpsOnly) {
        n += snprintf(text + n, sizeof(text) - n, AMBER "GPS ONLY" END "  no autopilot\n");
    } else if (d.modeText[0]) {
        n += snprintf(text + n, sizeof(text) - n, "MODE %s  %s\n", d.modeText,
                      !d.armedKnown ? "" : d.armed ? GREEN "ARMED" END : AMBER "DISARMED" END);
    } else {
        n += snprintf(text + n, sizeof(text) - n, "%s\n", sourceName(d.source));
    }

    // Battery
    if (d.sysOk && !isnan(d.battV)) {
        char pct[12] = "";
        if (d.battPct >= 0) snprintf(pct, sizeof(pct), " %d%%", d.battPct);
        snprintf(line, sizeof(line), "%.1fV%s", d.battV, pct);
        n += snprintf(text + n, sizeof(text) - n, "BATT %s%s%s\n", a.battery ? RED : "", line, a.battery ? END : "");
    } else {
        n += snprintf(text + n, sizeof(text) - n, "BATT --\n");
    }

    // GPS
    if (a.gpsLost) {
        n += snprintf(text + n, sizeof(text) - n, RED "GPS LOST" END "\n");
    } else if (d.gpsOk || (gpsOnly && d.haveGps)) {
        if (d.sats != 255) n += snprintf(text + n, sizeof(text) - n, "GPS %s  %u sat\n", gpsFixName(d.gpsFix), d.sats);
        else               n += snprintf(text + n, sizeof(text) - n, "GPS %s\n", gpsFixName(d.gpsFix));
    } else {
        n += snprintf(text + n, sizeof(text) - n, "GPS --\n");
    }

    // Radio link quality
    if (d.radioOk && d.rssiPct >= 0) {
        if (d.remRssiPct >= 0) snprintf(line, sizeof(line), "RADIO %d%%  REM %d%%", d.rssiPct, d.remRssiPct);
        else                   snprintf(line, sizeof(line), "RADIO %d%%", d.rssiPct);
        n += snprintf(text + n, sizeof(text) - n, "%s%s%s\n", a.linkWeak ? RED : "", line, a.linkWeak ? END : "");
    } else {
        n += snprintf(text + n, sizeof(text) - n, "RADIO --\n");
    }

    // Climb rate, in the altitude unit (m/s or ft/min)
    if (d.climbOk) {
        n += snprintf(text + n, sizeof(text) - n, "CLIMB %+.*f %s\n", s.altUnit == ALT_FT ? 0 : 1, // whole ft/min
                      d.climbMps * climbScale(s.altUnit), climbUnitName(s.altUnit));
    } else {
        n += snprintf(text + n, sizeof(text) - n, "CLIMB --\n");
    }

    // Distance and bearing to home (direction from the aircraft, true north)
    if (d.homeSet && !isnan(d.homeDistM)) {
        char dist[16];
        formatDistance(dist, sizeof(dist), d.homeDistM, s.altUnit);
        n += snprintf(text + n, sizeof(text) - n, "HOME %s  %03.0f\xC2\xB0\n", dist, d.homeBearingDeg);
    } else {
        n += snprintf(text + n, sizeof(text) - n, "HOME --\n");
    }

    // Time since arming, or time moving if the source can't say
    n += snprintf(text + n, sizeof(text) - n, "%s %02u:%02u", d.armedKnown ? "TIME" : "MOVING",
                  (unsigned)(d.flightTimeS / 60), (unsigned)(d.flightTimeS % 60));
    lv_label_set_text(label_, text);
}
