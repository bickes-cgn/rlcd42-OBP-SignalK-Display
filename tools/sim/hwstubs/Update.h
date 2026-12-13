#pragma once
#include "esp32_stub.h"
#define UPDATE_SIZE_UNKNOWN 0xFFFFFFFF
struct UpdateClass {
    bool begin(size_t) { return true; }
    size_t write(uint8_t *, size_t n) { return n; }
    bool end(bool) { return true; }
    bool hasError() { return false; }
    void printError(Print &) {}
};
extern UpdateClass Update;
