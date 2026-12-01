#pragma once
#include <Arduino.h>

// "Next instrument" input: a tap on the touch panel (CST816D) or a press of
// the BOOT button. Boards without touch just use the button.
void inputBegin();

// True once for each new tap or press.
bool inputNextPressed();
