#include "pages_ui.h"
#include "display_config.h"
#include "format.h"
#include <math.h>
#include <stdio.h>

static constexpr float TAPE_MPS = 5.0f;
static constexpr int TAPE_W = 26;
static constexpr int TAPE_H = SCREEN_ROUND ? 150 : 123;

static lv_obj_t *makeLabel(lv_obj_t *parent, const lv_font_t *font, lv_color_t colour) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, colour, 0);
    lv_label_set_text(l, "--");
    return l;
}

static lv_obj_t *makeBox(lv_obj_t *parent, int w, int h, lv_color_t colour) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, colour, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

void VarioUI::begin(lv_obj_t *parent) {
    const int tapeX = SCREEN_ROUND ? 36 : 10;
    const int tapeY = (SCREEN_H - TAPE_H) / 2;
    lv_obj_t *tape = makeBox(parent, TAPE_W, TAPE_H, lv_color_make(40, 44, 52));
    lv_obj_set_pos(tape, tapeX, tapeY);
    bar_ = makeBox(tape, TAPE_W, 0, lv_palette_main(LV_PALETTE_GREEN));
    for (int i = -4; i <= 4; i++) { // a mark every 1 m/s, zero the widest
        lv_obj_t *t = makeBox(parent, i == 0 ? TAPE_W + 12 : 6, i == 0 ? 3 : 1, lv_color_white());
        lv_obj_set_pos(t, i == 0 ? tapeX - 6 : tapeX + TAPE_W + 2, tapeY + TAPE_H / 2 - i * (TAPE_H / 10) - (i == 0 ? 1 : 0));
    }
    const int x = SCREEN_ROUND ? 88 : 66;
    lblTitle_ = makeLabel(parent, &lv_font_montserrat_14, lv_color_white());
    lv_label_set_text(lblTitle_, "VARIO");
    lblClimb_ = makeLabel(parent, &lv_font_montserrat_40, lv_color_white());
    lblUnit_ = makeLabel(parent, &lv_font_montserrat_14, lv_palette_main(LV_PALETTE_GREY));
    lblAlt_ = makeLabel(parent, &lv_font_montserrat_20, lv_color_white());
    lv_obj_set_pos(lblTitle_, x, SCREEN_ROUND ? 56 : 6);
    lv_obj_set_pos(lblClimb_, x, SCREEN_ROUND ? 82 : 30);
    lv_obj_set_pos(lblUnit_, x, SCREEN_ROUND ? 128 : 76);
    lv_obj_set_pos(lblAlt_, x, SCREEN_ROUND ? 158 : 102);
}

void VarioUI::update(const TelemetrySnapshot &d, bool linkAlive, const Settings &s) {
    bool ok = linkAlive && d.climbOk;
    char buf[32];
    float c = ok ? d.climbMps : 0;
    float f = c / TAPE_MPS;
    if (f > 1) f = 1;
    if (f < -1) f = -1;
    int h = (int)(fabsf(f) * (TAPE_H / 2));
    lv_obj_set_size(bar_, TAPE_W, h);
    lv_obj_set_pos(bar_, 0, f >= 0 ? TAPE_H / 2 - h : TAPE_H / 2);
    lv_obj_set_style_bg_color(bar_, lv_palette_main(f >= 0 ? LV_PALETTE_GREEN : LV_PALETTE_ORANGE), 0);

    if (!ok) snprintf(buf, sizeof(buf), "--");
    else if (s.altUnit == ALT_FT) snprintf(buf, sizeof(buf), "%+.0f", c * climbScale(s.altUnit));
    else snprintf(buf, sizeof(buf), "%+.1f", c);
    lv_label_set_text(lblClimb_, buf);
    if (!linkAlive) snprintf(buf, sizeof(buf), "NO LINK");
    else if (!ok) snprintf(buf, sizeof(buf), "NO DATA");
    else snprintf(buf, sizeof(buf), "%s", climbUnitName(s.altUnit));
    lv_label_set_text(lblUnit_, buf);
    lv_obj_set_style_text_color(lblUnit_, lv_palette_main(ok ? LV_PALETTE_GREY : LV_PALETTE_RED), 0);
    if (linkAlive && d.altitudeOk) snprintf(buf, sizeof(buf), "ALT %.0f %s", d.altRelM * altScale(s.altUnit), altUnitName(s.altUnit));
    else snprintf(buf, sizeof(buf), "ALT --");
    lv_label_set_text(lblAlt_, buf);
}

static lv_obj_t *textBlock(lv_obj_t *parent, int roundY, int flatY) {
    lv_obj_t *l = makeLabel(parent, &lv_font_montserrat_14, lv_color_white());
    lv_label_set_recolor(l, true);
    lv_obj_set_style_text_line_space(l, SCREEN_ROUND ? 4 : 0, 0);
    if (SCREEN_ROUND) {
        lv_obj_set_width(l, 200);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(l, LV_ALIGN_TOP_MID, 0, roundY);
    } else {
        lv_obj_align(l, LV_ALIGN_TOP_LEFT, 6, flatY);
    }
    return l;
}

