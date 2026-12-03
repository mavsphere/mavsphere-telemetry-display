#include "leds.h"

#if defined(LED_PIN)
#include <Adafruit_NeoPixel.h>

#ifndef LED_COUNT
#define LED_COUNT 8
#endif

static Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
static uint8_t level_ = 3;
static uint32_t previewUntil_ = 0;
static int lastFrame_ = -1;

// Level 1..5 -> strip brightness. Full white on 8 LEDs is about 0.5 A, so the
// top level is for daylight only.
static uint8_t brightnessFor(uint8_t level) {
    static const uint8_t b[6] = {0, 20, 50, 100, 160, 255};
    return b[level > 5 ? 5 : level];
}

void ledsBegin(uint8_t level) {
    strip.begin();
    ledsSetLevel(level);
    strip.clear();
    strip.show();
}

void ledsSetLevel(uint8_t level) {
    level_ = level;
    strip.setBrightness(brightnessFor(level));
    lastFrame_ = -1; // redraw
}

void ledsPreview(uint32_t ms) {
    previewUntil_ = millis() + ms;
    lastFrame_ = -1;
}

void ledsUpdate(const AlertState &a) {
    uint32_t now = millis();
    int frame;
    uint32_t colour = 0;
    bool halves = false;
    bool phase = false;

    if (now < previewUntil_) {
        frame = 100;
        colour = strip.Color(0, 255, 0);
    } else if (level_ == 0) {
        frame = 0;
    } else if (a.overspeed) {
        phase = (now / 125) % 2;
        frame = 10 + phase;
        colour = phase ? strip.Color(255, 0, 0) : 0;
    } else if (a.minHeight) {
        phase = (now / 125) % 2;
        frame = 50 + phase;
        colour = phase ? strip.Color(0, 0, 255) : 0;
    } else if (a.altitude) {
        phase = (now / 250) % 2;
        frame = 20 + phase;
        colour = phase ? strip.Color(255, 0, 255) : 0;
    } else if (a.battery) {
        phase = (now / 500) % 2;
        frame = 30 + phase;
        colour = phase ? strip.Color(255, 200, 0) : 0;
    } else if (a.gpsLost) {
        phase = (now / 500) % 2;
        frame = 60 + phase;
        colour = phase ? strip.Color(0, 255, 255) : 0;
    } else if (a.linkWeak) {
        phase = (now / 500) % 2;
        frame = 70 + phase;
        colour = phase ? strip.Color(255, 255, 255) : 0;
    } else if (a.linkLost) {
        halves = true;
        phase = (now / 500) % 2;
        frame = 40 + phase;
        colour = strip.Color(255, 120, 0);
    } else {
        frame = 0;
    }

    if (frame == lastFrame_) return; // nothing changed: no need to talk to the strip
    lastFrame_ = frame;

    strip.clear();
    if (halves) {
        for (int i = 0; i < LED_COUNT; i++) {
            if ((i < LED_COUNT / 2) == phase) strip.setPixelColor(i, colour);
        }
    } else if (colour) {
        strip.fill(colour);
    }
    strip.show();
}

#else
void ledsBegin(uint8_t) {}
void ledsSetLevel(uint8_t) {}
void ledsPreview(uint32_t) {}
void ledsUpdate(const AlertState &) {}
#endif
