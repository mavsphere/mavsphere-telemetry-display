#pragma once
#include <Arduino.h>

// Name of an ArduPilot flight mode, e.g. "FBWA". `mavType` is the heartbeat's
// MAV_TYPE (plane, copter, rover...); unknown modes come out as "MODE 17".
const char *flightModeName(uint8_t mavType, uint32_t customMode, char *buf, size_t n);
