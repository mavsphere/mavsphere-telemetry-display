#pragma once
#include <Arduino.h>
#include "settings.h"

// Dial full-scale choices, in the displayed unit, with a tick layout that keeps
// the labels readable: ticks every `tick` units, every `majorEvery`th labelled.
struct DialRange { float max; int tick; int majorEvery; };

const DialRange *speedRanges(uint8_t unit, size_t &count);
const DialRange *altRanges(uint8_t unit, size_t &count);

// The range to draw. settingSi: 0 = standard, RANGE_AUTO, or a fixed full scale.
// dataMaxSi: the highest value so far (NAN if none), used by auto.
DialRange speedDialRange(const Settings &s, float dataMaxSi);
DialRange altDialRange(const Settings &s, float dataMaxSi);

// Menu: Standard -> Auto -> each fixed range -> Standard. Returns the new SI setting.
float cycleRange(float settingSi, float scale, const DialRange *t, size_t n, int dir);
