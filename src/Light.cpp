#include "Light.h"
#include <math.h>
#include "OBP60Extensions.h"

namespace Light {

static const int PWM_CHANNEL = 0;     // LEDC channel (the speaker uses I2S, not LEDC)
// 1 kHz: far above visible flicker, and slow enough for the big gate of the IRF3708. Its gate
// charge (24 nC) through 100 ohm takes about 2 us per edge; at 20 kHz the pulses of the lowest
// steps (0.3 us and 1.5 us) would be shorter than that and the light would stay dark.
static const int PWM_FREQ = 1000;     // Hz
static const int PWM_BITS = 14;       // step 1 (0.6 %) = 6 us on per ms
static bool isOn = false;
static int lvl = 5;

static void apply() {
    // perceived brightness is far from linear: gamma 2.2 makes the steps look even
    uint32_t maxDuty = (1u << PWM_BITS) - 1;
    uint32_t duty = 0;
    if (isOn) {
        double rel = pow((double)lvl / LEVELS, 2.2);
        duty = (uint32_t)lround(rel * maxDuty);
        if (duty < 1) duty = 1;
    }
#if defined(ARDUINO_ARCH_ESP32) && !defined(HW_OBP40)
    ledcWrite(PWM_CHANNEL, duty);
#else
    (void)duty;
#endif
    fram.write(FRAM_LIGHT_ON, isOn ? 1 : 0);
    fram.write(FRAM_LIGHT_LEVEL, (uint8_t)lvl);
}

void begin() {
    isOn = fram.read(FRAM_LIGHT_ON) == 1;
    lvl = fram.read(FRAM_LIGHT_LEVEL);
    if (lvl < 1 || lvl > LEVELS) lvl = 5;
#if defined(ARDUINO_ARCH_ESP32) && !defined(HW_OBP40)
    ledcSetup(PWM_CHANNEL, PWM_FREQ, PWM_BITS);
    ledcAttachPin(LIGHT_PIN, PWM_CHANNEL);
#endif
    apply();
}

bool on() { return isOn; }
int level() { return lvl; }
int percent() { return isOn ? lvl * 100 / LEVELS : 0; }

void set(bool newOn, int newLevel) {
    isOn = newOn;
    if (newLevel < 1) newLevel = 1;
    if (newLevel > LEVELS) newLevel = LEVELS;
    lvl = newLevel;
    apply();
}

void toggle() { set(!isOn, lvl); }

void step(int delta) {
    if (!isOn) {
        if (delta > 0) set(true, lvl); // "+" while off: switch on at the last brightness
        return;
    }
    set(true, lvl + delta);
}

} // namespace Light
