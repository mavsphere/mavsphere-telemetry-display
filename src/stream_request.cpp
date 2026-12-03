#include "stream_request.h"

// Modest rates: radio links, LoRa in particular, have little room.
const WantedStream StreamAsker::WANTED[StreamAsker::COUNT] = {
    {30, 250000, "ATTITUDE"},
    {74, 500000, "VFR_HUD"},
    {33, 500000, "GLOBAL_POSITION_INT"},
    {24, 1000000, "GPS_RAW_INT"},
    {1, 1000000, "SYS_STATUS"},
    {147, 2000000, "BATTERY_STATUS"},
};

static constexpr uint32_t HEARTBEAT_LOST_MS = 3500;
static constexpr uint32_t MISSING_MS = 5000;  // absent this long before asking
static constexpr uint32_t RETRY_MS = 10000;
static constexpr uint32_t SLOW_RETRY_MS = 60000; // after QUICK_TRIES: it may never come
static constexpr uint8_t QUICK_TRIES = 3;
static constexpr uint32_t SPACING_MS = 300;   // between requests: half-duplex radios

void StreamAsker::heartbeat(uint32_t nowMs) {
    if (!linked_ || nowMs - heartbeatMs_ > HEARTBEAT_LOST_MS) {
        // New or regained link (perhaps a rebooted flight controller): start over.
        linked_ = true;
        sinceMs_ = nowMs;
        for (int i = 0; i < COUNT; i++) {
            tries_[i] = 0;
            seen_[i] = false;
        }
    }
    heartbeatMs_ = nowMs;
}

void StreamAsker::saw(uint32_t msgId, uint32_t nowMs) {
    for (int i = 0; i < COUNT; i++) {
        if (WANTED[i].msgId != msgId) continue;
        seen_[i] = true;
        arrived_[i]++;
        seenMs_[i] = nowMs;
        tries_[i] = 0;
    }
}

bool StreamAsker::linked(uint32_t nowMs) const { return linked_ && nowMs - heartbeatMs_ <= HEARTBEAT_LOST_MS; }

uint32_t StreamAsker::takeCount(int i) {
    uint32_t n = arrived_[i];
    arrived_[i] = 0;
    return n;
}

int StreamAsker::due(uint32_t nowMs) {
    if (!linked(nowMs)) return -1; // never talk to silence
    if (sent_ && nowMs - sentMs_ < SPACING_MS) return -1;
    for (int i = 0; i < COUNT; i++) {
        uint32_t last = seen_[i] ? seenMs_[i] : sinceMs_;
        if (nowMs - last < MISSING_MS) continue;
        if (tries_[i] && nowMs - askedMs_[i] < (tries_[i] < QUICK_TRIES ? RETRY_MS : SLOW_RETRY_MS)) continue;
        askedMs_[i] = nowMs;
        if (tries_[i] < 255) tries_[i]++;
        sentMs_ = nowMs;
        sent_ = true;
        return i;
    }
    return -1;
}
