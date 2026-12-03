#pragma once
#include <Arduino.h>
#include "telemetry.h"
#include "settings.h"
#include "alerts.h"
#include "lost.h"

// The live state as one JSON object, in SI units (m, m/s, degrees), for the
// web page. Unknown values (NaN) come out as null. Returns bytes written.
size_t buildStateJson(char *buf, size_t n, const TelemetrySnapshot &d, bool linkAlive,
                      const Settings &s, const AlertState &a, const LastSeen &last);
