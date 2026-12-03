#include "find_ui.h"
#include "display_config.h"
#include "format.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static constexpr int RING_R = SCREEN_ROUND ? 38 : 40;
static constexpr int QR_SIZE = SCREEN_ROUND ? 128 : 116;
static constexpr float AT_HOME_M = 5;          // closer than this has no useful direction
static constexpr uint32_t QR_LIVE_MS = 10000; // don't redraw a code someone is scanning

static lv_obj_t *label(lv_obj_t *parent, const lv_font_t *font, lv_color_t colour) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, colour, 0);
    lv_label_set_text(l, "");
    return l;
}

// Round screens centre everything; flat ones use a column from x.
static void place(lv_obj_t *l, int y, int flatX, int flatY) {
    if (SCREEN_ROUND) {
        lv_obj_set_width(l, 200);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    } else {
        lv_obj_align(l, LV_ALIGN_TOP_LEFT, flatX, flatY);
    }
}

void FindUI::begin(lv_obj_t *parent) {
    const int cx = SCREEN_ROUND ? SCREEN_W / 2 : 46;
    const int cy = SCREEN_ROUND ? 80 : SCREEN_H / 2 + 4;
    ring_ = lv_obj_create(parent);
    lv_obj_remove_style_all(ring_);
    lv_obj_set_size(ring_, RING_R * 2, RING_R * 2);
    lv_obj_set_pos(ring_, cx - RING_R, cy - RING_R);
    lv_obj_set_style_radius(ring_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(ring_, 2, 0);
    lv_obj_set_style_border_color(ring_, lv_palette_darken(LV_PALETTE_GREY, 2), 0);
    lv_obj_clear_flag(ring_, LV_OBJ_FLAG_SCROLLABLE);

    line_ = lv_line_create(ring_);
    lv_obj_set_pos(line_, -2, -2); // the ring's border
    lv_obj_set_style_line_width(line_, 6, 0);
    lv_obj_set_style_line_rounded(line_, true, 0);

    lblTop_ = label(parent, &lv_font_montserrat_12, lv_palette_main(LV_PALETTE_GREY));
    lv_obj_set_width(lblTop_, 50);
    lv_obj_set_style_text_align(lblTop_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(lblTop_, cx - 25, cy - RING_R - 16);

    lblTitle_ = label(parent, &lv_font_montserrat_14, lv_color_white());
    place(lblTitle_, SCREEN_ROUND ? 10 : 0, 100, 4);
    lblDist_ = label(parent, &lv_font_montserrat_28, lv_color_white());
    place(lblDist_, 121, 100, 24);
    lblInfo_ = label(parent, &lv_font_montserrat_14, lv_color_white());
    lv_obj_set_style_text_line_space(lblInfo_, 0, 0);
    place(lblInfo_, 154, 100, 60);
    lblPos_ = label(parent, &lv_font_montserrat_12, lv_palette_main(LV_PALETTE_CYAN));
    place(lblPos_, 190, 100, 100);
}

void FindUI::arrow(float deg) {
    if (isnan(deg)) {
        lv_obj_add_flag(line_, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_clear_flag(line_, LV_OBJ_FLAG_HIDDEN);
    float a = deg * (float)(3.14159265 / 180.0);
    float s = sinf(a), c = cosf(a);
    auto pt = [&](float along, float across) {
        lv_point_t p;
        p.x = (lv_coord_t)lroundf(RING_R + s * along + c * across);
        p.y = (lv_coord_t)lroundf(RING_R - c * along + s * across);
        return p;
    };
    const float tip = RING_R - 8;
    points_[0] = pt(-tip, 0);
    points_[1] = pt(tip, 0);
    points_[2] = pt(tip - 18, -14);
    points_[3] = pt(tip, 0);
    points_[4] = pt(tip - 18, 14);
    lv_line_set_points(line_, points_, 5);
    lv_obj_invalidate(ring_);
}

void FindUI::update(const TelemetrySnapshot &d, bool linkAlive, const LastSeen &last, const Settings &s) {
    char title[24], dist[24] = "--", info[64] = "", pos[40] = "", top[8] = "";
    float angle = NAN;
    lv_color_t colour = lv_color_white();
    lv_color_t arrowColour = lv_palette_main(LV_PALETTE_GREEN);
    bool live = linkAlive && d.havePos && d.posOk;

    if (live) {
        snprintf(pos, sizeof(pos), "%.5f, %.5f", d.latE7 * 1e-7, d.lonE7 * 1e-7);
        if (d.homeSet) {
            snprintf(title, sizeof(title), "HOME");
            formatDistance(dist, sizeof(dist), d.homeDistM, s.altUnit);
            bool nose = headingUsable(d);
            angle = nose ? fmodf(d.homeBearingDeg - d.hdgDeg + 360.0f, 360.0f) : d.homeBearingDeg;
            snprintf(top, sizeof(top), nose ? "NOSE" : "N");
            snprintf(info, sizeof(info), "%s %03.0f to home", compassPoint(d.homeBearingDeg), d.homeBearingDeg);
            if (d.homeDistM < AT_HOME_M) {
                angle = NAN;
                top[0] = 0;
                snprintf(info, sizeof(info), "at home");
            }
        } else {
            snprintf(title, sizeof(title), "POSITION");
            snprintf(info, sizeof(info), "no home yet");
        }
    } else if (last.valid) {
        snprintf(title, sizeof(title), "%s", last.lost ? "LAST SEEN" : linkAlive ? "NO GPS: LAST" : last.saved ? "SAVED" : "LAST FLIGHT");
        colour = lv_palette_main(LV_PALETTE_RED);
        arrowColour = lv_palette_main(LV_PALETTE_ORANGE);
        snprintf(pos, sizeof(pos), "%.5f, %.5f", last.latE7 * 1e-7, last.lonE7 * 1e-7);
        char height[16], age[16];
        snprintf(height, sizeof(height), "%.0f %s up", last.altRelM * altScale(s.altUnit), altUnitName(s.altUnit));
        if (last.saved) {
            snprintf(age, sizeof(age), "earlier");
        } else {
            uint32_t sec = (millis() - last.seenMs) / 1000;
            if (sec < 3600) snprintf(age, sizeof(age), "%u:%02u ago", (unsigned)(sec / 60), (unsigned)(sec % 60));
            else            snprintf(age, sizeof(age), "%uh ago", (unsigned)(sec / 3600));
        }
        if (last.homeSet) {
            float m, brg;
            geoVector(last.homeLatE7, last.homeLonE7, last.latE7, last.lonE7, m, brg);
            formatDistance(dist, sizeof(dist), m, s.altUnit);
            angle = brg;
            snprintf(top, sizeof(top), "N");
            snprintf(info, sizeof(info), "%s %03.0f from home\n%s  %s", compassPoint(brg), brg, age, height);
        } else {
            snprintf(info, sizeof(info), "no home\n%s  %s", age, height);
        }
    } else {
        snprintf(title, sizeof(title), "FIND");
        snprintf(info, sizeof(info), linkAlive ? "no position" : "nothing saved");
    }

    lv_label_set_text(lblTitle_, title);
    lv_obj_set_style_text_color(lblTitle_, colour, 0);
    lv_label_set_text(lblDist_, dist);
    lv_label_set_text(lblInfo_, info);
    lv_label_set_text(lblPos_, pos);
    lv_label_set_text(lblTop_, top);
    lv_obj_set_style_line_color(line_, arrowColour, 0);
    arrow(angle);
}

void MapUI::begin(lv_obj_t *parent) {
    qr_ = lv_qrcode_create(parent, QR_SIZE, lv_color_black(), lv_color_white());
    lv_obj_set_style_border_color(qr_, lv_color_white(), 0); // the quiet zone scanners need
    lv_obj_set_style_border_width(qr_, 6, 0);
    if (SCREEN_ROUND) lv_obj_align(qr_, LV_ALIGN_CENTER, 0, 0);
    else              lv_obj_align(qr_, LV_ALIGN_LEFT_MID, 3, 0);
    lblTitle_ = label(parent, &lv_font_montserrat_14, lv_color_white());
    place(lblTitle_, 24, 138, 12);
    lblPos_ = label(parent, &lv_font_montserrat_12, lv_palette_main(LV_PALETTE_CYAN));
    place(lblPos_, 195, 138, 52);
    lv_obj_add_flag(qr_, LV_OBJ_FLAG_HIDDEN);
}

void MapUI::update(const TelemetrySnapshot &d, bool linkAlive, const LastSeen &last) {
    bool live = linkAlive && d.havePos && d.posOk;
    if (!live && !last.valid) {
        lv_obj_add_flag(qr_, LV_OBJ_FLAG_HIDDEN);
        url_[0] = 0;
        kind_ = 0;
        lv_label_set_text(lblTitle_, "MAP");
        lv_label_set_text(lblPos_, "no position");
        return;
    }
    int32_t lat = live ? d.latE7 : last.latE7;
    int32_t lon = live ? d.lonE7 : last.lonE7;
    uint8_t kind = live ? 1 : last.lost ? 2 : 3;
    char url[sizeof(url_)];
    snprintf(url, sizeof(url), "https://maps.google.com/?q=%.5f,%.5f", lat * 1e-7, lon * 1e-7);

    if (strcmp(url, url_) != 0 && (kind != kind_ || !url_[0] || millis() - drawnMs_ >= QR_LIVE_MS)) {
        strcpy(url_, url);
        drawnMs_ = millis();
        lv_qrcode_update(qr_, url_, strlen(url_));
        lv_obj_clear_flag(qr_, LV_OBJ_FLAG_HIDDEN);
    }
    kind_ = kind;
    lv_label_set_text(lblTitle_, live ? (SCREEN_ROUND ? "MAP: NOW" : "MAP\nNOW")
                                      : last.lost ? (SCREEN_ROUND ? "MAP: LAST SEEN" : "MAP\nLAST SEEN")
                                                  : (SCREEN_ROUND ? "MAP: SAVED" : "MAP\nSAVED"));
    char pos[40];
    snprintf(pos, sizeof(pos), SCREEN_ROUND ? "%.5f, %.5f" : "%.5f\n%.5f", lat * 1e-7, lon * 1e-7);
    lv_label_set_text(lblPos_, pos);
}
