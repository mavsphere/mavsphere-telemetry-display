#pragma once
#include <Arduino.h>

// Looks at a firmware file as it streams in and says whether it may be
// installed on this unit.
enum class ImageVerdict : uint8_t {
    OK,
    NOT_APP,      // not an ESP32 application (e.g. a full USB image)
    WRONG_CHIP,
    NO_MARKER,    // not a MavSphere display firmware, or older than updates
    WRONG_BOARD,
    OTHER_BUILD,  // right board, different role: needs the user's say-so
};

class ImageCheck {
public:
    void begin();
    void feed(const uint8_t *data, size_t len);
    // myBuild: this unit's build id, e.g. "tdisplay_relay".
    ImageVerdict finish(const char *myBuild, uint16_t myChip, bool allowOtherBuild) const;
    // The build id found in the file, "" if none.
    const char *build() const { return found_; }
    size_t size() const { return total_; }

private:
    static constexpr size_t HEADER = 36, ID_MAX = 24;
    uint8_t header_[HEADER];
    size_t total_ = 0;
    uint8_t matched_ = 0;        // characters of the marker prefix seen
    uint8_t idLen_ = 0;
    char id_[ID_MAX + 1] = {0};
    char found_[ID_MAX + 1] = {0};
};

const char *imageVerdictText(ImageVerdict v);
