#pragma once
#include <stdint.h>
struct TwoWire{void begin(int,int){} void beginTransmission(int){} void write(int){} int endTransmission(){return 2;}
 int requestFrom(uint8_t,uint8_t){return 0;} int read(){return 0;}};
static TwoWire Wire;
