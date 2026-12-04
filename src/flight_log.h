#pragma once
#include <Arduino.h>
#include <esp_partition.h>
#include "telemetry.h"

// A flight recorder in the flash space the firmware otherwise leaves unused
// (the data partition, 128 KB with min_spiffs.csv). Two samples a second of
// what the screens show, plus flight mode changes: about 27 minutes. When it is
// full the oldest part is overwritten.
//
// The partition is a ring of 4 KB flash sectors. Each starts with a numbered
// header; the rest is fixed-size records with a checksum each, so power can be
// cut at any moment and only the record being written is lost.

enum : uint8_t { LOG_OFF, LOG_FLIGHTS, LOG_ALWAYS, LOG_MODE_COUNT };

class FlightLog {
public:
    static constexpr size_t SECTOR = 4096, RECORD = 40;
    static constexpr uint32_t SAMPLE_MS = 500;

    // Finds the partition and where the last recording stopped.
    bool begin();
    bool available() const { return part_ != nullptr; }

    // Call often. Decides whether to be recording, and writes when due.
    void update(const TelemetrySnapshot &d, bool linkAlive, uint8_t mode, uint32_t nowMs);
    bool recording() const { return recording_; }
    uint16_t flight() const { return flight_; } // number of the latest flight, 0 = none

    bool erase();

    // The whole log as CSV, oldest first, in pieces. Safe to call from another
    // task while recording: it keeps no state and checks every record.
    using Sink = void (*)(void *context, const char *text, size_t len);
    void exportCsv(Sink sink, void *context) const;

private:
    bool append(uint8_t *record);
    bool nextSector();
    bool writeStart(uint32_t nowMs);
    void writeMode(const char *text, uint32_t nowMs);
    void writeSample(const TelemetrySnapshot &d, bool linkAlive, uint32_t nowMs);
    void findEnd();

    const esp_partition_t *part_ = nullptr;
    uint16_t sectors_ = 0;
    int sector_ = -1;       // being written, -1 = none yet
    uint16_t slot_ = 0;     // next free slot in it
    uint32_t seq_ = 0;      // its sequence number
    uint16_t flight_ = 0;
    bool recording_ = false;
    uint32_t sampleMs_ = 0, activeMs_ = 0;
    char mode_[MODE_TEXT_MAX] = {0};
};

// The one log, shared by the main loop, the menu and the web page.
extern FlightLog flightLog;
