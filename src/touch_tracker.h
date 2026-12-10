#pragma once
#include <stdint.h>
#include <stdlib.h>
#include "input.h"

// Turns a stream of touch samples into taps, holds and swipes. It knows nothing
// about the hardware, so the host tests run it directly.
//
//   tap     finger up again within 1.5 s, not moved far      -> SHORT
//   hold    up after 1.5 s, not moved far                     -> LONG
//   hold    still down at 3 s (reported at once)              -> VLONG
//   swipe   finger moved SWIPE_PX or more in one direction    -> SWIPE_*
//
// A swipe is reported as soon as the finger has gone far enough, without
// waiting for it to lift, so paging feels immediate. Whatever the finger does
// afterwards (including lifting) produces nothing more. x and y on every
// event are where the finger first landed.
static constexpr int16_t  TOUCH_SWIPE_PX   = 36;   // about 15% of the round screen
static constexpr uint32_t TOUCH_RELEASE_MS = 80;   // up this long = lifted (the panel flickers)
static constexpr uint32_t TOUCH_HOLD_MS    = 1500;
static constexpr uint32_t TOUCH_VHOLD_MS   = 3000;

class TouchTracker {
public:
    // Call at each poll with what the panel reports now.
    InputEvent update(bool touching, int16_t x, int16_t y, uint32_t now) {
        InputEvent ev;
        if (touching) {
            lastSeen_ = now;
            if (!down_) {
                down_ = true;
                done_ = false;
                x0_ = x; y0_ = y;
                since_ = now;
                return ev;
            }
            if (done_) return ev;
            int dx = x - x0_, dy = y - y0_;
            int adx = abs(dx), ady = abs(dy);
            if (adx >= TOUCH_SWIPE_PX || ady >= TOUCH_SWIPE_PX) {
                done_ = true;
                if (adx >= ady) ev.type = dx > 0 ? PressType::SWIPE_RIGHT : PressType::SWIPE_LEFT;
                else            ev.type = dy > 0 ? PressType::SWIPE_DOWN  : PressType::SWIPE_UP;
            } else if (now - since_ >= TOUCH_VHOLD_MS) {
                done_ = true;
                ev.type = PressType::VLONG;
            }
        } else if (down_ && now - lastSeen_ >= TOUCH_RELEASE_MS) {
            down_ = false;
            if (!done_) ev.type = (lastSeen_ - since_ >= TOUCH_HOLD_MS) ? PressType::LONG : PressType::SHORT;
        }
        if (ev.type != PressType::NONE) { ev.x = x0_; ev.y = y0_; }
        return ev;
    }

private:
    bool down_ = false, done_ = false;
    int16_t x0_ = 0, y0_ = 0;
    uint32_t since_ = 0, lastSeen_ = 0;
};
