#pragma once
#include <stdint.h>
#include <map>
#include <string>
extern std::map<std::string,double> nvs;
extern std::map<std::string,std::string> strs;
#include <string.h>
struct Preferences{void begin(const char*,bool){}
 uint8_t getUChar(const char*k,uint8_t d){return nvs.count(k)?(uint8_t)nvs[k]:d;} void putUChar(const char*k,uint8_t v){nvs[k]=v;}
 bool isKey(const char*k){return nvs.count(k)||strs.count(k);} size_t getString(const char*k,char*buf,size_t n){if(!strs.count(k))return 0;strncpy(buf,strs[k].c_str(),n);buf[n-1]=0;return strlen(buf);}
 void putString(const char*k,const char*v){strs[k]=v;}
 size_t putBytes(const char*k,const void*v,size_t n){strs[k]=std::string((const char*)v,n);writes()++;return n;}
 size_t getBytes(const char*k,void*buf,size_t n){if(!strs.count(k)||strs[k].size()>n)return 0;memcpy(buf,strs[k].data(),strs[k].size());return strs[k].size();}
 static int &writes(){static int w=0;return w;}
 float getFloat(const char*k,float d){return nvs.count(k)?(float)nvs[k]:d;} void putFloat(const char*k,float v){nvs[k]=v;}};
