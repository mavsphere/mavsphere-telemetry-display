#pragma once
#include <stdint.h>

// Longitude difference the short way round, so +179.9 and -179.9 are close. In
// int32 the plain subtraction can overflow.
inline double lonStepE7(int32_t from, int32_t to) {
    double d = (double)to - (double)from;
    return d > 1.8e9 ? d - 3.6e9 : d < -1.8e9 ? d + 3.6e9 : d;
}
