#include "horizon_ui.h"
#include <math.h>
#include <stdio.h>

lv_color_t HorizonUI::canvasBuf_[240 * 240];

// ---- Tuning constants -------------------------------------------------
// How many pixels the horizon line shifts per degree of pitch. Bigger =
// more sensitive display (horizon moves further for the same pitch
// change) but clips to sky/ground-only sooner at extreme pitch. 4.0
// gives a usable range of roughly +/-30 deg before the horizon line runs
// off the visible disc, which suits gentle glider/trainer flying.
// Increase for more resolution near level flight, decrease for more
// range if you fly more aggressively.
static constexpr float PITCH_PX_PER_DEG = 4.0f;

// A right bank must tilt the horizon anticlockwise (right-hand end up).
// Still bench-test by hand-tilting the airframe before flying: if the FC or
// its mounting reports roll the other way, set this to 1.
static constexpr float ROLL_SIGN = -1.0f;

static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

static const uint16_t COLOR_SKY    = rgb565(0x4A, 0x90, 0xE2);  // light blue
static const uint16_t COLOR_GROUND = rgb565(0x8B, 0x5A, 0x2B);  // tan/brown
static const uint16_t COLOR_LINE   = rgb565(0xFF, 0xFF, 0xFF);  // horizon line
static const uint16_t COLOR_BEZEL  = rgb565(0x00, 0x00, 0x00);  // outside disc
static const uint16_t COLOR_MARKER = rgb565(0xFF, 0xD5, 0x00);  // fixed aircraft symbol

void HorizonUI::begin(lv_obj_t *parent) {
    canvas_ = lv_canvas_create(parent);
    lv_canvas_set_buffer(canvas_, canvasBuf_, 240, 240, LV_IMG_CF_TRUE_COLOR);
    lv_obj_center(canvas_);

    // Airspeed readout, left side.
    lblAirspeed_ = lv_label_create(parent);
    lv_obj_set_style_text_font(lblAirspeed_, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(lblAirspeed_, lv_color_white(), 0);
    lv_label_set_text(lblAirspeed_, "-- m/s");
    lv_obj_align(lblAirspeed_, LV_ALIGN_LEFT_MID, 14, 0);

    // Altitude readout, right side.
    lblAlt_ = lv_label_create(parent);
    lv_obj_set_style_text_font(lblAlt_, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(lblAlt_, lv_color_white(), 0);
    lv_label_set_text(lblAlt_, "-- m");
    lv_obj_align(lblAlt_, LV_ALIGN_RIGHT_MID, -14, 0);

    // "No link" warning, hidden until we detect stale/no telemetry.
    lblLinkWarn_ = lv_label_create(parent);
    lv_obj_set_style_text_font(lblLinkWarn_, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lblLinkWarn_, lv_palette_main(LV_PALETTE_RED), 0);
    lv_label_set_text(lblLinkWarn_, "NO LINK");
    lv_obj_align(lblLinkWarn_, LV_ALIGN_TOP_MID, 0, 18);
    lv_obj_add_flag(lblLinkWarn_, LV_OBJ_FLAG_HIDDEN);
}

void HorizonUI::drawHorizon(float rollDeg, float pitchDeg) {
    const int cx = 120, cy = 120;
    const int radius = 118; // slightly inset from 120 so the bezel ring is visible

    float theta = ROLL_SIGN * rollDeg * (float)M_PI / 180.0f;
    float ct = cosf(theta), st = sinf(theta);
    float horizonY = pitchDeg * PITCH_PX_PER_DEG; // in the level (unrotated) frame

    for (int y = 0; y < 240; y++) {
        int dy = y - cy;
        uint16_t *row = (uint16_t *)&canvasBuf_[y * 240];

        for (int x = 0; x < 240; x++) {
            int dx = x - cx;

            if (dx * dx + dy * dy > radius * radius) {
                row[x] = COLOR_BEZEL;
                continue;
            }

            // Rotate this screen point back into the "level" background
            // frame so we can test it against a flat horizon line there.
            float xr = dx * ct + dy * st;
            float yr = -dx * st + dy * ct;
            (void)xr; // only the y-component matters for a flat horizon

            if (fabsf(yr - horizonY) < 1.5f) {
                row[x] = COLOR_LINE; // horizon boundary line itself
            } else if (yr > horizonY) {
                row[x] = COLOR_GROUND;
            } else {
                row[x] = COLOR_SKY;
            }
        }
    }

    // Fixed aircraft reference symbol — does NOT rotate with roll, stays
    // put so you're reading roll/pitch of the background relative to it.
    for (int i = -14; i <= 14; i++) {
        if (cx + i >= 0 && cx + i < 240) {
            ((uint16_t *)&canvasBuf_[cy * 240])[cx + i] = COLOR_MARKER;
        }
    }
    for (int i = -4; i <= 4; i++) {
        if (cy + i >= 0 && cy + i < 240) {
            ((uint16_t *)&canvasBuf_[(cy + i) * 240])[cx] = COLOR_MARKER;
        }
    }

    lv_obj_invalidate(canvas_);
}

void HorizonUI::update(const TelemetrySnapshot &data, bool linkAlive) {
    bool attitudeOk = linkAlive && data.attitudeOk;

    // With no attitude data, draw level and say so, never a frozen bank angle.
    drawHorizon(attitudeOk ? data.rollDeg : 0.0f, attitudeOk ? data.pitchDeg : 0.0f);

    char buf[24];
    if (linkAlive && data.vfrHudOk) snprintf(buf, sizeof(buf), "%.0f m/s", data.airspeedMps);
    else                            snprintf(buf, sizeof(buf), "--");
    lv_label_set_text(lblAirspeed_, buf);
    lv_obj_align(lblAirspeed_, LV_ALIGN_LEFT_MID, 14, -22);

    // Height above the arm point.
    if (linkAlive && data.positionOk) snprintf(buf, sizeof(buf), "%.0f m", data.altRelM);
    else                              snprintf(buf, sizeof(buf), "--");
    lv_label_set_text(lblAlt_, buf);
    lv_obj_align(lblAlt_, LV_ALIGN_RIGHT_MID, -14, -22);

    if (attitudeOk) {
        lv_obj_add_flag(lblLinkWarn_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_label_set_text(lblLinkWarn_, linkAlive ? "NO ATTITUDE" : "NO LINK");
        lv_obj_align(lblLinkWarn_, LV_ALIGN_TOP_MID, 0, 18);
        lv_obj_clear_flag(lblLinkWarn_, LV_OBJ_FLAG_HIDDEN);
    }
}
