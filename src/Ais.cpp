#include "Ais.h"
#ifdef ARDUINO_ARCH_ESP32
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <time.h>
#include "LogBuffer.h"

namespace Ais {

static const long MAX_AGE_S = 300;          // older positions are not shown
static const long MAX_AGE_STILL_S = 900;    // moored vessels send rarely
static const unsigned long PERIOD_MS = 10000;
static const unsigned long BACKGROUND_MS = 20000;
static const unsigned long KEEP_MS = 60000; // list is dropped when the server does not answer

struct PsAllocator : ArduinoJson::Allocator {
    void *allocate(size_t n) override { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM); }
    void deallocate(void *p) override { heap_caps_free(p); }
    void *reallocate(void *p, size_t n) override { return heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM); }
};
static PsAllocator psram;

static String (*serverFn)() = nullptr;
static String (*tokenFn)() = nullptr;
static SemaphoreHandle_t lock = nullptr;
static Ship list[MAX_SHIPS], work[MAX_SHIPS];
static int count = 0;
static volatile unsigned long wanted = 0, loaded = 0;

static const unsigned long TRACK_KEEP_MS = 30UL * 60 * 1000; // age of the oldest point
static const unsigned long TRACK_STEP_MS = 20000;
struct Track {
    uint32_t id;
    unsigned long seen;
    int count;
    Point p[TRACK_POINTS];
    unsigned long t[TRACK_POINTS]; // millis() of each point
};
static Track *tracks = nullptr; // MAX_SHIPS slots in PSRAM

struct Seen {
    char name[21];
    unsigned long at;
};
static const int SEEN = 8;
static Seen seen[SEEN]; // vessels seen moving; an empty name = unused

static void remember(const Ship &s) {
    if (!s.name[0]) return;
    int slot = 0;
    for (int i = 0; i < SEEN; i++) {
        if (!strcmp(seen[i].name, s.name)) {
            slot = i;
            break;
        }
        // else an unused slot, or the one not seen for the longest time
        if (seen[slot].name[0] && (!seen[i].name[0] || millis() - seen[i].at > millis() - seen[slot].at)) slot = i;
    }
    strlcpy(seen[slot].name, s.name, sizeof(seen[slot].name));
    seen[slot].at = millis();
}

static void addToTrack(const Ship &s) {
    if (!tracks || !s.id) return;
    unsigned long now = millis();
    Track *t = nullptr, *unused = nullptr;
    for (int i = 0; i < MAX_SHIPS; i++) {
        Track &c = tracks[i];
        if (c.id && now - c.seen > TRACK_KEEP_MS) c.id = 0;
        if (c.id == s.id) t = &c;
        else if (!c.id && !unused) unused = &c;
    }
    if (!t) {
        if (!unused) return;
        t = unused;
        t->id = s.id;
        t->count = 0;
    }
    t->seen = now;
    int old = 0;
    while (old < t->count && now - t->t[old] > TRACK_KEEP_MS) old++;
    if (old) {
        t->count -= old;
        memmove(t->p, t->p + old, t->count * sizeof(Point));
        memmove(t->t, t->t + old, t->count * sizeof(unsigned long));
    }
    if (t->count) {
        if (now - t->t[t->count - 1] < TRACK_STEP_MS - 2000) return;
        const Point &last = t->p[t->count - 1];
        float north = (s.lat - last.lat) * 111320.0f, east = (s.lon - last.lon) * 111320.0f * cosf(s.lat * DEG_TO_RAD);
        if (hypotf(north, east) < 30.0f) return;
    }
    if (t->count == TRACK_POINTS) {
        memmove(t->p, t->p + 1, (TRACK_POINTS - 1) * sizeof(Point));
        memmove(t->t, t->t + 1, (TRACK_POINTS - 1) * sizeof(unsigned long));
        t->count--;
    }
    t->t[t->count] = now;
    t->p[t->count++] = {(float)s.lat, (float)s.lon};
}

// "2026-12-29T12:00:00.000Z" -> seconds since 1970 (the system clock runs in UTC)
static time_t parseTime(const char *s) {
    struct tm t = {};
    if (!s || sscanf(s, "%d-%d-%dT%d:%d:%d", &t.tm_year, &t.tm_mon, &t.tm_mday, &t.tm_hour, &t.tm_min, &t.tm_sec) != 6)
        return 0;
    t.tm_year -= 1900;
    t.tm_mon -= 1;
    return mktime(&t);
}

static int get(const String &path, HTTPClient &http) {
    http.useHTTP10(true); // no chunked answer: the JSON parser reads the stream
    http.setTimeout(8000);
    if (!http.begin("http://" + serverFn() + path)) return -1;
    String token = tokenFn();
    if (token.length()) http.addHeader("Authorization", "Bearer " + token);
    return http.GET();
}

// key of the own vessel, "urn:mrn:..."; "" if unknown
static String ownKey() {
    HTTPClient http;
    String key;
    if (get("/signalk/v1/api/self", http) == 200) {
        key = http.getString();
        key.replace("\"", "");
        key.trim();
        if (key.startsWith("vessels.")) key.remove(0, 8);
    }
    http.end();
    return key;
}

