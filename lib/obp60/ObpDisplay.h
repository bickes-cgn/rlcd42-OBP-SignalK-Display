// 1-bit frame buffer with the subset of the GxEPD2 interface that the OBP60
// pages call. Drawing is plain Adafruit GFX; nextPage() hands the finished
// frame to whatever panel driver has been registered (ST7305 on the board,
// a PNG writer in the desktop simulator).
#pragma once
#include <Adafruit_GFX.h>
#include <functional>
#include "OBP60Hardware.h"

class ObpDisplay : public GFXcanvas1 {
public:
    typedef std::function<void(const uint8_t *frame, uint16_t w, uint16_t h)> FlushFunction;
    ObpDisplay() : GFXcanvas1(GxEPD_WIDTH, GxEPD_HEIGHT) {}
    void setFlush(FlushFunction f) { flusher = f; }
    // GxEPD2 compatibility (no-ops on a memory LCD)
    void init(uint32_t = 0, bool = true, uint16_t = 0, bool = false) {}
    void setFullWindow() {}
    void setPartialWindow(uint16_t, uint16_t, uint16_t, uint16_t) {}
    void firstPage() {}
    bool nextPage() {
        if (flusher) flusher(getBuffer(), GxEPD_WIDTH, GxEPD_HEIGHT);
        return false;
    }
    void hibernate() {}
    void powerOff() {}
private:
    FlushFunction flusher;
};
