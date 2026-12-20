#include "BoardRtc.h"
#include <Wire.h>
#include <sys/time.h>

namespace BoardRtc {

static const uint8_t ADDR = 0x51;
static const uint8_t REG_SECONDS = 0x04; // seconds .. years: 0x04 .. 0x0A, BCD
static bool found = false;

static uint8_t bcd(uint8_t v) { return (uint8_t)((v / 10) << 4 | (v % 10)); }
static uint8_t dec(uint8_t v) { return (uint8_t)((v >> 4) * 10 + (v & 0x0F)); }

// days since 1970-01-01 for a civil date (H. Hinnant)
static long daysFromCivil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (long)doe - 719468;
}

bool present() { return found; }

time_t read() {
    if (!found) return 0;
    Wire.beginTransmission(ADDR);
    Wire.write(REG_SECONDS);
    if (Wire.endTransmission(false) != 0) return 0;
    if (Wire.requestFrom(ADDR, (uint8_t)7) != 7) return 0;
    uint8_t r[7];
    for (int i = 0; i < 7; i++) r[i] = Wire.read();
    if (r[0] & 0x80) return 0; // OS: the oscillator stopped, the time is lost
    int sec = dec(r[0] & 0x7F), min = dec(r[1] & 0x7F), hour = dec(r[2] & 0x3F);
    int day = dec(r[3] & 0x3F), month = dec(r[5] & 0x1F), year = 2000 + dec(r[6]);
    if (month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 || min > 59 || sec > 59) return 0;
    return (time_t)daysFromCivil(year, month, day) * 86400 + hour * 3600 + min * 60 + sec;
}

bool write(time_t utc) {
    if (!found || utc < PLAUSIBLE) return false;
    struct tm t;
    gmtime_r(&utc, &t);
    Wire.beginTransmission(ADDR);
    Wire.write(REG_SECONDS);
    Wire.write(bcd(t.tm_sec)); // also clears OS
    Wire.write(bcd(t.tm_min));
    Wire.write(bcd(t.tm_hour)); // 24-hour mode (default of control 1)
    Wire.write(bcd(t.tm_mday));
    Wire.write((uint8_t)t.tm_wday);
    Wire.write(bcd(t.tm_mon + 1));
    Wire.write(bcd(t.tm_year % 100));
    return Wire.endTransmission() == 0;
}

static int readReg(uint8_t reg) {
    Wire.beginTransmission(ADDR);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return -1;
    if (Wire.requestFrom(ADDR, (uint8_t)1) != 1) return -1;
    return Wire.read();
}

int control1() { return found ? readReg(0x00) : -1; }

bool begin() {
    Wire.beginTransmission(ADDR);
    found = Wire.endTransmission() == 0;
    if (!found) return false;
    // control 1: the clock must run (STOP = bit 5) in 24-hour mode (12_24 = bit 1)
    int c = readReg(0x00);
    if (c >= 0 && (c & 0x22)) {
        Wire.beginTransmission(ADDR);
        Wire.write((uint8_t)0x00);
        Wire.write((uint8_t)(c & ~0x22));
        Wire.endTransmission();
    }
    time_t t = read();
    if (t < PLAUSIBLE) return false;
    struct timeval tv = {t, 0};
    settimeofday(&tv, nullptr);
    return true;
}

} // namespace BoardRtc
