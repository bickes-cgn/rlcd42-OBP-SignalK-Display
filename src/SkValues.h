// Signal K value store: binds boat values (and plain double variables) to
// Signal K paths, parses the delta messages of the stream API and builds the
// subscription message. No network code in here (see SkClient).
#pragma once
#include <Arduino.h>
#include <vector>
#include "GwApi.h"
#include "AppConfig.h"
#include "GwSynchronized.h"

// Thread safe: the network task feeds handleMessage(), the display loop calls apply().
class SkStore {
public:
    SkStore() { lock = xSemaphoreCreateMutex(); }
    void clear();
    // value definition "path" may hold alternatives ("a|b") and member selectors ("path#member")
    void bind(GwApi::BoatValue *bv, const ValueCfg &def);
    void bind(double *target, bool *validFlag, const String &path, double scale, double offset);
    void bindSatellites(const String &path) { satPath = path; }

    String subscribeMessage(int periodMs) const;   // JSON to send after connect
    bool handleMessage(const char *json, size_t len); // one text frame of the stream
    void apply(unsigned long now, unsigned long timeoutMs); // copy fresh values to their targets
    void invalidateAll();

    // UTC from navigation.datetime, kept running locally. 0 = unknown
    double utcNow(unsigned long now) const;

    GwBoatData boatData;        // satellites in view (updated in apply(), read by the pages)
    unsigned long rxMessages = 0;
    unsigned long rxValues = 0;
    unsigned long lastRx = 0;   // millis of the last delta

private:
    enum Special : uint8_t { NONE, DATE, TIME };
    struct Slot {
        GwApi::BoatValue *bv = nullptr;
        double *target = nullptr;
        bool *validFlag = nullptr;
        String path;
        String member;      // "" or member (may be nested: "position.latitude")
        Special special = NONE;
        double scale = 1;
        double offset = 0;
        double value = 0;
        unsigned long ts = 0;
        bool has = false;
        bool primary = true; // first alternative of its target
    };
    mutable SemaphoreHandle_t lock;
    std::vector<Slot> slots;
    String satPath;
    std::vector<GwSatInfo> pendingSats;
    bool satsChanged = false;
    double utcEpoch = 0;
    unsigned long utcMillis = 0;
    void addSlots(Slot proto, const String &pathSpec);
    void store(Slot &s, double v, unsigned long now);
};

// helpers (also used by the simulator)
bool parseIsoTime(const char *iso, double &epochSeconds);
