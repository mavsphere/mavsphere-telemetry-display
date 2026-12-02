#include "backlight.h"

#if defined(TFT_BL) && (TFT_BL >= 0)
static constexpr int BL_CHANNEL = 0;

void backlightSet(uint8_t level) {
    static const uint8_t duty[6] = {0, 30, 80, 130, 190, 255};
    if (level < 1) level = 1;
    if (level > 5) level = 5;
    ledcWrite(BL_CHANNEL, duty[level]);
}

void backlightBegin(uint8_t level) {
    ledcSetup(BL_CHANNEL, 5000, 8);
    ledcAttachPin(TFT_BL, BL_CHANNEL); // takes the pin over from TFT_eSPI's plain on/off
    backlightSet(level);
}
#else
void backlightBegin(uint8_t) {}
void backlightSet(uint8_t) {}
#endif
