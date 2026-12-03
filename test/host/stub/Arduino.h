#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#ifdef __cplusplus
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <deque>
#include <map>
#include <string>
#include <algorithm>
#endif
#define PROGMEM
#define PSTR(x) x
#define RAD_TO_DEG 57.295779513082320876
#define SERIAL_8N1 0
#define OUTPUT 1
#define INPUT 0
#define INPUT_PULLUP 2
#define LOW 0
#define HIGH 1
#ifdef __cplusplus
extern "C" {
#endif
extern uint32_t fake_ms; extern int fake_pin[40];
static inline uint32_t millis(void){return fake_ms;}
#ifdef __cplusplus
}
static inline void delay(uint32_t m){fake_ms+=m;}
static inline void pinMode(int,int){}
static inline void digitalWrite(int,int){}
static inline int digitalRead(int p){return fake_pin[p];}
extern int bl_duty;
static inline void ledcSetup(int,int,int){} static inline void ledcAttachPin(int,int){} static inline void ledcWrite(int,int d){bl_duty=d;}
struct String{std::string s; String(const char*c=""):s(c){} String(const std::string&c):s(c){} const char*c_str()const{return s.c_str();} };
struct IPAddress{int a,b,c,d; IPAddress(int a=0,int b=0,int c=0,int d=0):a(a),b(b),c(c),d(d){} String toString()const{char t[32];snprintf(t,32,"%d.%d.%d.%d",a,b,c,d);return String(t);}};
struct EspClass{uint32_t getFreeHeap(){return 187000;}}; static EspClass ESP;
struct HardwareSerial{std::deque<uint8_t> q;
 void begin(uint32_t,int=0,int=-1,int=-1){} void setRxBufferSize(int){} void updateBaudRate(uint32_t){}
 int available(){return q.size();} int read(){int c=q.front();q.pop_front();return c;}
 void println(const char*){} void printf(const char*f,...){}};
extern HardwareSerial Serial, Serial1, Serial2;
#endif
