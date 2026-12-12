#pragma once
#include "Arduino.h"
#define HTTPC_DISABLE_FOLLOW_REDIRECTS 0
#define HTTPC_FORCE_FOLLOW_REDIRECTS 2
struct Stream{virtual ~Stream(){} virtual int available(){return 0;} virtual int read(){return -1;} virtual int peek(){return -1;} virtual size_t write(uint8_t){return 0;} void setTimeout(unsigned long){} bool connected(){return false;}}; struct HTTPClient{void setFollowRedirects(int){} void useHTTP10(bool){} void setTimeout(int){} template<class C> bool begin(C&,const String&){return true;} int GET(){return 200;} int POST(const String&){extern int g_posts; g_posts++; return 200;}
 Stream& getStream(){static Stream s;return s;} void end(){} void addHeader(const char*,const String&){}
 void setUserAgent(const String&){} void collectHeaders(const char**, size_t){} String header(const char*){return String();} static String errorToString(int){return String();}};
