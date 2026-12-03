/* Minimal LVGL v8 config for a 240x240 round instrument display on ESP32-C3.
 * Trimmed down deliberately — ESP32-C3 has limited RAM, and we don't need
 * most of LVGL's widget set for a single-screen instrument. */

#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_DEPTH 16
#define LV_COLOR_16_SWAP 0

/* LVGL's memory comes from the normal heap, not a fixed static pool: a static
 * pool eats the classic ESP32's small static RAM (the T-Display build ran out). */
#define LV_MEM_CUSTOM 1
#define LV_MEM_CUSTOM_INCLUDE <stdlib.h>
#define LV_MEM_CUSTOM_ALLOC   malloc
#define LV_MEM_CUSTOM_FREE    free
#define LV_MEM_CUSTOM_REALLOC realloc

#define LV_DISP_DEF_REFR_PERIOD 30  /* ms — ~33 fps LVGL refresh, plenty for gauges */
#define LV_INDEV_DEF_READ_PERIOD 30

#define LV_TICK_CUSTOM 1
#define LV_TICK_CUSTOM_INCLUDE "Arduino.h"
#define LV_TICK_CUSTOM_SYS_TIME_EXPR (millis())

#define LV_USE_LOG 0

#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_MONTSERRAT_40 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14

#define LV_USE_LABEL 1
#define LV_USE_CANVAS 1
#define LV_USE_LINE 1
#define LV_USE_QRCODE 1 /* the find page's map code */
#define LV_USE_METER 1  /* used by the airspeed/groundspeed/altitude gauges */

#endif /* LV_CONF_H */
