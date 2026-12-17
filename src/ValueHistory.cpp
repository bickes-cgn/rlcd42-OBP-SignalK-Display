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

void ValueHistory::track(GwApi::BoatValue *bv, int kind) {
    if (bv == nullptr || bv->getName().length() == 0 || find(bv) != nullptr) return;
    Series *s = new Series();
    s->bv = bv;
    s->kind = kind;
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

void ValueHistory::feed(Series &s, unsigned long now, bool valid, double v) {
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
        if (valid && !isnan(v)) {
            s.sum[r] += v;
            s.n[r]++;
        }
    }
}

void ValueHistory::sample(unsigned long now) {
    if (demoOn) {
        demoStep(now);
        for (auto sp : series) {
            if (sp->kind < 0 || sp->kind > 2) continue;
            sp->bv->value = demoValue[sp->kind]; // shown on the page and in the web interface
            sp->bv->valid = true;
        }
    }
    for (auto sp : series) feed(*sp, now, sp->bv->valid, sp->bv->value);
}

// --- demo -----------------------------------------------------------------------
// repeatable noise in -1..1 for an integer step
static double noise(uint32_t n) {
    n ^= n >> 16;
    n *= 0x7feb352dU;
    n ^= n >> 15;
    n *= 0x846ca68bU;
    n ^= n >> 16;
    return (n & 0xffff) / 32767.5 - 1.0;
}

void ValueHistory::demoStep(unsigned long now) {
    double t = (double)(unsigned long)(now - demoT0) / 1000.0; // seconds since 09:00
    double dt = (double)(unsigned long)(now - demoLast) / 1000.0;
    demoLast = now;
    if (dt > 600) dt = 600;
    uint32_t step = (uint32_t)(t / 5);

    // sun: 06:00 .. 20:00, passing clouds
    double hour = fmod(9.0 + t / 3600.0, 24.0);
    double sun = (hour > 6 && hour < 20) ? sin(M_PI * (hour - 6) / 14.0) : 0;
    double cloud = 0.72 + 0.28 * sin(t / 650.0) * sin(t / 2300.0 + 1.3);
    if (sin(t / 1700.0) > 0.85) cloud *= 0.35;                 // thick cloud now and then
    double light = sun * cloud * (1 + 0.04 * noise(step));
    if (light < 0) light = 0;

    // consumers: base load, fridge cycling, a big consumer every 90 min for 3 min
    double load = 1.6 + 0.15 * noise(step + 77);
    if (fmod(t, 1800) < 720) load += 4.2;                     // fridge
    if (fmod(t + 2400, 5400) < 180) load += 22;               // water maker / microwave
    // the charger throttles when the battery is full
    double solarA = 14.0 * light;
    if (demoSoc > 98) solarA = fmin(solarA, load + 0.3);
    double current = solarA - load;

    demoSoc += current * dt / 3600.0 / demoCapacity * 100.0;
    if (demoSoc > 100) demoSoc = 100;
    if (demoSoc < 15) demoSoc = 15;

    // panel voltage: MPP voltage under load, open circuit when throttled, ~0 at night
    double panelV;
    if (light < 0.01) panelV = 0.4 * light / 0.01;
    else if (demoSoc > 98) panelV = 21.2 + 0.4 * light;
    else panelV = 16.8 + 1.6 * fmin(light * 4, 1.0) + 0.15 * noise(step + 991);

    demoValue[DEMO_SOC] = demoSoc;
    demoValue[DEMO_CURRENT] = current;
    demoValue[DEMO_SOLAR_VOLTAGE] = panelV;
}

void ValueHistory::startDemo(unsigned long now, double capacityAh) {
    demoOn = true;
    demoCapacity = capacityAh > 1 ? capacityAh : 100;
    demoSoc = 62;
    // start the model DEMO_PRELOAD seconds in the past (unsigned arithmetic wraps correctly)
    unsigned long begin = now - DEMO_PRELOAD * 1000UL;
    demoT0 = begin;
    demoLast = begin;
    for (auto sp : series) {
        for (int r = 0; r < RANGES; r++) {
            sp->start[r] = begin;
            sp->sum[r] = 0;
            sp->n[r] = 0;
        }
    }
    // record the past in steps of 5 s, as if the device had been running
    const uint32_t stepMs = 5000;
    for (uint32_t k = 0; k < DEMO_PRELOAD * 1000UL / stepMs; k++) {
        unsigned long t = begin + k * stepMs;
        demoStep(t);
        for (auto sp : series) {
            bool demoValueOk = sp->kind >= 0 && sp->kind <= 2;
            feed(*sp, t, demoValueOk, demoValueOk ? demoValue[sp->kind] : NAN);
        }
    }
}
