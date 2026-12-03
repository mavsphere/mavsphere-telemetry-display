#pragma once
#include <string>
extern std::string mdns_name;
struct MDNSClass{bool begin(const char*n){mdns_name=n;return true;} void addService(const char*,const char*,int){}};
static MDNSClass MDNS;
