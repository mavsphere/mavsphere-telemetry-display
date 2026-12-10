#include "horizon_ui.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "display_config.h"

lv_color_t *HorizonUI::canvasBuf_ = nullptr;

// ---- Tuning constants -------------------------------------------------
// Pixels the horizon shifts per degree of pitch: the screen shows about
// +/-30 degrees before the line runs off. Raise it for more resolution near
// level flight, lower it for more range.
static constexpr float PITCH_PX_PER_DEG = SCREEN_H / 60.0f;

// A right bank must tilt the horizon anticlockwise (right-hand end up).
// Still bench-test by hand-tilting the airframe before flying: if the FC or
// its mounting reports roll the other way, set this to 1.
static constexpr float ROLL_SIGN = -1.0f;

static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

// The S032 is a plain ESP32 with a 240x240 horizon: 115 KB as RGB565, too much
// beside Wi-Fi. There the canvas is 8-bit indexed (one byte a pixel, with a
// 256-entry palette in front of the pixels), which is 58 KB. The other boards
// draw RGB565 as before.
#if defined(DISPLAY_S032)
  #define HORIZON_INDEXED 1
#else
  #define HORIZON_INDEXED 0
#endif

#if HORIZON_INDEXED
typedef uint8_t px_t;
static constexpr px_t COLOR_SKY = 0, COLOR_GROUND = 1, COLOR_LINE = 2, COLOR_BEZEL = 3, COLOR_MARKER = 4;
static constexpr size_t PALETTE_BYTES = 256 * 4;
static constexpr size_t CANVAS_BYTES = PALETTE_BYTES + (size_t)SCREEN_W * SCREEN_H;
static inline px_t *pixels(lv_color_t *buf) { return (px_t *)buf + PALETTE_BYTES; }
#else
typedef uint16_t px_t;
static const px_t COLOR_SKY    = rgb565(0x4A, 0x90, 0xE2);  // light blue
static const px_t COLOR_GROUND = rgb565(0x8B, 0x5A, 0x2B);  // tan/brown
static const px_t COLOR_LINE   = rgb565(0xFF, 0xFF, 0xFF);  // horizon line
static const px_t COLOR_BEZEL  = rgb565(0x00, 0x00, 0x00);  // outside disc
static const px_t COLOR_MARKER = rgb565(0xFF, 0xD5, 0x00);  // fixed aircraft symbol
static constexpr size_t CANVAS_BYTES = sizeof(lv_color_t) * SCREEN_W * SCREEN_H;
static inline px_t *pixels(lv_color_t *buf) { return (px_t *)buf; }
#endif

