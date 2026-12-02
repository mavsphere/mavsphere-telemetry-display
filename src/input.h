#pragma once
#include <Arduino.h>

// One input, however many buttons or touch panels the board has:
//   short press / tap -> NEXT (change instrument)
//   hold for 1.5 s    -> RESET_MAX (forget the recorded maximums)
enum class InputEvent { NONE, NEXT, RESET_MAX };

void inputBegin();
InputEvent inputPoll(); // call every loop
