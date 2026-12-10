#pragma once
#include <Arduino.h>

// Buttons, however many the board has. Each press is classified when it ends:
//   SHORT  released within 1.5 s
//   LONG   released after 1.5 s (but under 3 s)
//   VLONG  reported the moment 3 s is reached, while still held
//
// button 0 is the primary: the round board's BOOT button, or the T-Display's
// right-hand button (GPIO35, "B"). Button 1 exists only on the T-Display: the
// left-hand button (GPIO0, "A").
//
// A touch panel adds taps (SHORT, with a position), holds (LONG, VLONG) and
// four swipes. The swipe names are the direction the finger moves. Touch
// events always carry x and y (where the finger first landed); button events
// have x = y = -1.
enum class PressType : uint8_t { NONE, SHORT, LONG, VLONG, SWIPE_LEFT, SWIPE_RIGHT, SWIPE_UP, SWIPE_DOWN };

struct InputEvent {
    PressType type = PressType::NONE;
    uint8_t button = 0;
    int16_t x = -1;
    int16_t y = -1;
    bool fromTouch() const { return x >= 0; }
};

constexpr bool INPUT_HAS_TOUCH =
#if defined(DISPLAY_TDISPLAY)
    false;
#else
    true;
#endif

constexpr bool INPUT_HAS_SECOND_BUTTON =
#if defined(DISPLAY_TDISPLAY)
    true;
#else
    false;
#endif

void inputBegin();
InputEvent inputPoll(); // call every loop
