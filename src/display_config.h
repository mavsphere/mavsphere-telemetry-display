#pragma once
// Screen geometry, set by the build (see platformio.ini):
//   default             1.28" round 240x240 (ESP32-2424S012)
//   -D DISPLAY_TDISPLAY LilyGo T-Display, 240x135 landscape
//   -D DISPLAY_S032     3.2" 320x240 ESP32-2432S032 (see below)
//
// The S032's panel is 320x240, but the screens are laid out for a 240x240
// round face, so it shows that layout in a 240x240 area in the middle, with a
// black 40 pixel bar either side. The screens are untouched; only the flush to
// the panel adds DISPLAY_OFFSET_X.
#if defined(DISPLAY_TDISPLAY)
static constexpr int  SCREEN_W = 240;
static constexpr int  SCREEN_H = 135;
static constexpr bool SCREEN_ROUND = false;
static constexpr int  DISPLAY_ROTATION = 1; // use 3 if the picture is upside down
static constexpr int  DISPLAY_OFFSET_X = 0;
#elif defined(DISPLAY_S032)
static constexpr int  SCREEN_W = 240;
static constexpr int  SCREEN_H = 240;
static constexpr bool SCREEN_ROUND = true;  // the round layout, in a square area
static constexpr int  DISPLAY_ROTATION = 3; // landscape; use 1 if the picture is upside down
static constexpr int  PANEL_W = 320;
static constexpr int  DISPLAY_OFFSET_X = (PANEL_W - SCREEN_W) / 2;
#else
static constexpr int  SCREEN_W = 240;
static constexpr int  SCREEN_H = 240;
static constexpr bool SCREEN_ROUND = true;
static constexpr int  DISPLAY_ROTATION = 0;
static constexpr int  DISPLAY_OFFSET_X = 0;
#endif
