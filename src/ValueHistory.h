// Long-term history of a few boat values for the PowerHistory page.
// Every tracked value keeps one ring buffer per time range (1 h, 4 h, 8 h, 24 h)
// with POINTS averages each, so every range can be drawn at full resolution.
// Recording runs all the time, not only while the page is shown.
// The history lives in RAM and starts empty after a restart.
#pragma once
#include <Arduino.h>
#include <vector>
#include "GwApi.h"

class ValueHistory {
public:
    static const int RANGES = 4;
    static const int POINTS = 360;
    static const uint32_t rangeSeconds[RANGES];
    static const char *rangeName(int range);

    struct Series {
        GwApi::BoatValue *bv = nullptr;
        float *data[RANGES] = {};      // POINTS values each, NAN = no data
        int pos[RANGES] = {};          // next write position
        int count[RANGES] = {};        // stored points (<= POINTS)
        double sum[RANGES] = {};       // running average of the current interval
        int n[RANGES] = {};
        unsigned long start[RANGES] = {}; // millis at the start of the current interval
        // i-th point of a range, 0 = oldest of the POINTS (NAN if not yet recorded)
        float point(int range, int i) const;
    };

    void track(GwApi::BoatValue *bv);           // add a value (once per value)
    void sample(unsigned long now);             // call about once per second
    const Series *find(const GwApi::BoatValue *bv) const;

private:
    std::vector<Series *> series;
    void push(Series &s, int range, float v);
};

extern ValueHistory valueHistory;
