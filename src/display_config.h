#pragma once
// Screen geometry, set by the build (see platformio.ini):
//   default             1.28" round 240x240 (ESP32-2424S012)
//   -D DISPLAY_TDISPLAY LilyGo T-Display, 240x135 landscape
#if defined(DISPLAY_TDISPLAY)
static constexpr int  SCREEN_W = 240;
static constexpr int  SCREEN_H = 135;
static constexpr bool SCREEN_ROUND = false;
static constexpr int  DISPLAY_ROTATION = 1; // use 3 if the picture is upside down
#else
static constexpr int  SCREEN_W = 240;
static constexpr int  SCREEN_H = 240;
static constexpr bool SCREEN_ROUND = true;
static constexpr int  DISPLAY_ROTATION = 0;
#endif
