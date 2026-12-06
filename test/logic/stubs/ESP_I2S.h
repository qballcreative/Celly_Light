#pragma once
#include <cstdint>
#include <cstddef>
enum{I2S_MODE_STD,I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO};
struct I2SClass{void setPins(int,int,int){} bool begin(int,uint32_t,int,int){return true;} size_t write(const uint8_t*,size_t n){return n;}};
