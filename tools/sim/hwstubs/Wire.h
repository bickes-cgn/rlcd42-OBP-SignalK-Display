#pragma once
#include "esp32_stub.h"
struct TwoWire {
    void begin(int, int) {}
    void beginTransmission(uint8_t) {}
    size_t write(uint8_t) { return 1; }
    uint8_t endTransmission() { return 2; } // no device answers
    uint8_t requestFrom(uint8_t, uint8_t) { return 0; }
    int read() { return 0; }
};
extern TwoWire Wire;
