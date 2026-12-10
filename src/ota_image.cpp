#include "ota_image.h"
#include "fw_id.h"
#include <string.h>

static constexpr uint8_t IMAGE_MAGIC = 0xE9;          // first byte of any ESP image
static constexpr uint32_t APP_DESC_MAGIC = 0xABCD5432; // only applications have this, at byte 32

void ImageCheck::begin() {
    total_ = 0;
    matched_ = 0;
    idLen_ = 0;
    found_[0] = 0;
}

void ImageCheck::feed(const uint8_t *data, size_t len) {
    static const char *prefix = FW_MARKER_PREFIX;
    const uint8_t prefixLen = sizeof(FW_MARKER_PREFIX) - 1;
    for (size_t i = 0; i < len; i++) {
        uint8_t c = data[i];
        if (total_ < HEADER) header_[total_] = c;
        total_++;
        if (found_[0]) continue;
        if (matched_ < prefixLen) {
            if (c == (uint8_t)prefix[matched_]) matched_++;
            else matched_ = c == (uint8_t)prefix[0] ? 1 : 0;
            idLen_ = 0;
        } else if (((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_') && idLen_ < ID_MAX) { // "s032_relay" has digits
            id_[idLen_++] = (char)c;
        } else {
            if (c == ';' && idLen_ > 0) {
                memcpy(found_, id_, idLen_);
                found_[idLen_] = 0;
            }
            matched_ = c == (uint8_t)prefix[0] ? 1 : 0;
        }
    }
}

// "tdisplay_relay" -> length of "tdisplay"
static size_t boardLen(const char *build) {
    const char *u = strchr(build, '_');
    return u ? (size_t)(u - build) : strlen(build);
}

ImageVerdict ImageCheck::finish(const char *myBuild, uint16_t myChip, bool allowOtherBuild) const {
    if (total_ < HEADER || header_[0] != IMAGE_MAGIC) return ImageVerdict::NOT_APP;
    uint32_t desc = (uint32_t)header_[32] | ((uint32_t)header_[33] << 8) | ((uint32_t)header_[34] << 16) |
                    ((uint32_t)header_[35] << 24);
    if (desc != APP_DESC_MAGIC) return ImageVerdict::NOT_APP;
    if ((uint16_t)(header_[12] | (header_[13] << 8)) != myChip) return ImageVerdict::WRONG_CHIP;
    if (!found_[0]) return ImageVerdict::NO_MARKER;
    size_t n = boardLen(myBuild);
    if (boardLen(found_) != n || strncmp(found_, myBuild, n) != 0) return ImageVerdict::WRONG_BOARD;
    if (strcmp(found_, myBuild) != 0 && !allowOtherBuild) return ImageVerdict::OTHER_BUILD;
    return ImageVerdict::OK;
}

const char *imageVerdictText(ImageVerdict v) {
    switch (v) {
        case ImageVerdict::OK:          return "OK";
        case ImageVerdict::NOT_APP:     return "Not an update file (use the -update.bin or firmware.bin)";
        case ImageVerdict::WRONG_CHIP:  return "Built for a different chip";
        case ImageVerdict::NO_MARKER:   return "Not a MavSphere display firmware that supports updates";
        case ImageVerdict::WRONG_BOARD: return "Built for a different board";
        case ImageVerdict::OTHER_BUILD: return "A different build for this board: tick 'change build'";
    }
    return "?";
}
