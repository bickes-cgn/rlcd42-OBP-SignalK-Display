#pragma once
#include "esp32_stub.h"
#define MSBFIRST 1
#define SPI_MODE0 0
struct SPISettings { SPISettings(uint32_t, int, int) {} };
struct SPIClass {
    size_t bytes = 0;
    std::vector<uint8_t> last; // payload of the last multi byte write
    void begin(int, int, int, int) {}
    void beginTransaction(SPISettings) {}
    void endTransaction() {}
    uint8_t transfer(uint8_t) { bytes++; return 0; }
    void writeBytes(const uint8_t *d, uint32_t n) { bytes += n; last.assign(d, d + n); }
};
extern SPIClass SPI;
