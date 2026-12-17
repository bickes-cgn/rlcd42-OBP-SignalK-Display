// Display light: LED strip beside the reflective display ("Streiflicht"),
// switched by a MOSFET at GPIO17 with PWM (20 kHz, inaudible).
// GPIO17 must not drive LEDs directly: it delivers 3.3 V and a few mA only.
// State (on/off and brightness step) is kept in the FRAM replacement, so it
// survives a restart.
#pragma once
#include <Arduino.h>

#define LIGHT_PIN 17
#define FRAM_LIGHT_ON 0x0010
#define FRAM_LIGHT_LEVEL 0x0011

namespace Light {
static const int LEVELS = 10;   // brightness steps 1..10 = 10 .. 100 %

void begin();                   // after the FRAM data has been loaded
bool on();
int level();                    // 1..LEVELS
int percent();                  // 0 when off
void set(bool on, int level);
void toggle();
void step(int delta);           // brighter (+1) / darker (-1); brighter switches on
}