void HorizonUI::begin(lv_obj_t *parent) {
    // Heap, not static: a static 240x135 buffer (65 KB) overflows the classic
    // ESP32's 124 KB static DRAM limit. Heap can use the rest of the RAM.
    if (!canvasBuf_) {
        canvasBuf_ = (lv_color_t *)malloc(CANVAS_BYTES);
    }
    canvas_ = lv_canvas_create(parent);
#if HORIZON_INDEXED
    lv_canvas_set_buffer(canvas_, canvasBuf_, SCREEN_W, SCREEN_H, LV_IMG_CF_INDEXED_8BIT);
    lv_canvas_set_palette(canvas_, COLOR_SKY,    lv_color_make(0x4A, 0x90, 0xE2));
    lv_canvas_set_palette(canvas_, COLOR_GROUND, lv_color_make(0x8B, 0x5A, 0x2B));
    lv_canvas_set_palette(canvas_, COLOR_LINE,   lv_color_make(0xFF, 0xFF, 0xFF));
    lv_canvas_set_palette(canvas_, COLOR_BEZEL,  lv_color_make(0x00, 0x00, 0x00));
    lv_canvas_set_palette(canvas_, COLOR_MARKER, lv_color_make(0xFF, 0xD5, 0x00));
#else
    lv_canvas_set_buffer(canvas_, canvasBuf_, SCREEN_W, SCREEN_H, LV_IMG_CF_TRUE_COLOR);
#endif
    lv_obj_center(canvas_);

    // Airspeed readout, left side.
    lblAirspeed_ = lv_label_create(parent);
    lv_obj_set_style_text_font(lblAirspeed_, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(lblAirspeed_, lv_color_white(), 0);
    lv_label_set_text(lblAirspeed_, "--");
    lv_obj_align(lblAirspeed_, LV_ALIGN_LEFT_MID, 14, -22);
    lblAirspeedUnit_ = lv_label_create(parent);
    lv_obj_set_style_text_font(lblAirspeedUnit_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblAirspeedUnit_, lv_color_white(), 0);
    lv_label_set_text(lblAirspeedUnit_, "m/s");
    lv_obj_align(lblAirspeedUnit_, LV_ALIGN_LEFT_MID, 14, 4);

    // Altitude readout, right side.
    lblAlt_ = lv_label_create(parent);
    lv_obj_set_style_text_font(lblAlt_, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(lblAlt_, lv_color_white(), 0);
    lv_label_set_text(lblAlt_, "--");
    lv_obj_align(lblAlt_, LV_ALIGN_RIGHT_MID, -14, -22);
    lblAltUnit_ = lv_label_create(parent);
    lv_obj_set_style_text_font(lblAltUnit_, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lblAltUnit_, lv_color_white(), 0);
    lv_label_set_text(lblAltUnit_, "m");
    lv_obj_align(lblAltUnit_, LV_ALIGN_RIGHT_MID, -14, 4);

    // "No link" warning, hidden until we detect stale/no telemetry.
    lblLinkWarn_ = lv_label_create(parent);
    lv_obj_set_style_text_font(lblLinkWarn_, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(lblLinkWarn_, lv_palette_main(LV_PALETTE_RED), 0);
    lv_label_set_text(lblLinkWarn_, "NO LINK");
    lv_obj_align(lblLinkWarn_, LV_ALIGN_TOP_MID, 0, 18);
    lv_obj_add_flag(lblLinkWarn_, LV_OBJ_FLAG_HIDDEN);
}

void HorizonUI::drawHorizon(float rollDeg, float pitchDeg) {
    const int cx = SCREEN_W / 2, cy = SCREEN_H / 2;
    const int radius = SCREEN_W / 2 - 2; // round screens only: leaves the bezel ring visible

    float theta = ROLL_SIGN * rollDeg * (float)M_PI / 180.0f;
    float ct = cosf(theta), st = sinf(theta);
    float horizonY = pitchDeg * PITCH_PX_PER_DEG; // in the level (unrotated) frame

    px_t *const px = pixels(canvasBuf_);
    for (int y = 0; y < SCREEN_H; y++) {
        int dy = y - cy;
        px_t *row = px + y * SCREEN_W;

        for (int x = 0; x < SCREEN_W; x++) {
            int dx = x - cx;

            if (SCREEN_ROUND && dx * dx + dy * dy > radius * radius) {
                row[x] = COLOR_BEZEL;
                continue;
            }

            // Rotate this screen point back into the level frame, then
            // test it against a flat horizon line there.
            float yr = -dx * st + dy * ct;

            if (fabsf(yr - horizonY) < 1.5f) {
                row[x] = COLOR_LINE; // horizon boundary line itself
            } else if (yr > horizonY) {
                row[x] = COLOR_GROUND;
            } else {
                row[x] = COLOR_SKY;
            }
        }
    }

    // Fixed aircraft symbol: it does not rotate, so you read the background
    // against it.
    for (int i = -14; i <= 14; i++) {
        px[cy * SCREEN_W + cx + i] = COLOR_MARKER;
    }
    for (int i = -4; i <= 4; i++) {
        px[(cy + i) * SCREEN_W + cx] = COLOR_MARKER;
    }

    lv_obj_invalidate(canvas_);
}

void HorizonUI::update(const TelemetrySnapshot &data, bool linkAlive, const Settings &set, const AlertState &alerts) {
    bool attitudeOk = linkAlive && data.attitudeOk;

    // With no attitude data, draw level and say so, never a frozen bank angle.
    drawHorizon(attitudeOk ? data.rollDeg : 0.0f, attitudeOk ? data.pitchDeg : 0.0f);

    char buf[24];
    // With no flight controller (raw GPS only) there is no airspeed: show ground speed instead.
    bool gpsOnly = linkAlive && !data.airspeedOk && data.groundspeedOk;
    if (linkAlive && data.airspeedOk) snprintf(buf, sizeof(buf), "%.0f", data.airspeedMps * speedScale(set.speedUnit));
    else if (gpsOnly)                snprintf(buf, sizeof(buf), "%.0f", data.groundspeedMps * speedScale(set.speedUnit));
    else                             snprintf(buf, sizeof(buf), "--");
    lv_label_set_text(lblAirspeed_, buf);
    lv_obj_set_style_text_color(lblAirspeed_, alerts.overspeed ? lv_palette_main(LV_PALETTE_RED) : lv_color_white(), 0);
    if (gpsOnly) { char u[16]; snprintf(u, sizeof(u), "%s GS", speedUnitName(set.speedUnit)); lv_label_set_text(lblAirspeedUnit_, u); }
    else lv_label_set_text(lblAirspeedUnit_, speedUnitName(set.speedUnit));
    lv_obj_align(lblAirspeedUnit_, LV_ALIGN_LEFT_MID, 14, 4);
    lv_obj_align(lblAirspeed_, LV_ALIGN_LEFT_MID, 14, -22);

    // Height above the arm point.
    if (linkAlive && data.altitudeOk) snprintf(buf, sizeof(buf), "%.0f", data.altRelM * altScale(set.altUnit));
    else                              snprintf(buf, sizeof(buf), "--");
    lv_label_set_text(lblAlt_, buf);
    lv_obj_set_style_text_color(lblAlt_, (alerts.altitude || alerts.minHeight) ? lv_palette_main(LV_PALETTE_RED) : lv_color_white(), 0);
    lv_label_set_text(lblAltUnit_, altUnitName(set.altUnit));
    lv_obj_align(lblAltUnit_, LV_ALIGN_RIGHT_MID, -14, 4);
    lv_obj_align(lblAlt_, LV_ALIGN_RIGHT_MID, -14, -22);

    if (attitudeOk) {
        lv_obj_add_flag(lblLinkWarn_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_label_set_text(lblLinkWarn_, linkAlive ? "NO ATTITUDE" : "NO LINK");
        lv_obj_align(lblLinkWarn_, LV_ALIGN_TOP_MID, 0, 18);
        lv_obj_clear_flag(lblLinkWarn_, LV_OBJ_FLAG_HIDDEN);
    }
}
