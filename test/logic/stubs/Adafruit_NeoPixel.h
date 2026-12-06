#pragma once
#include <cstdint>
#define NEO_GRB 0
#define NEO_KHZ800 0
struct Adafruit_NeoPixel { Adafruit_NeoPixel(int,int,int){} void begin(){} void updateLength(int){} void setBrightness(uint8_t){} void setPixelColor(int,uint8_t,uint8_t,uint8_t){} void clear(){} void show(){} };
