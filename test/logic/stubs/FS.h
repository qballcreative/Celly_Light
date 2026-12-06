#pragma once
#include "Arduino.h"
struct File { operator bool() const {return true;} size_t read(uint8_t*,size_t n){return n;} int available(){return 0;} size_t position(){return 0;} bool seek(size_t){return true;}
 size_t size(){return 0;} void close(){} size_t write(const uint8_t*,size_t n){return n;} const char* name(){return "";} File openNextFile(){return File();} bool isDirectory(){return true;} };
struct FSC { File open(const String&,const char* m="r"){return File();} File open(const char*,const char* m="r"){return File();} bool exists(const String&){return true;} bool exists(const char*){return true;}
 bool remove(const String&){return true;} bool rename(const char*,const String&){return true;} bool mkdir(const char*){return true;} size_t totalBytes(){return 0;} size_t usedBytes(){return 0;} bool begin(bool){return true;} };
