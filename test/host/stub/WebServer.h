#pragma once
#include <Arduino.h>
#include <map>
#include <functional>
#define HTTP_GET 1
#define CONTENT_LENGTH_UNKNOWN ((size_t)-1)
#define HTTP_POST 3
typedef const char* PGM_P;
struct Req{std::map<std::string,std::string> args; std::string out; int code=0; std::string type; std::string location;};
extern Req req; extern std::map<std::string,std::function<void()>> routes;
extern std::function<void()> not_found;
enum HTTPUploadStatus{UPLOAD_FILE_START,UPLOAD_FILE_WRITE,UPLOAD_FILE_END,UPLOAD_FILE_ABORTED};
struct HTTPUpload{HTTPUploadStatus status;size_t currentSize;uint8_t buf[1436];};
extern HTTPUpload http_upload; extern std::function<void()> upload_handler;
struct WebServer{WebServer(int){}
 void on(const char*u,int m,std::function<void()> f){routes[std::string(m==HTTP_POST?"POST ":"GET ")+u]=f;}
 void on(const char*u,int m,std::function<void()> f,std::function<void()> up){on(u,m,f);upload_handler=up;}
 HTTPUpload&upload(){return http_upload;}
 void onNotFound(std::function<void()> f){not_found=f;} void begin(){} void handleClient(){}
 void setContentLength(size_t){} void sendContent(const char*b){req.out+=b;}
 void sendHeader(const char*k,const char*v){if(std::string(k)=="Location")req.location=v;}
 void sendHeader(const char*k,const String&v){sendHeader(k,v.c_str());}
 void send(int c,const char*t,const char*b){req.code=c;req.type=t;req.out=b;}
 void send(int c,const char*t,const String&b){req.code=c;req.type=t;req.out=b.s;}
 void send_P(int c,const char*t,const char*b){req.code=c;req.type=t;req.out=b;}
 bool hasArg(const char*k){return req.args.count(k);} String arg(const char*k){return String(req.args[k]);}};
