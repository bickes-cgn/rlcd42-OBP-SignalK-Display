// Log messages: go to the serial port and into a ring buffer that the web interface shows
// (/log). The buffer is kept in RTC memory, so it survives a restart and a crash, but not
// switching off.
#pragma once
#include <Arduino.h>

class LogBuffer : public Print {
public:
    void begin();               // call once in setup(), before the first message
    size_t write(uint8_t c) override { return write(&c, 1); }
    size_t write(const uint8_t *data, size_t len) override;
    String text();              // oldest first
    using Print::write;
};

extern LogBuffer logBook;
