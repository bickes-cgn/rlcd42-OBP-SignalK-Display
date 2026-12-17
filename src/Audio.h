// Tones on the speaker of the board: ES8311 codec (set up over I2C) fed by the
// I2S unit of the ESP32, amplifier switched on GPIO46 only while a tone plays.
#pragma once
#include <Arduino.h>

namespace Audio {
// Wire must already run on the board I2C pins. volume 0..100 (0 = no sound at all).
// Returns false if the codec does not answer; tones are then ignored.
bool begin(int volume);
// queue a tone; does not wait (a full queue drops the tone)
void tone(uint32_t frequency, uint32_t durationMs);
bool available();
#ifdef SIMULATOR
}
#include <vector>
namespace Audio {
struct Played { uint32_t frequency, duration; };
extern std::vector<Played> played;  // test access
#endif
}
