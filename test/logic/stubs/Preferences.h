#pragma once
#include "Arduino.h"
struct Preferences { bool begin(const char*,bool){return true;} void end(){} bool isKey(const char*){return true;}
 String getString(const char*,const String&d){return d;} String getString(const char*,const char*d){return String(d);}
 uint8_t getUChar(const char*,uint8_t d){return d;} uint16_t getUShort(const char*,uint16_t d){return d;} uint32_t getULong(const char*,uint32_t d){return d;} bool getBool(const char*,bool d){return d;}
 int32_t getInt(const char*,int32_t d){return d;} size_t putInt(const char*,int32_t){return 4;} uint32_t getUInt(const char*,uint32_t d){return d;} size_t putUInt(const char*,uint32_t){return 4;}
 size_t putString(const char*,const char*){return 1;} size_t putString(const char*,const String&){return 1;} size_t putUChar(const char*,uint8_t){return 1;} size_t putUShort(const char*,uint16_t){return 1;} size_t putULong(const char*,uint32_t){return 1;} size_t putBool(const char*,bool){return 1;} bool remove(const char*){return true;} };
