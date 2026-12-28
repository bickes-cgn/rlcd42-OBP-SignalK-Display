#include "SkBrowser.h"
#include <ArduinoJson.h>
#include <algorithm>
#include <math.h>
#ifdef ARDUINO_ARCH_ESP32
#include <WiFi.h>
#include <HTTPClient.h>
#include <esp_heap_caps.h>
#endif

namespace SkBrowser {

static const int MAX_VALUES = 600;
static const char *API = "/signalk/v1/api/vessels/self";

struct PsAllocator : ArduinoJson::Allocator {
#ifdef ARDUINO_ARCH_ESP32
    void *allocate(size_t n) override { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM); }
    void deallocate(void *p) override { heap_caps_free(p); }
    void *reallocate(void *p, size_t n) override { return heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM); }
#else
    void *allocate(size_t n) override { return malloc(n); }
    void deallocate(void *p) override { free(p); }
    void *reallocate(void *p, size_t n) override { return realloc(p, n); }
#endif
};
static PsAllocator psram;

// demo vessel in the format of the server
static const char DEMO[] = R"({"navigation":{"speedOverGround":{"value":2.83,"meta":{"units":"m/s"}},
"courseOverGroundTrue":{"value":1.05,"meta":{"units":"rad"}},"headingTrue":{"value":1.09,"meta":{"units":"rad"}},
"position":{"value":{"latitude":53.6697,"longitude":6.9989}},"state":{"value":"sailing"},
"log":{"value":5185600,"meta":{"units":"m"}}},
"environment":{"depth":{"belowTransducer":{"value":5.8,"meta":{"units":"m"}}},
"water":{"temperature":{"value":279.6,"meta":{"units":"K"}}},
"outside":{"temperature":{"value":281.2,"meta":{"units":"K"}},"pressure":{"value":101320,"meta":{"units":"Pa"}},
"humidity":{"value":0.78,"meta":{"units":"ratio"}}},
"wind":{"speedApparent":{"value":7.1,"meta":{"units":"m/s"}},"angleApparent":{"value":-0.68,"meta":{"units":"rad"}}}},
"electrical":{"batteries":{"house":{"voltage":{"value":13.2,"meta":{"units":"V"}},"current":{"value":-4.6,"meta":{"units":"A"}},
"capacity":{"stateOfCharge":{"value":0.76,"meta":{"units":"ratio"}},"timeRemaining":{"value":61200,"meta":{"units":"s"}}}},
"starter":{"voltage":{"value":12.7,"meta":{"units":"V"}}}},
"solar":{"1":{"panelPower":{"value":84,"meta":{"units":"W"}},"panelVoltage":{"value":18.4,"meta":{"units":"V"}}}}},
"propulsion":{"main":{"revolutions":{"value":30.5,"meta":{"units":"Hz"}},"coolantTemperature":{"value":351.2,"meta":{"units":"K"}},
"oilPressure":{"value":310000,"meta":{"units":"Pa"}},"runTime":{"value":4287600,"meta":{"units":"s"}}}},
"tanks":{"freshWater":{"0":{"currentLevel":{"value":0.62,"meta":{"units":"ratio"}},"capacity":{"value":0.2,"meta":{"units":"m3"}}}},
"fuel":{"0":{"currentLevel":{"value":0.41,"meta":{"units":"ratio"}}}}}})";

// --- parsing ----------------------------------------------------------------------
static void setValue(Value &v, JsonVariantConst j) {
    v.type = EMPTY;
    if (j.is<bool>()) {
        v.type = BOOL;
        v.number = j.as<bool>() ? 1 : 0;
    } else if (j.is<double>()) {
        v.type = NUMBER;
        v.number = j.as<double>();
    } else if (j.is<const char *>()) {
        const char *s = j.as<const char *>();
        v.type = TEXT;
        size_t n = strlen(s);
        if (n >= sizeof(v.text)) {
            n = sizeof(v.text) - 1;
            while (n > 0 && ((uint8_t)s[n] & 0xC0) == 0x80) n--; // not in the middle of a character
        }
        memcpy(v.text, s, n);
        v.text[n] = 0;
    }
}

static void setUnit(Value &v, const char *member, JsonVariantConst meta) {
    const char *u = nullptr;
    if (member) {
        u = meta["properties"][member]["units"];
        if (u == nullptr && (!strcmp(member, "latitude") || !strcmp(member, "longitude"))) u = "deg";
        if (u == nullptr && (!strcmp(member, "roll") || !strcmp(member, "pitch") || !strcmp(member, "yaw"))) u = "rad";
        if (u == nullptr && !strcmp(member, "altitude")) u = "m";
    }
    if (u == nullptr) u = meta["units"];
    snprintf(v.unit, sizeof(v.unit), "%s", u ? u : "");
}

struct List {
    Value *v = nullptr;
    int n = 0;
};

