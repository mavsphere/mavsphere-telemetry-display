#pragma once
#include <stdint.h>
#include <vector>
#define NEO_GRB 0
#define NEO_KHZ800 0
extern std::vector<std::vector<uint32_t>> led_frames; extern int led_brightness;
struct Adafruit_NeoPixel{int n; std::vector<uint32_t> px;
 Adafruit_NeoPixel(int n,int,int):n(n),px(n,0){} void begin(){} void setBrightness(uint8_t b){led_brightness=b;}
 uint32_t Color(uint8_t r,uint8_t g,uint8_t b){return ((uint32_t)r<<16)|((uint32_t)g<<8)|b;}
 void clear(){for(auto&p:px)p=0;} void fill(uint32_t c){for(auto&p:px)p=c;} void setPixelColor(int i,uint32_t c){px[i]=c;} void show(){led_frames.push_back(px);}};
