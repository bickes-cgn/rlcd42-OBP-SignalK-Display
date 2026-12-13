// Driver for the 4.2" reflective LCD (ST7305, 300x400 native, used in landscape 400x300)
#pragma once
#include <Arduino.h>

class RlcdPanel {
public:
    bool begin();
    // frame: 400x300, 1 bit per pixel, rows top to bottom, MSB = left pixel, bit set = white
    void show(const uint8_t *frame);
    void setPower(bool on);

private:
    uint8_t *panelBuf = nullptr;
    void command(uint8_t cmd, const uint8_t *data = nullptr, size_t len = 0);
};
