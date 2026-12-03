#pragma once
#include <string>
#include "WiFi.h"
extern std::string air; // "the air": what the relay sent, what clients receive
struct WiFiUDP{size_t rd=0;
 void begin(int){} void beginPacket(IPAddress,int){} void write(const uint8_t*d,size_t n){air.append((const char*)d,n);} void endPacket(){}
 int parsePacket(){return rd<air.size()?air.size()-rd:0;}
 int read(uint8_t*b,size_t m){size_t n=std::min(m,air.size()-rd);memcpy(b,air.data()+rd,n);rd+=n;return n;}};