static void add(List &l, const char *path, const char *member, JsonVariantConst value, JsonVariantConst meta) {
    if (l.n >= MAX_VALUES) return;
    size_t len = strlen(path) + (member ? strlen(member) + 1 : 0);
    if (len >= sizeof(Value::path)) return;
    Value v;
    if (member) snprintf(v.path, sizeof(v.path), "%s#%s", path, member);
    else snprintf(v.path, sizeof(v.path), "%s", path);
    setValue(v, value);
    setUnit(v, member, meta);
    l.v[l.n++] = v;
}

static void walk(List &l, JsonObjectConst node, char *path, size_t len, int depth) {
    if (depth > 12) return;
    if (!node["value"].isUnbound()) {
        JsonVariantConst val = node["value"];
        if (val.is<JsonObjectConst>()) {
            for (JsonPairConst m : val.as<JsonObjectConst>()) {
                if (m.value().is<JsonObjectConst>() || m.value().is<JsonArrayConst>()) continue;
                add(l, path, m.key().c_str(), m.value(), node["meta"]);
            }
        } else if (!val.is<JsonArrayConst>()) {
            add(l, path, nullptr, val, node["meta"]);
        }
    }
    for (JsonPairConst kv : node) {
        const char *k = kv.key().c_str();
        if (!kv.value().is<JsonObjectConst>() || k[0] == '$') continue;
        if (!strcmp(k, "meta") || !strcmp(k, "values") || !strcmp(k, "value")) continue;
        if (depth == 0 && !strcmp(k, "notifications")) continue; // alarm texts, not measurements
        size_t kl = strlen(k), at = len;
        if (len + kl + 2 >= sizeof(Value::path)) continue;
        if (len) path[at++] = '.';
        memcpy(path + at, k, kl + 1);
        walk(l, kv.value().as<JsonObjectConst>(), path, at + kl, depth + 1);
        path[len] = 0;
    }
}

static void fill(List &l, JsonObjectConst root) {
    char path[sizeof(Value::path)] = "";
    l.n = 0;
    walk(l, root, path, 0, 0);
    std::sort(l.v, l.v + l.n, [](const Value &a, const Value &b) { return strcmp(a.path, b.path) < 0; });
}

// --- state --------------------------------------------------------------------------
static SemaphoreHandle_t lock = nullptr;
static String (*serverFn)() = nullptr;
static String (*tokenFn)() = nullptr;
static bool demo = false;
static List front, back;
static uint32_t version = 0;
static volatile bool listWanted = false;
static char listState[48] = "";
static char wanted[sizeof(Value::path)] = "";
static unsigned long wantedAt = 0;
static Value live;                 // last value of "wanted"
static bool liveOk = false, liveDemo = false;
static unsigned long liveChanged = 0;
static char liveStamp[32] = "";
static char liveState[48] = "";

struct Guard {
    Guard() { xSemaphoreTake(lock, portMAX_DELAY); }
    ~Guard() { xSemaphoreGive(lock); }
};

int count() {
    if (!lock) return 0;
    Guard g;
    return front.n;
}

bool entry(int i, Value &v) {
    if (!lock) return false;
    Guard g;
    if (i < 0 || i >= front.n) return false;
    v = front.v[i];
    return true;
}

uint32_t listVersion() { return version; }

String listStatus() {
    if (!lock) return "kein Speicher";
    Guard g;
    return String(listState);
}

void wantList() {
    if (!lock) return;
    Guard g;
    snprintf(listState, sizeof(listState), "%s", "Liste wird geladen ...");
    listWanted = true;
}

void want(const String &path) {
    if (!lock) return;
    Guard g;
    if (path != wanted) {
        snprintf(wanted, sizeof(wanted), "%s", path.c_str());
        liveOk = false;
        liveStamp[0] = 0;
        snprintf(liveState, sizeof(liveState), "%s", "wird geladen ...");
    }
    wantedAt = millis();
    if (wantedAt == 0) wantedAt = 1;
}

bool current(Value &v, unsigned long &unchangedMs, bool &isDemo, String &status) {
    if (!lock) return false;
    Guard g;
    v = live;
    unchangedMs = millis() - liveChanged;
    isDemo = liveDemo;
    status = liveState;
    return liveOk;
}

// --- loading ------------------------------------------------------------------------
static bool demoDoc(JsonDocument &doc) { return !deserializeJson(doc, DEMO); }

#ifdef ARDUINO_ARCH_ESP32
// GET of the REST interface; returns nullptr or the reason
static const char *get(const String &server, const String &path, JsonDocument &doc) {
    HTTPClient http;
    http.setConnectTimeout(3000);
    http.setTimeout(8000);
    http.useHTTP10(true); // no chunked answer: the parser reads the stream directly
    if (!http.begin("http://" + server + API + path)) return "Serveradresse falsch";
    String token = tokenFn ? tokenFn() : String();
    if (token.length()) http.addHeader("Authorization", "Bearer " + token);
    int code = http.GET();
    const char *err = nullptr;
    if (code == 200) {
        DeserializationError e = deserializeJson(doc, http.getStream(), DeserializationOption::NestingLimit(30));
        if (e == DeserializationError::NoMemory) err = "zu viele Daten";
        else if (e) err = "Antwort unvollst\xC3\xA4ndig";
    } else if (code == 401 || code == 403) err = "Server verlangt Anmeldung";
    else if (code == 404) err = "Wert nicht vorhanden";
    else err = code < 0 ? "Server nicht erreichbar" : "Fehler vom Server";
    http.end();
    return err;
}
#else
static const char *get(const String &, const String &, JsonDocument &) { return "kein Netz (Simulator)"; }
#endif

