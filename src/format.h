#pragma once
#include <Arduino.h>
#include <math.h>
#include "settings.h"

// "850 m", "1.2 km", "2800 ft", "1.15 mi", or "--".
inline void formatDistance(char *buf, size_t n, float metres, uint8_t altUnit) {
    if (isnan(metres)) { snprintf(buf, n, "--"); return; }
    float v = metres * altScale(altUnit);
    if (altUnit == ALT_FT) {
        if (v >= 5280) snprintf(buf, n, "%.2f mi", v / 5280.0f);
        else           snprintf(buf, n, "%.0f ft", v);
    } else {
        if (v >= 1000) snprintf(buf, n, "%.1f km", v / 1000.0f);
        else           snprintf(buf, n, "%.0f m", v);
    }
}
