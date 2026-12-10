#pragma once
#include "display_config.h"

// Where the settings menu draws its touch buttons, and where a tap counts as
// pressing them. One place, so the picture and the hit areas cannot drift apart.
// Laid out around the centre of the screen so it fits the round panel: every
// corner is inside the circle on the 240x240 round board.
//
//        title / item name / value        (a tap here changes the value)
//    [ < ]                        [ > ]   previous / next item
//                 [  Back  ]              up a level, or "Save" at the top
namespace touchui {

enum Zone : uint8_t { ZONE_VALUE, ZONE_PREV, ZONE_NEXT, ZONE_BACK };

struct Rect { int16_t x, y, w, h; };

static constexpr int16_t CX = SCREEN_W / 2, CY = SCREEN_H / 2;
static constexpr Rect PREV_BTN = {(int16_t)(CX - 100), (int16_t)(CY + 16), 48, 44};
static constexpr Rect NEXT_BTN = {(int16_t)(CX + 52),  (int16_t)(CY + 16), 48, 44};
static constexpr Rect BACK_BTN = {(int16_t)(CX - 48),  (int16_t)(CY + 68), 96, 38};
static constexpr int16_t HIT_SLOP = 6; // fingers are bigger than the drawn buttons

static inline bool inside(const Rect &r, int x, int y) {
    return x >= r.x - HIT_SLOP && x < r.x + r.w + HIT_SLOP && y >= r.y - HIT_SLOP && y < r.y + r.h + HIT_SLOP;
}

// Back wins where the areas touch.
static inline Zone zoneAt(int x, int y) {
    if (inside(BACK_BTN, x, y)) return ZONE_BACK;
    if (inside(PREV_BTN, x, y)) return ZONE_PREV;
    if (inside(NEXT_BTN, x, y)) return ZONE_NEXT;
    return ZONE_VALUE;
}

} // namespace touchui
