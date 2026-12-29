#include "SkValues.h"
#include <ArduinoJson.h>

// days since 1970-01-01 for a civil date (proleptic Gregorian calendar)
static long daysFromCivil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097L + (long)doe - 719468L;
}

// "2026-12-13T10:16:03.250Z" -> seconds since 1970 (UTC)
bool parseIsoTime(const char *iso, double &epochSeconds) {
    if (iso == nullptr) return false;
    int y, mo, d, h, mi;
    double s = 0;
    if (sscanf(iso, "%d-%d-%dT%d:%d:%lf", &y, &mo, &d, &h, &mi, &s) < 5) return false;
    if (mo < 1 || mo > 12 || d < 1 || d > 31 || y < 1970) return false;
    epochSeconds = daysFromCivil(y, mo, d) * 86400.0 + h * 3600.0 + mi * 60.0 + s;
    return true;
}

void SkStore::clear() {
    GWSYNCHRONIZED(&lock);
    slots.clear();
    satPath = "";
}

void SkStore::addSlots(Slot proto, const String &pathSpec) {
    int start = 0;
    bool first = true;
    while (start <= (int)pathSpec.length()) {
        int end = pathSpec.indexOf('|', start);
        if (end < 0) end = pathSpec.length();
        String part = pathSpec.substring(start, end);
        part.trim();
        start = end + 1;
        if (part.length() == 0) continue;
        Slot s = proto;
        s.primary = first;
        first = false;
        int hash = part.indexOf('#');
        if (hash >= 0) {
            s.path = part.substring(0, hash);
            s.member = part.substring(hash + 1);
            if (s.member == "date") { s.special = DATE; s.member = ""; }
            else if (s.member == "time") { s.special = TIME; s.member = ""; }
        } else {
            s.path = part;
        }
        slots.push_back(s);
    }
}

void SkStore::bind(GwApi::BoatValue *bv, const ValueCfg &def) {
    if (bv == nullptr) return;
    GWSYNCHRONIZED(&lock);
    bv->setFormat(def.format);
    Slot proto;
    proto.bv = bv;
    proto.scale = def.scale == 0 ? 1 : def.scale;
    addSlots(proto, def.path);
}

void SkStore::bind(double *target, bool *validFlag, const String &path, double scale, double offset) {
    GWSYNCHRONIZED(&lock);
    Slot proto;
    proto.target = target;
    proto.validFlag = validFlag;
    proto.scale = scale;
    proto.offset = offset;
    addSlots(proto, path);
}

String SkStore::subscribeMessage(int periodMs) const {
    GWSYNCHRONIZED(&lock);
    JsonDocument doc;
    doc["context"] = "vessels.self";
    JsonArray sub = doc["subscribe"].to<JsonArray>();
    std::vector<String> done;
    auto add = [&](const String &path) {
        if (path.length() == 0) return;
        for (const auto &d : done) {
            if (d == path) return;
        }
        done.push_back(path);
        JsonObject o = sub.add<JsonObject>();
        o["path"] = path;
        o["period"] = periodMs;
        o["policy"] = "fixed";
    };
    for (const auto &s : slots) add(s.path);
    add(satPath);
    String out;
    serializeJson(doc, out);
    return out;
}

void SkStore::store(Slot &s, double v, unsigned long now) {
    s.value = v * s.scale + s.offset;
    s.ts = now;
    s.has = true;
    rxValues++;
}

bool SkStore::handleMessage(const char *json, size_t len) {
    JsonDocument doc;
    if (deserializeJson(doc, json, len)) return false;
    JsonArray updates = doc["updates"];
    if (updates.isNull()) return false; // hello message or reply
    GWSYNCHRONIZED(&lock);
    unsigned long now = millis();
    rxMessages++;
    lastRx = now;
    for (JsonObject upd : updates) {
        for (JsonObject item : upd["values"].as<JsonArray>()) {
            const char *path = item["path"];
            if (path == nullptr) continue;
            JsonVariant value = item["value"];
            if (satPath.length() > 0 && satPath == path) {
                pendingSats.clear();
                for (JsonObject js : value["satellites"].as<JsonArray>()) {
                    GwSatInfo sat;
                    sat.PRN = js["id"] | 0;
                    sat.Elevation = (uint32_t)lround((js["elevation"] | 0.0) * RAD_TO_DEG);
                    sat.Azimut = (uint32_t)lround((js["azimuth"] | 0.0) * RAD_TO_DEG);
                    sat.SNR = (uint32_t)lround(js["SNR"] | 0.0);
                    sat.validTill = now + 10000;
                    pendingSats.push_back(sat);
                }
                satsChanged = true;
                continue;
            }
            for (auto &s : slots) {
                if (s.path != path) continue;
                JsonVariant v = value;
                if (s.member.length() > 0) {
                    // walk down nested members: "position.latitude"
                    int start = 0;
                    while (start < (int)s.member.length() && !v.isNull()) {
                        int end = s.member.indexOf('.', start);
                        if (end < 0) end = s.member.length();
                        v = v[s.member.substring(start, end)];
                        start = end + 1;
                    }
                }
                if (s.special != NONE) {
                    double epoch;
                    if (parseIsoTime(v.as<const char *>(), epoch)) {
                        utcEpoch = epoch;
                        utcMillis = now;
                        double days = floor(epoch / 86400.0);
                        store(s, s.special == DATE ? days : epoch - days * 86400.0, now);
                    }
                } else if (v.is<double>() || v.is<long>()) {
                    store(s, v.as<double>(), now);
                } else if (v.is<bool>()) {
                    store(s, v.as<bool>() ? 1 : 0, now);
                } else if (v.isNull()) {
                    s.has = false; // the server reports "no value"
                }
            }
        }
    }
    return true;
}

// Tank, battery, heater, temperature: such sensors often send only every 30 s or so. They get
// more time; navigation data (position, speed, depth, wind) must not stay when it stops.
static const unsigned long SLOW_TIMEOUT_MS = 90000;
static bool slowPath(const String &path) {
    return path.startsWith("electrical.") || path.startsWith("tanks.") || path.startsWith("environment.inside.") ||
           path.startsWith("environment.outside.") || path.startsWith("environment.water.");
}

void SkStore::apply(unsigned long now, unsigned long timeoutMs) {
    GWSYNCHRONIZED(&lock);
    if (satsChanged) {
        boatData.satList.sats = pendingSats;
        satsChanged = false;
    }
    // first reset all targets, then let the first fresh alternative win
    for (auto &s : slots) {
        if (!s.primary) continue;
        if (s.bv) s.bv->valid = false;
        if (s.validFlag) *s.validFlag = false;
    }
    for (auto &s : slots) {
        if (!s.has || (now - s.ts) > (slowPath(s.path) ? max(timeoutMs, SLOW_TIMEOUT_MS) : timeoutMs)) continue;
        if (s.bv) {
            if (s.bv->valid) continue; // an earlier alternative already delivered
            s.bv->value = s.value;
            s.bv->valid = true;
        } else if (s.target) {
            if (s.validFlag) {
                if (*s.validFlag) continue;
                *s.validFlag = true;
            }
            *s.target = s.value;
        }
    }
}

void SkStore::invalidateAll() {
    GWSYNCHRONIZED(&lock);
    for (auto &s : slots) s.has = false;
    pendingSats.clear();
    satsChanged = true;
}

double SkStore::utcNow(unsigned long now) const {
    GWSYNCHRONIZED(&lock);
    if (utcEpoch == 0) return 0;
    return utcEpoch + (now - utcMillis) / 1000.0;
}
