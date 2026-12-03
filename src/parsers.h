#pragma once
#include <Arduino.h>
#include "telemetry_store.h"
#include "nmea.h"
#include "stream_request.h"

// One protocol decoder. feed() takes a byte and returns true when it completed
// a checksum-valid frame; apply() then writes that frame into the store. The
// split lets TelemetryLink decide whether to believe it first.
class TelemetryParser {
public:
    virtual ~TelemetryParser() {}
    virtual uint8_t id() const = 0;
    virtual bool feed(uint8_t c) = 0;
    virtual void apply(TelemetryStore &store) = 0;
};

class MavlinkParser : public TelemetryParser {
public:
    uint8_t id() const override { return SRC_MAVLINK; }
    bool feed(uint8_t c) override;
    void apply(TelemetryStore &store) override;
    // True if the frame just completed came from the autopilot (not a radio).
    bool fromAutopilot() const { return autopilot_; }

    // A request for whatever is missing, as a frame to send to the flight
    // controller. Returns its length, 0 if there is nothing to ask now.
    static constexpr size_t REQUEST_MAX = 64;
    size_t streamRequest(uint32_t nowMs, uint8_t *out);
    uint32_t requestsSent() const { return sent_; }
    uint32_t requestsAccepted() const { return accepted_; }

    // Diagnostics, a line at a time (to the USB serial port): the heartbeat
    // coming and going, requests, replies, and every 10 s the rates arriving.
    using LogLine = void (*)(const char *line);
    void setLog(LogLine log) { log_ = log; }
    void report(uint32_t nowMs, bool asking);

private:
    // The decoded message, kept opaque so only the .cpp needs the MAVLink headers.
    uint8_t msgBuf_[300];
    bool autopilot_ = false;
    StreamAsker asker_;
    uint8_t vehicle_ = 0;      // the autopilot's system id, 0 until heard
    uint32_t sent_ = 0, accepted_ = 0;
    LogLine log_ = nullptr;
    bool reportLinked_ = false;
    uint32_t reportMs_ = 0;    // start of the interval being counted
};

class NmeaSource : public TelemetryParser {
public:
    uint8_t id() const override { return SRC_NMEA; }
    bool feed(uint8_t c) override;
    void apply(TelemetryStore &store) override;

private:
    NmeaParser nmea_;
    NmeaEvent event_ = NmeaEvent::NONE;
};

// Crossfire / ExpressLRS telemetry frames.
class CrsfParser : public TelemetryParser {
public:
    uint8_t id() const override { return SRC_CRSF; }
    bool feed(uint8_t c) override;
    void apply(TelemetryStore &store) override;
    static uint8_t crc8(const uint8_t *d, size_t n); // polynomial 0xD5

private:
    uint8_t buf_[64];
    uint8_t len_ = 0;
    uint8_t frame_[64];
    uint8_t frameLen_ = 0; // type + payload
};

// Lightweight Telemetry (iNav and others): "$T" + function + payload + XOR.
class LtmParser : public TelemetryParser {
public:
    uint8_t id() const override { return SRC_LTM; }
    bool feed(uint8_t c) override;
    void apply(TelemetryStore &store) override;

private:
    uint8_t state_ = 0, func_ = 0, need_ = 0, len_ = 0, sum_ = 0;
    uint8_t payload_[16];
};

// FrSky Smart Port sensor frames (listen only).
class SportParser : public TelemetryParser {
public:
    uint8_t id() const override { return SRC_SPORT; }
    bool feed(uint8_t c) override;
    void apply(TelemetryStore &store) override;

private:
    uint8_t buf_[9];
    uint8_t len_ = 0;
    bool active_ = false, escape_ = false;
    uint16_t dataId_ = 0;
    uint32_t value_ = 0;
    int32_t latE7_ = 0, lonE7_ = 0;
    uint32_t latMs_ = 0, lonMs_ = 0;
};