void SummaryUI::begin(lv_obj_t *parent) { label_ = textBlock(parent, 34, 2); }

static void speedText(char *buf, size_t n, float mps, uint8_t unit) {
    if (isnan(mps)) snprintf(buf, n, "--");
    else snprintf(buf, n, "%.0f %s", mps * speedScale(unit), speedUnitName(unit));
}

void SummaryUI::update(const TelemetrySnapshot &d, bool linkAlive, const Settings &s) {
    (void)linkAlive;
    char air[16], gs[16], alt[16], trip[16], far[16], text[320];
    speedText(air, sizeof(air), d.maxAirspeedMps, s.speedUnit);
    speedText(gs, sizeof(gs), d.maxGroundspeedMps, s.speedUnit);
    if (isnan(d.maxAltRelM)) snprintf(alt, sizeof(alt), "--");
    else snprintf(alt, sizeof(alt), "%.0f %s", d.maxAltRelM * altScale(s.altUnit), altUnitName(s.altUnit));
    formatDistance(trip, sizeof(trip), d.havePos ? d.tripM : NAN, s.altUnit);
    formatDistance(far, sizeof(far), d.maxHomeDistM, s.altUnit);
    float up = isnan(d.maxClimbMps) ? 0 : d.maxClimbMps, down = isnan(d.maxSinkMps) ? 0 : d.maxSinkMps;
    snprintf(text, sizeof(text),
             "#FFB000 FLIGHT SUMMARY#\n%s %02u:%02u\nMAX AIR %s\nMAX GND %s\nMAX ALT %s\nTRIP %s\nFARTHEST %s\n"
             "CLIMB +%.*f / -%.*f",
             d.armedKnown ? "TIME" : "MOVING", (unsigned)(d.flightTimeS / 60), (unsigned)(d.flightTimeS % 60),
             air, gs, alt, trip, far,
             s.altUnit == ALT_FT ? 0 : 1, up * climbScale(s.altUnit), s.altUnit == ALT_FT ? 0 : 1, down * climbScale(s.altUnit));
    lv_label_set_text(label_, text);
}

void BatteryUI::begin(lv_obj_t *parent) {
    lblVolts_ = makeLabel(parent, &lv_font_montserrat_40, lv_color_white());
    if (SCREEN_ROUND) lv_obj_align(lblVolts_, LV_ALIGN_TOP_MID, 0, 36);
    else              lv_obj_align(lblVolts_, LV_ALIGN_TOP_LEFT, 6, 2);
    label_ = textBlock(parent, 88, 50);
}

void BatteryUI::update(const TelemetrySnapshot &d, bool linkAlive, const Settings &s, const AlertState &a) {
    (void)s;
    char text[256], cur[16] = "--", used[16] = "--", low[16] = "--", volts[16] = "--";
    bool ok = linkAlive && d.sysOk;
    if (ok && !isnan(d.battV)) snprintf(volts, sizeof(volts), "%.1f V", d.battV);
    lv_label_set_text(lblVolts_, volts);
    lv_obj_set_style_text_color(lblVolts_, a.battery ? lv_palette_main(LV_PALETTE_RED) : lv_color_white(), 0);
    if (SCREEN_ROUND) lv_obj_align(lblVolts_, LV_ALIGN_TOP_MID, 0, 36);

    if (ok && !isnan(d.battA)) snprintf(cur, sizeof(cur), "%.1f A", d.battA);
    if (!isnan(d.battUsedMah)) snprintf(used, sizeof(used), "%.0f mAh", d.battUsedMah);
    if (!isnan(d.battMinV)) snprintf(low, sizeof(low), "%.1f V", d.battMinV);
    int n = 0;
    if (!linkAlive) n += snprintf(text + n, sizeof(text) - n, "#FF4040 NO LINK#\n");
    else if (!d.sysOk) n += snprintf(text + n, sizeof(text) - n, "#FF4040 NO BATTERY DATA#\n");
    else if (d.battPct >= 0) n += snprintf(text + n, sizeof(text) - n, "CHARGE %d%%\n", d.battPct);
    else n += snprintf(text + n, sizeof(text) - n, "CHARGE --\n");
    n += snprintf(text + n, sizeof(text) - n, "CURRENT %s\nUSED %s\nLOWEST %s", cur, used, low);
    if (d.cellCount > 1 && ok) n += snprintf(text + n, sizeof(text) - n, "\n%uS  WEAKEST %.2f V", d.cellCount, d.cellMinV);
    if (!isnan(d.battTempC) && ok) n += snprintf(text + n, sizeof(text) - n, "\nTEMP %.0f C", d.battTempC);
    lv_label_set_text(label_, text);
}
