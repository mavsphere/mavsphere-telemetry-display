#include "telemetry_link.h"

static constexpr uint32_t STRONG_HOLD_MS = 3000;
static constexpr uint32_t LOCK_HOLD_MS = 3000;
static constexpr uint32_t CANDIDATE_WINDOW_MS = 3000;
static constexpr uint8_t CANDIDATE_FRAMES = 3;

void TelemetryLink::startUart(uint32_t baud, bool invert) {
    baud_ = baud;
    invert_ = invert;
    // Rides out a slow redraw, even at CRSF speeds; must precede begin().
    uart_->setRxBufferSize(4096);
    uart_->begin(baud, SERIAL_8N1, rxPin_, txPin_, invert);
}

void TelemetryLink::begin(HardwareSerial &uartPort, uint32_t baud, int rxPin, int txPin) {
    uart_ = &uartPort;
    rxPin_ = rxPin;
    txPin_ = txPin;
    // S.Port is an inverted serial signal.
    startUart(baud, protocol_ == SRC_SPORT);
}

void TelemetryLink::configure(uint32_t baud, uint8_t protocol) {
    setProtocol(protocol);
    if (!uart_) return;
    bool invert = protocol == SRC_SPORT;
    if (invert != invert_) {
        uart_->end();
        startUart(baud, invert);
    } else if (baud != baud_) {
        baud_ = baud;
        uart_->updateBaudRate(baud);
    }
}

void TelemetryLink::setProtocol(uint8_t protocol) {
    if (protocol >= SRC_COUNT) protocol = SRC_NONE;
    if (protocol == protocol_) return;
    protocol_ = protocol;
    locked_ = SRC_NONE;
    strongSeen_ = false;
    for (int i = 0; i < SRC_COUNT; i++) count_[i] = 0;
}

bool TelemetryLink::accept(uint8_t src) {
    if (protocol_ != SRC_NONE) return src == protocol_;
    uint32_t now = millis();
    if (src == SRC_MAVLINK || src == SRC_NMEA) return true;
    if (strongSeen_ && now - strongMs_ < STRONG_HOLD_MS) return false;
    if (locked_ == src) { lockedMs_ = now; return true; }
    if (locked_ != SRC_NONE && now - lockedMs_ < LOCK_HOLD_MS) return false;
    if (count_[src] == 0 || now - countMs_[src] > CANDIDATE_WINDOW_MS) {
        count_[src] = 0;
        countMs_[src] = now;
    }
    if (++count_[src] < CANDIDATE_FRAMES) return false;
    locked_ = src;
    lockedMs_ = now;
    for (int i = 0; i < SRC_COUNT; i++) count_[i] = 0;
    return true;
}

void TelemetryLink::feedByte(uint8_t c) {
    TelemetryParser *parsers[] = {&mavlink_, &nmea_, &crsf_, &ltm_, &sport_};
    for (TelemetryParser *p : parsers) {
        if (protocol_ != SRC_NONE && p->id() != protocol_) continue;
        if (!p->feed(c) || !accept(p->id())) continue;
        // A radio's own status report doesn't mean MAVLink is the protocol in use.
        if (p->id() == SRC_NMEA || (p->id() == SRC_MAVLINK && mavlink_.fromAutopilot())) {
            strongSeen_ = true;
            strongMs_ = millis();
        }
        p->apply(store_);
    }
}

void TelemetryLink::poll() {
    if (!uart_) return;
    uint8_t chunk[64];
    int avail;
    while ((avail = uart_->available()) > 0) {
        size_t n = 0;
        while (n < sizeof(chunk) && n < (size_t)avail) chunk[n++] = (uint8_t)uart_->read();
        if (tap_) tap_(chunk, n);
        for (size_t i = 0; i < n; i++) feedByte(chunk[i]);
    }
    if (askStreams_ && (protocol_ == SRC_NONE || protocol_ == SRC_MAVLINK)) {
        uint8_t frame[MavlinkParser::REQUEST_MAX];
        size_t n = mavlink_.streamRequest(millis(), frame);
        if (n) uart_->write(frame, n);
    }
    mavlink_.report(millis(), askStreams_);
}
