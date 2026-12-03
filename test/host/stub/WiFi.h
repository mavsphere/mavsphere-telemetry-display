#pragma once
#include <Arduino.h>
#define WIFI_AP 1
#define WIFI_STA 2
#define WL_CONNECTED 3
extern int wifi_clients; extern std::string ap_name, ap_pass;
struct WiFiClass{void mode(int){} bool softAP(const char*n,const char*p=nullptr,int=1){ap_name=n?n:"";ap_pass=p?p:"";return true;} void begin(const char*,const char*){} void begin(const char*){} void disconnect(){} int status(){return 3;}
 IPAddress softAPIP(){return IPAddress(192,168,4,1);} int softAPgetStationNum(){return wifi_clients;} IPAddress localIP(){return IPAddress(192,168,4,2);} int RSSI(){return -58;}};
static WiFiClass WiFi;
