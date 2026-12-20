// Real time clock PCF85063 of the board (I2C 0x51, Waveshare wiki), kept in UTC.
// It keeps the time from the internet (NTP) or from Signal K, so the clock is right after a
// restart without network, until the next time from the network arrives.
#pragma once
#include <Arduino.h>
#include <time.h>

namespace BoardRtc {

static const time_t PLAUSIBLE = 1735689600; // 2025-01-01: older times are not taken

bool present();              // after begin()
bool begin();                // Wire must be started; true when the system clock was set from the RTC
bool write(time_t utc);      // sets the RTC
time_t read();               // 0 when the RTC lost its time (oscillator stop) or is missing
int control1();              // register control 1, -1 when missing (diagnostics)

} // namespace BoardRtc
