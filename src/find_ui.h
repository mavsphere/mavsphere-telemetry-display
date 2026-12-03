#pragma once
#include <lvgl.h>
#include "telemetry.h"
#include "settings.h"
#include "lost.h"

// Find page. While the link is up: an arrow and distance home, relative to the
// aircraft's nose when its heading is known. After a loss: where it was last
// seen, as a compass bearing from home (the display has no compass of its own,
// so that arrow is always north-up).
class FindUI {
public:
    void begin(lv_obj_t *parent);
    void update(const TelemetrySnapshot &d, bool linkAlive, const LastSeen &last, const Settings &s);

private:
    void arrow(float deg); // NAN hides it

    lv_obj_t *lblTitle_ = nullptr;
    lv_obj_t *ring_ = nullptr;
    lv_obj_t *lblTop_ = nullptr; // what "up" means: N or NOSE
    lv_obj_t *line_ = nullptr;
    lv_obj_t *lblDist_ = nullptr;
    lv_obj_t *lblInfo_ = nullptr;
    lv_obj_t *lblPos_ = nullptr;
    lv_point_t points_[5];
};

// The same position as a QR code that opens a map on a phone.
class MapUI {
public:
    void begin(lv_obj_t *parent);
    void update(const TelemetrySnapshot &d, bool linkAlive, const LastSeen &last);
    const char *url() const { return url_; }

private:
    lv_obj_t *qr_ = nullptr;
    lv_obj_t *lblTitle_ = nullptr;
    lv_obj_t *lblPos_ = nullptr;
    char url_[64] = {0};
    uint8_t kind_ = 0;
    uint32_t drawnMs_ = 0;
};
