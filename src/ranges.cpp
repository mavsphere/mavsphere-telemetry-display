#include "ranges.h"
#include <math.h>

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

static const DialRange RANGE_MPS[] = {{10, 1, 2}, {20, 1, 5}, {30, 1, 5}, {40, 1, 10}, {60, 2, 5}, {80, 2, 10}, {100, 5, 4}, {150, 5, 6}};
static const DialRange RANGE_MPH[] = {{20, 1, 5}, {40, 1, 10}, {60, 2, 5}, {80, 2, 10}, {100, 5, 4}, {120, 5, 4}, {160, 5, 8}, {200, 10, 4}, {250, 10, 5}, {300, 10, 5}};
static const DialRange RANGE_KMH[] = {{40, 1, 10}, {60, 2, 5}, {100, 5, 4}, {140, 5, 4}, {200, 5, 8}, {250, 10, 5}, {300, 10, 5}, {400, 20, 5}, {500, 20, 5}};
static const DialRange RANGE_KT[]  = {{20, 1, 5}, {40, 1, 10}, {70, 2, 5}, {100, 5, 4}, {120, 5, 4}, {160, 5, 8}, {200, 10, 4}, {250, 10, 5}};
static const DialRange RANGE_M[]   = {{50, 2, 5}, {100, 5, 4}, {150, 5, 5}, {300, 10, 5}, {500, 20, 5}, {1000, 50, 4}, {2000, 100, 5}, {3000, 100, 5}, {5000, 200, 5}};
static const DialRange RANGE_FT[]  = {{200, 10, 5}, {400, 20, 5}, {500, 20, 5}, {1000, 50, 4}, {1500, 50, 6}, {3000, 100, 5}, {5000, 200, 5}, {10000, 500, 4}, {15000, 500, 6}};

const DialRange *speedRanges(uint8_t unit, size_t &count) {
    switch (unit) {
        case SPD_MPH: count = ARRAY_LEN(RANGE_MPH); return RANGE_MPH;
        case SPD_KMH: count = ARRAY_LEN(RANGE_KMH); return RANGE_KMH;
        case SPD_KT:  count = ARRAY_LEN(RANGE_KT);  return RANGE_KT;
        default:      count = ARRAY_LEN(RANGE_MPS); return RANGE_MPS;
    }
}

const DialRange *altRanges(uint8_t unit, size_t &count) {
    if (unit == ALT_FT) { count = ARRAY_LEN(RANGE_FT); return RANGE_FT; }
    count = ARRAY_LEN(RANGE_M);
    return RANGE_M;
}

// The first entry that reaches `v` (displayed units), or the biggest.
static size_t atLeast(const DialRange *t, size_t n, float v) {
    for (size_t i = 0; i < n; i++) if (t[i].max >= v - 0.5f) return i;
    return n - 1;
}

static DialRange pick(const DialRange *t, size_t n, float settingSi, float scale, float standardMax, float dataMaxSi) {
    if (settingSi > 0) return t[atLeast(t, n, settingSi * scale)];
    if (settingSi < 0) { // auto: a little headroom above the highest value seen
        float v = isnan(dataMaxSi) ? 0 : dataMaxSi * scale * 1.1f;
        return t[atLeast(t, n, v)];
    }
    return t[atLeast(t, n, standardMax)];
}

DialRange speedDialRange(const Settings &s, float dataMaxSi) {
    size_t n; const DialRange *t = speedRanges(s.speedUnit, n);
    return pick(t, n, s.speedRange, speedScale(s.speedUnit), speedGaugeMax(s.speedUnit), dataMaxSi);
}

DialRange altDialRange(const Settings &s, float dataMaxSi) {
    size_t n; const DialRange *t = altRanges(s.altUnit, n);
    return pick(t, n, s.altRange, altScale(s.altUnit), altGaugeMax(s.altUnit), dataMaxSi);
}

float cycleRange(float settingSi, float scale, const DialRange *t, size_t n, int dir) {
    // Positions: 0 standard, 1 auto, 2.. fixed ranges.
    int total = (int)n + 2;
    int pos = settingSi == 0 ? 0 : settingSi < 0 ? 1 : (int)atLeast(t, n, settingSi * scale) + 2;
    pos = (pos + total + (dir >= 0 ? 1 : -1)) % total;
    if (pos == 0) return 0;
    if (pos == 1) return RANGE_AUTO;
    return t[pos - 2].max / scale;
}
