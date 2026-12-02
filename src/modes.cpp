#include "modes.h"
#include <stdio.h>

struct ModeName { uint8_t id; const char *name; };

static const ModeName PLANE[] = {
    {0, "MANUAL"}, {1, "CIRCLE"}, {2, "STABILIZE"}, {3, "TRAINING"}, {4, "ACRO"},
    {5, "FBWA"}, {6, "FBWB"}, {7, "CRUISE"}, {8, "AUTOTUNE"}, {10, "AUTO"},
    {11, "RTL"}, {12, "LOITER"}, {13, "TAKEOFF"}, {14, "AVOID ADSB"}, {15, "GUIDED"},
    {17, "QSTABILIZE"}, {18, "QHOVER"}, {19, "QLOITER"}, {20, "QLAND"}, {21, "QRTL"},
    {22, "QAUTOTUNE"}, {23, "QACRO"}, {24, "THERMAL"}, {25, "LOITER ALT"},
};
static const ModeName COPTER[] = {
    {0, "STABILIZE"}, {1, "ACRO"}, {2, "ALT HOLD"}, {3, "AUTO"}, {4, "GUIDED"},
    {5, "LOITER"}, {6, "RTL"}, {7, "CIRCLE"}, {9, "LAND"}, {11, "DRIFT"},
    {13, "SPORT"}, {14, "FLIP"}, {15, "AUTOTUNE"}, {16, "POSHOLD"}, {17, "BRAKE"},
    {18, "THROW"}, {21, "SMART RTL"},
};
static const ModeName ROVER[] = {
    {0, "MANUAL"}, {1, "ACRO"}, {3, "STEERING"}, {4, "HOLD"}, {5, "LOITER"},
    {6, "FOLLOW"}, {7, "SIMPLE"}, {10, "AUTO"}, {11, "RTL"}, {12, "SMART RTL"},
    {15, "GUIDED"},
};

template <size_t N>
static const char *find(const ModeName (&table)[N], uint32_t id) {
    for (size_t i = 0; i < N; i++) if (table[i].id == id) return table[i].name;
    return nullptr;
}

const char *flightModeName(uint8_t mavType, uint32_t customMode, char *buf, size_t n) {
    const char *name = nullptr;
    switch (mavType) {
        case 1:  case 19: case 20: case 21: case 22: case 23: case 24: case 25: // fixed wing and VTOL
            name = find(PLANE, customMode); break;
        case 2:  case 3: case 4: case 13: case 14: case 15:                      // multirotors
            name = find(COPTER, customMode); break;
        case 10: case 11:                                                        // ground rover, boat
            name = find(ROVER, customMode); break;
        default: break;
    }
    if (name) snprintf(buf, n, "%s", name);
    else snprintf(buf, n, "MODE %u", (unsigned)customMode);
    return buf;
}
