// 4.2" e-paper (GDEY042T81, SSD1683) of the OBP40. A refresh blocks for 0.5 .. 2 s, so it
// runs in its own task: show() only hands over the newest frame.
#pragma once
#include <Arduino.h>

class EpdPanel {
public:
    bool begin();
    // frame: 400x300, 1 bit per pixel, rows top to bottom, MSB = left pixel, bit set = white
    void show(const uint8_t *frame);

private:
    static void taskFunction(void *self);
    void run();
    uint8_t *pending = nullptr, *current = nullptr, *shown = nullptr;
    SemaphoreHandle_t lock = nullptr;
    TaskHandle_t task = nullptr;
};
