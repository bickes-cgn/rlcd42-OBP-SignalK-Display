// Long-term history of a few boat values for the PowerHistory page.
// Every tracked value keeps one ring buffer per time range (1 h, 4 h, 8 h, 24 h)
// with POINTS averages each, so every range can be drawn at full resolution.
// Recording runs all the time, not only while the page is shown.
// The history lives in RAM and starts empty after a restart.
//
// Demo mode (setting "useSimuData"): the values come from a small model of a
// boat battery with solar charger instead of Signal K, and the history starts
// with DEMO_PRELOAD seconds of recorded data.
#pragma once
#include <Arduino.h>
#include <vector>
#include "GwApi.h"

class ValueHistory {
public:
    static const int RANGES = 4;
    static const int POINTS = 360;
    static const uint32_t rangeSeconds[RANGES];
    static const uint32_t DEMO_PRELOAD = 4 * 3600;
    static const char *rangeName(int range);

    // what a value stands for in demo mode (slot of the PowerHistory page)
    enum DemoKind { DEMO_NONE = -1, DEMO_SOC = 0, DEMO_CURRENT = 1, DEMO_SOLAR_VOLTAGE = 2 };

    struct Series {
        GwApi::BoatValue *bv = nullptr;
        int kind = DEMO_NONE;
        float *data[RANGES] = {};      // POINTS values each, NAN = no data
        int pos[RANGES] = {};          // next write position
        int count[RANGES] = {};        // stored points (<= POINTS)
        double sum[RANGES] = {};       // running average of the current interval
        int n[RANGES] = {};
        unsigned long start[RANGES] = {}; // millis at the start of the current interval
        // i-th point of a range, 0 = oldest of the POINTS (NAN if not yet recorded)
        float point(int range, int i) const;
    };

    void track(GwApi::BoatValue *bv, int kind = DEMO_NONE); // add a value (once per value)
    void startDemo(unsigned long now, double capacityAh);  // after all track() calls
    bool demo() const { return demoOn; }
    void sample(unsigned long now);             // call about once per second
    const Series *find(const GwApi::BoatValue *bv) const;

private:
    std::vector<Series *> series;
    void push(Series &s, int range, float v);
    void feed(Series &s, unsigned long now, bool valid, double v);

    // demo model
    bool demoOn = false;
    double demoCapacity = 100;  // Ah
    unsigned long demoT0 = 0;   // millis at demo time 0 (09:00 local)
    unsigned long demoLast = 0; // millis of the last model step
    double demoSoc = 62;        // %
    double demoValue[3] = {};   // SOC %, battery current A (+ = charging), panel voltage V
    void demoStep(unsigned long now);
};

extern ValueHistory valueHistory;
