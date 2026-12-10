#pragma once
#include <lvgl.h>
#include "input.h"
#include "settings.h"

// On-device settings menu. Hold the primary button for 3 s to open it.
// Settings are in groups: "change" on a group opens it, and each group ends in
// "Back". The long hold also goes back to the top, and from there saves and exits.
//
//   Two buttons (T-Display):  A short = change value, A long = change back,
//                             B short = next item, B long = up / save and exit.
//   One button (BOOT on the round board): tap = change value, hold = next item,
//                             hold 3 s = up / save and exit.
//   Touch (round board):  tap the middle = change value (a group opens),
//                         tap < or > = previous / next item,
//                         tap Back (Save at the top level) = up / save and exit,
//                         swipe left / right = change value back / forward,
//                         swipe up / down = next / previous item.
// The last top-level item, "Save & exit", also exits when you "change" it.

constexpr uint8_t CONFIG_INFO_PAGES = 2;

// Fills `buf` with the text of one info page (Wi-Fi details, system status).
using InfoProvider = void (*)(uint8_t page, char *buf, size_t n);

struct ConfigOutcome {
    bool exit = false;      // leave the menu (settings should be saved)
    bool resetMax = false;  // "Reset max values" was chosen
    bool changed = false;   // a setting changed; apply it now
    bool startUpdate = false; // "Firmware update" was confirmed
    bool eraseLog = false;    // "Erase flight log" was confirmed
};

class ConfigUI {
public:
    void begin(lv_obj_t *parent, InfoProvider info);
    // Show the top level from its first item.
    void open(const Settings &s);
    ConfigOutcome handle(const InputEvent &ev, Settings &s);
    // Refresh live text (the info pages show changing values).
    void tick(const Settings &s);
    // The update asked for can't start now: say why.
    void refuseUpdate(const Settings &s, const char *why);
    // How the erase asked for went.
    void eraseResult(const Settings &s, const char *text);

private:
    void render(const Settings &s);
    void goUp(); // from a group to the top level
    void step(int d); // next (+1) or previous (-1) shown item in this list

    lv_obj_t *lblTitle_ = nullptr;
    lv_obj_t *lblName_ = nullptr;
    lv_obj_t *lblValue_ = nullptr;
    lv_obj_t *lblInfo_ = nullptr;
    lv_obj_t *lblHint_ = nullptr;
    lv_obj_t *lblBack_ = nullptr; // touch builds: the Back / Save button's text
    InfoProvider info_ = nullptr;
    uint8_t item_ = 0;
    uint8_t menu_ = 0, pos_ = 0, topPos_ = 0; // which list, and where in it
    uint8_t infoPage_ = 0;
    uint32_t doneUntilMs_ = 0;
    bool confirmUpdate_ = false;
    const char *refusal_ = nullptr;
    bool confirmErase_ = false;
    const char *eraseText_ = nullptr;
};
