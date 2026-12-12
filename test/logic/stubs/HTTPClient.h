#pragma once
#include "Arduino.h"
#define HTTPC_DISABLE_FOLLOW_REDIRECTS 0
#define HTTPC_FORCE_FOLLOW_REDIRECTS 2
struct Stream{void setTimeout(unsigned long){}}; struct HTTPClient{void setFollowRedirects(int){} void useHTTP10(bool){} void setTimeout(int){} template<class C> bool begin(C&,const String&){return true;} int GET(){return 200;} int POST(const String&){extern int g_posts; g_posts++; return 200;}
 Stream& getStream(){static Stream s;return s;} void end(){} void addHeader(const char*,const String&){}
 void setUserAgent(const String&){} void collectHeaders(const char**, size_t){} String header(const char*){return String();} static String errorToString(int){return String();}};
