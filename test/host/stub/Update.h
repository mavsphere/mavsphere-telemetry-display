#pragma once
#include <Arduino.h>
#include <vector>
#define UPDATE_SIZE_UNKNOWN 0xFFFFFFFF
struct UpdateStub{std::vector<uint8_t> data;int begun=0,ended=0,aborted=0;
 bool begin(size_t=UPDATE_SIZE_UNKNOWN){data.clear();begun++;return true;}
 size_t write(uint8_t*d,size_t n){data.insert(data.end(),d,d+n);return n;}
 bool end(bool=false){ended++;return true;} void abort(){aborted++;} const char*errorString(){return "flash error";}};
extern UpdateStub Update;