static bool load(const String &self) {
    HTTPClient http;
    int code = get("/signalk/v1/api/vessels", http);
    if (code != 200) {
        http.end();
        return false;
    }
    JsonDocument filter(&psram);
    JsonObject f = filter["*"].to<JsonObject>();
    f["name"] = true;
    f["mmsi"] = true;
    f["design"]["length"]["value"]["overall"] = true;
    f["design"]["beam"]["value"] = true;
    f["design"]["draft"]["value"] = true;
    f["navigation"]["destination"]["commonName"]["value"] = true;
    for (const char *k : {"position", "courseOverGroundTrue", "speedOverGround"}) {
        f["navigation"][k]["value"] = true;
        f["navigation"][k]["timestamp"] = true;
    }
    JsonDocument doc(&psram);
    DeserializationError err = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    http.end();
    if (err) return false;

    time_t now = time(nullptr);
    int n = 0;
    for (JsonPair kv : doc.as<JsonObject>()) {
        if (n >= MAX_SHIPS) break;
        if (self == kv.key().c_str()) continue;
        JsonVariant nav = kv.value()["navigation"];
        JsonVariant pos = nav["position"]["value"];
        float sog = nav["speedOverGround"]["value"] | 0.0f;
        if (!pos["latitude"].is<double>() || !pos["longitude"].is<double>() ) continue;
        time_t ts = parseTime(nav["position"]["timestamp"]);
        if (now > 1700000000 && ts && now - ts > (sog < MOVING_MS ? MAX_AGE_STILL_S : MAX_AGE_S)) continue;
        Ship &s = work[n++];
        s.lat = pos["latitude"];
        s.lon = pos["longitude"];
        s.sog = sog;
        s.cog = nav["courseOverGroundTrue"]["value"].is<float>() ? nav["courseOverGroundTrue"]["value"].as<float>() : NAN;
        const char *name = kv.value()["name"] | (const char *)nullptr;
        if (!name) name = kv.value()["mmsi"] | "";
        strlcpy(s.name, name, sizeof(s.name));
        s.length = kv.value()["design"]["length"]["value"]["overall"] | 0.0f;
        s.beam = kv.value()["design"]["beam"]["value"] | 0.0f;
        JsonVariant draft = kv.value()["design"]["draft"]["value"];
        s.draft = draft["current"] | (draft["maximum"] | 0.0f);
        const char *mmsi = kv.value()["mmsi"] | "";
        s.mid = strlen(mmsi) == 9 ? atoi(mmsi) / 1000000 : 0;
        s.id = strlen(mmsi) == 9 ? strtoul(mmsi, nullptr, 10) : 0;
        strlcpy(s.dest, nav["destination"]["commonName"]["value"] | "", sizeof(s.dest));
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    memcpy(list, work, n * sizeof(Ship));
    count = n;
    for (int i = 0; i < n; i++)
        if (work[i].sog >= MOVING_MS) {
            addToTrack(work[i]);
            remember(work[i]);
        }
    xSemaphoreGive(lock);
    loaded = millis();
    return true;
}

static void task(void *) {
    String self;
    bool failed = false;
    unsigned long last = 0;
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(500));
        bool shown = wanted && millis() - wanted < 10000; // map page on the display
        if (last && millis() - last < (shown ? PERIOD_MS : BACKGROUND_MS)) continue;
        if (WiFi.status() != WL_CONNECTED || serverFn().length() == 0) continue;
        last = millis();
        if (self.length() == 0) self = ownKey();
        bool ok = load(self);
        if (ok == failed) logBook.println(ok ? "AIS: list loaded" : "AIS: no answer from the server");
        failed = !ok;
    }
}

void begin(String (*server)(), String (*token)()) {
    if (lock) return;
    serverFn = server;
    tokenFn = token;
    lock = xSemaphoreCreateMutex();
    tracks = (Track *)heap_caps_calloc(MAX_SHIPS, sizeof(Track), MALLOC_CAP_SPIRAM);
    xTaskCreate(task, "ais", 8192, nullptr, 1, nullptr);
}

void want() { wanted = millis(); }

int ships(Ship *out, int max) {
    if (!lock) return 0;
    if (millis() - loaded > KEEP_MS) return 0; // outdated
    xSemaphoreTake(lock, portMAX_DELAY);
    int n = count < max ? count : max;
    memcpy(out, list, n * sizeof(Ship));
    xSemaphoreGive(lock);
    return n;
}

int recent(char (*names)[21], int max) {
    if (!lock) return 0;
    xSemaphoreTake(lock, portMAX_DELAY);
    int n = 0;
    bool used[SEEN] = {};
    unsigned long now = millis();
    while (n < max) {
        int best = -1;
        for (int i = 0; i < SEEN; i++)
            if (!used[i] && seen[i].name[0] && (best < 0 || now - seen[i].at < now - seen[best].at)) best = i;
        if (best < 0) break;
        used[best] = true;
        strlcpy(names[n++], seen[best].name, 21);
    }
    xSemaphoreGive(lock);
    return n;
}

int track(uint32_t id, Point *out, int max) {
    if (!lock || !tracks || !id) return 0;
    int n = 0;
    xSemaphoreTake(lock, portMAX_DELAY);
    for (int i = 0; i < MAX_SHIPS; i++) {
        if (tracks[i].id != id) continue;
        n = tracks[i].count < max ? tracks[i].count : max;
        memcpy(out, tracks[i].p + tracks[i].count - n, n * sizeof(Point));
        break;
    }
    xSemaphoreGive(lock);
    return n;
}

} // namespace Ais

#else // simulator: no network

namespace Ais {
void begin(String (*)(), String (*)()) {}
void want() {}
int ships(Ship *, int) { return 0; }
int track(uint32_t, Point *, int) { return 0; }
int recent(char (*)[21], int) { return 0; }
}
#endif
