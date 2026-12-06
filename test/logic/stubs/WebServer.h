#pragma once
#include "Arduino.h"
#include <functional>
enum{HTTP_GET,HTTP_POST}; enum{UPLOAD_FILE_START,UPLOAD_FILE_WRITE,UPLOAD_FILE_END,UPLOAD_FILE_ABORTED};
struct HTTPUpload{int status;uint8_t* buf;size_t currentSize;size_t totalSize;};
struct WebServer{WebServer(int){} typedef std::function<void()> H;
 void on(const char*,H){} void on(const char*,int,H){} void on(const char*,int,H,H){} void onNotFound(H){} void begin(){} void handleClient(){}
 void send(int,const char*,const String&){} void send(int,const char*,const char*){} void send_P(int,const char*,const char*){}
 String arg(const char*){return "";} bool hasArg(const char*){return false;} HTTPUpload& upload(){static HTTPUpload u;return u;}};