static String serverAddress() {
    return serverFn ? serverFn() : String();
}

static bool online() {
#ifdef ARDUINO_ARCH_ESP32
    return WiFi.status() == WL_CONNECTED;
#else
    return false;
#endif
}

static void loadList() {
    JsonDocument doc(&psram);
    String server = serverAddress();
    const char *err = nullptr;
    if (online() && server.length()) err = get(server, "", doc);
    else if (demo) err = demoDoc(doc) ? nullptr : "Demodaten fehlerhaft";
    else err = online() ? "kein Signal-K-Server gefunden" : "kein WLAN";
    if (!err) fill(back, doc.as<JsonObjectConst>()); // only this task uses back
    Guard g;
    if (err) {
        snprintf(listState, sizeof(listState), "%s", err);
        return;
    }
    std::swap(front, back);
    listState[0] = 0;
    if (front.n == 0) snprintf(listState, sizeof(listState), "%s", "Server hat keine Werte");
    version++;
}

static void loadValue(const String &path) {
    JsonDocument doc(&psram);
    int hash = path.indexOf('#');
    String base = hash < 0 ? path : path.substring(0, hash);
    String member = hash < 0 ? String() : path.substring(hash + 1);
    String server = serverAddress();
    const char *err = nullptr;
    bool useDemo = false;
    JsonVariantConst node;
    if (online() && server.length()) {
        String p = "/" + base;
        p.replace('.', '/');
        err = get(server, p, doc);
        node = doc.as<JsonVariantConst>();
    } else if (demo) {
        useDemo = true;
        if (!demoDoc(doc)) err = "Demodaten fehlerhaft";
        node = doc.as<JsonVariantConst>();
        for (int s = 0; s <= (int)base.length();) {
            int e = base.indexOf('.', s);
            if (e < 0) e = base.length();
            node = node[base.substring(s, e)];
            s = e + 1;
        }
        if (!err && node.isNull()) err = "nicht in den Demodaten";
    } else {
        err = online() ? "kein Signal-K-Server gefunden" : "kein WLAN";
    }
    Value v;
    char stamp[sizeof(liveStamp)] = "";
    if (!err) {
        snprintf(v.path, sizeof(v.path), "%s", path.c_str());
        JsonVariantConst val = node["value"];
        setValue(v, member.length() ? val[member] : val);
        setUnit(v, member.length() ? member.c_str() : nullptr, node["meta"]);
        snprintf(stamp, sizeof(stamp), "%s", node["timestamp"] | "");
        if (useDemo && v.type == NUMBER && !member.length()) v.number *= 1 + 0.02 * sin(millis() / 7000.0);
    }
    Guard g;
    if (path != wanted) return; // another value was chosen meanwhile
    liveDemo = useDemo;
    snprintf(liveState, sizeof(liveState), "%s", err ? err : "");
    if (err) {
        liveOk = false;
        return;
    }
    // the server repeats the last value for ever: its time stamp tells whether it is still sent
    if (!liveOk || useDemo || strcmp(stamp, liveStamp) != 0) liveChanged = millis();
    memcpy(liveStamp, stamp, sizeof(stamp));
    live = v;
    liveOk = true;
}

static void task(void *) {
    unsigned long last = 0;
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(100));
        if (listWanted) {
            listWanted = false;
            loadList();
        }
        String path;
        {
            Guard g;
            if (wantedAt && millis() - wantedAt < 5000 && wanted[0] && (!liveOk || millis() - last >= 1000)) path = wanted;
        }
        if (path.length() && (last == 0 || millis() - last >= 500)) {
            loadValue(path);
            last = millis();
        }
    }
}

void begin(String (*server)(), String (*tok)(), bool useDemo) {
    if (lock) return;
    serverFn = server;
    tokenFn = tok;
    demo = useDemo;
#ifdef ARDUINO_ARCH_ESP32
    front.v = (Value *)heap_caps_malloc(sizeof(Value) * MAX_VALUES, MALLOC_CAP_SPIRAM);
    back.v = (Value *)heap_caps_malloc(sizeof(Value) * MAX_VALUES, MALLOC_CAP_SPIRAM);
#else
    front.v = (Value *)malloc(sizeof(Value) * MAX_VALUES);
    back.v = (Value *)malloc(sizeof(Value) * MAX_VALUES);
#endif
    if (!front.v || !back.v) return;
    lock = xSemaphoreCreateMutex();
    xTaskCreate(task, "skbrowse", 10240, nullptr, 1, nullptr);
}

} // namespace SkBrowser
