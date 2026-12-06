#pragma once
#include <cstddef>
#include <cstdint>
#define UPDATE_SIZE_UNKNOWN 0
struct UpdateC{bool begin(size_t){return true;} size_t write(uint8_t*,size_t n){return n;} bool end(bool){return true;} void abort(){}}; extern UpdateC Update;
