// The RLCD board has no RGB LEDs / backlight; only the types remain.
#pragma once
#include <Arduino.h>
class Color {
public:
    uint8_t r, g, b;
    Color() : r(0), g(0), b(0) {}
    Color(uint8_t cr, uint8_t cg, uint8_t cb) : r(cr), g(cg), b(cb) {}
    bool operator==(const Color &o) const { return o.r == r && o.g == g && o.b == b; }
    bool operator!=(const Color &o) const { return !(*this == o); }
};
static const Color COLOR_GREEN(0, 255, 0);
static const Color COLOR_RED(255, 0, 0);
static const Color COLOR_BLUE(0, 0, 255);
static const Color COLOR_WHITE(255, 255, 255);
static const Color COLOR_BLACK(0, 0, 0);
enum BacklightMode { OFF, ON, SUN, BUS, TIME, KEY };
