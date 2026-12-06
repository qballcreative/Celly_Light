#pragma once
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cmath>
#include <strings.h>
#include <string>
#include <algorithm>
using std::min; using std::max;
#define PI 3.14159265358979f
#define INPUT_PULLUP 2
#define LOW 0
#define constrain(a,l,h) ((a)<(l)?(l):((a)>(h)?(h):(a)))
typedef bool boolean;
extern uint32_t g_ms; inline uint32_t millis(){return g_ms;} inline void delay(uint32_t d){g_ms+=d;} inline int digitalRead(int){return 1;} inline void pinMode(int,int){}
class String { public: std::string s; String(){} String(const char*c):s(c?c:""){} String(const std::string&x):s(x){}
 String(int v):s(std::to_string(v)){} String(unsigned v):s(std::to_string(v)){} String(long v):s(std::to_string(v)){} String(unsigned long v):s(std::to_string(v)){}
 const char* c_str() const {return s.c_str();} unsigned length() const {return s.size();}
 int indexOf(char c,int from=0) const {auto p=s.find(c,from);return p==std::string::npos?-1:(int)p;}
 int indexOf(const char*c,int from=0) const {auto p=s.find(c,from);return p==std::string::npos?-1:(int)p;}
 String substring(int a,int b) const {return String(s.substr(a,b-a));} String substring(int a) const {return String(s.substr(a));}
 int lastIndexOf(char c) const {auto p=s.rfind(c);return p==std::string::npos?-1:(int)p;} String(float v,int){} void trim(){} void toUpperCase(){} bool endsWith(const char*x) const {return true;} bool startsWith(const char*) const {return true;}
 int toInt() const {return atoi(s.c_str());} float toFloat() const {return atof(s.c_str());}
 String& operator+=(const String&o){s+=o.s;return *this;} String& operator+=(const char*o){s+=o;return *this;} String& operator+=(char o){s+=o;return *this;}
 bool operator==(const String&o) const {return s==o.s;} bool operator==(const char*o) const {return s==o;} bool operator!=(const char*o) const {return s!=o;}
 char operator[](int i) const {return s[i];} void replace(const char*,const char*){}
};
inline String operator+(const String&a,const String&b){return String(a.s+b.s);} inline String operator+(const char*a,const String&b){return String(std::string(a)+b.s);} inline String operator+(const String&a,const char*b){return String(a.s+b);}
struct SerialC { void begin(int){} int available(){return 0;} int read(){return 0;} template<class...A> void printf(const char*,A...){} void println(const char*){} void println(const String&){} void print(const char*){} operator bool(){return true;} };
extern SerialC Serial;

#define PROGMEM
#define FPSTR(x) (x)
inline void configTime(long,int,const char*,const char*){}
struct ESPC{void restart(){}}; extern ESPC ESP;
#include <ctime>
#include <cstdlib>
#include <cctype>
inline size_t strlcpy(char*d,const char*s,size_t n){strncpy(d,s,n-1);d[n-1]=0;return strlen(s);}
typedef void* TaskHandle_t; inline void xTaskCreatePinnedToCore(void(*)(void*),const char*,int,void*,int,void*,int){}
inline void vTaskDelay(int){} inline int pdMS_TO_TICKS(int x){return x;}
