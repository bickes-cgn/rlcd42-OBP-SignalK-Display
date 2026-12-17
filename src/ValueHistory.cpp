#include "ValueHistory.h"
#include <math.h>

ValueHistory valueHistory;

const uint32_t ValueHistory::rangeSeconds[RANGES] = {3600, 4 * 3600, 8 * 3600, 24 * 3600};

const char *ValueHistory::rangeName(int range) {
    static const char *names[RANGES] = {"1h", "4h", "8h", "24h"};
    return names[(range % RANGES + RANGES) % RANGES];
}

float ValueHistory::Series::point(int range, int i) const {
    // the ring holds the newest point at pos-1; index 0 = POINTS-1 intervals before that
    int missing = POINTS - count[range];
    if (i < missing) return NAN;
    int idx = (pos[range] - POINTS + i + POINTS) % POINTS;
    return data[range][idx];
}

void ValueHistory::track(GwApi::BoatValue *bv) {
    if (bv == nullptr || bv->getName().length() == 0 || find(bv) != nullptr) return;
    Series *s = new Series();
    s->bv = bv;
    unsigned long now = millis();
    for (int r = 0; r < RANGES; r++) {
        s->data[r] = new float[POINTS];
        for (int i = 0; i < POINTS; i++) s->data[r][i] = NAN;
        s->start[r] = now;
    }
    series.push_back(s);
}

const ValueHistory::Series *ValueHistory::find(const GwApi::BoatValue *bv) const {
    for (auto s : series) {
        if (s->bv == bv) return s;
    }
    return nullptr;
}

void ValueHistory::push(Series &s, int range, float v) {
    s.data[range][s.pos[range]] = v;
    s.pos[range] = (s.pos[range] + 1) % POINTS;
    if (s.count[range] < POINTS) s.count[range]++;
}

void ValueHistory::sample(unsigned long now) {
    for (auto sp : series) {
        Series &s = *sp;
        for (int r = 0; r < RANGES; r++) {
            unsigned long interval = rangeSeconds[r] * 1000UL / POINTS;
            // close finished intervals (more than one if the loop was blocked; gaps stay empty)
            int closed = 0;
            while (now - s.start[r] >= interval) {
                if (closed < POINTS) push(s, r, s.n[r] > 0 ? (float)(s.sum[r] / s.n[r]) : NAN);
                closed++;
                s.sum[r] = 0;
                s.n[r] = 0;
                s.start[r] += interval;
            }
            if (s.bv->valid && !isnan(s.bv->value)) {
                s.sum[r] += s.bv->value;
                s.n[r]++;
            }
        }
    }
}
