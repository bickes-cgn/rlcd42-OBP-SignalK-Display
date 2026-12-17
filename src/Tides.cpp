#include "Tides.h"
#include <ArduinoJson.h>
#include <math.h>
#include <time.h>
#ifdef ARDUINO_ARCH_ESP32
#include <HTTPClient.h>
#include <LittleFS.h>
#include <WiFi.h>
#endif

namespace Tides {

static const char *CACHE_FILE = "/tides.json";
static const unsigned long OWN_REFRESH = 6UL * 3600UL * 1000UL;   // Open-Meteo: every 6 hours
static const unsigned long VESSEL_REFRESH = 30UL * 60UL * 1000UL; // Signal K plugin: every 30 min
static const unsigned long RETRY = 10UL * 60UL * 1000UL;          // after an error
static const size_t MAX_PLACES = 8;

static std::vector<Place> places; // own places, then the vessel (if the plugin answered)
static size_t ownCount = 0;
static String (*skServer)() = nullptr;
static String skToken;
static double (*clockFn)() = nullptr;
static bool started = false;
#ifdef ARDUINO_ARCH_ESP32
static SemaphoreHandle_t mutex = nullptr;
#define LOCK() xSemaphoreTake(mutex, portMAX_DELAY)
#define UNLOCK() xSemaphoreGive(mutex)
#else
#define LOCK()
#define UNLOCK()
#endif

// ---------------------------------------------------------------- helpers --
static String trimmed(String s) {
    s.trim();
    return s;
}

std::vector<Place> parsePlaces(const String &text) {
    std::vector<Place> out;
    String t = text;
    t.replace("\r", "");
    t.replace("|", "\n");
    int start = 0;
    while (start <= (int)t.length() && out.size() < MAX_PLACES) {
        int end = t.indexOf('\n', start);
        if (end < 0) end = t.length();
        String line = trimmed(t.substring(start, end));
        start = end + 1;
        int a = line.indexOf(';'), b = a >= 0 ? line.indexOf(';', a + 1) : -1;
        if (a <= 0 || b < 0) continue;
        String la = trimmed(line.substring(a + 1, b)), lo = trimmed(line.substring(b + 1));
        la.replace(",", "."); // German decimal comma
        lo.replace(",", ".");
        Place p;
        p.name = trimmed(line.substring(0, a));
        p.lat = la.toDouble();
        p.lon = lo.toDouble();
        if (p.name.length() == 0 || fabs(p.lat) > 90 || fabs(p.lon) > 180 || (p.lat == 0 && p.lon == 0)) continue;
        p.source = "Open-Meteo";
        p.datum = "MSL";
        out.push_back(p);
    }
    return out;
}

// days since 1970-01-01 for a civil date (H. Hinnant)
static long daysFromCivil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    long era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (long)doe - 719468;
}

// "2025-03-29T00:45:00.000Z" -> UTC seconds (0 on error)
static double parseIso(const char *s) {
    int y, mo, d, h, mi;
    float sec = 0;
    if (!s || sscanf(s, "%d-%d-%dT%d:%d:%f", &y, &mo, &d, &h, &mi, &sec) < 5) return 0;
    return daysFromCivil(y, mo, d) * 86400.0 + h * 3600.0 + mi * 60.0 + sec;
}

// extremes of an hourly series: local maxima/minima, refined with a parabola through 3 points
static std::vector<Extreme> extremesOf(const std::vector<double> &t, const std::vector<float> &h) {
    std::vector<Extreme> out;
    for (size_t i = 1; i + 1 < h.size(); i++) {
        if (isnan(h[i - 1]) || isnan(h[i]) || isnan(h[i + 1])) continue;
        bool high = h[i] >= h[i - 1] && h[i] > h[i + 1];
        bool low = h[i] <= h[i - 1] && h[i] < h[i + 1];
        if (!high && !low) continue;
        double den = h[i - 1] - 2.0 * h[i] + h[i + 1];
        double off = den != 0 ? 0.5 * (h[i - 1] - h[i + 1]) / den : 0; // -0.5 .. 0.5 hours
        Extreme e;
        e.t = t[i] + off * (t[i + 1] - t[i]);
        e.level = h[i] - 0.25 * (h[i - 1] - h[i + 1]) * off;
        e.high = high;
        // high and low alternate: of two in a row keep the more extreme one
        if (!out.empty() && out.back().high == e.high) {
            if ((e.high && e.level > out.back().level) || (!e.high && e.level < out.back().level)) out.back() = e;
            continue;
        }
        out.push_back(e);
    }
    return out;
}

double now() {
    double t = clockFn ? clockFn() : 0;
    if (t > 0) return t;
    time_t sys = time(nullptr);
    return sys > 1700000000 ? (double)sys : 0; // set by NTP
}

bool levelAt(const Place &p, double t, float &level) {
    const auto &e = p.ext;
    for (size_t i = 0; i + 1 < e.size(); i++) {
        if (t < e[i].t || t > e[i + 1].t) continue;
        double f = (t - e[i].t) / (e[i + 1].t - e[i].t);
        level = e[i].level + (e[i + 1].level - e[i].level) * (1.0 - cos(M_PI * f)) / 2.0;
        return true;
    }
    return false;
}

int count() {
    LOCK();
    int n = places.size();
    UNLOCK();
    return n;
}

bool get(int index, Place &out) {
    LOCK();
    bool ok = index >= 0 && index < (int)places.size();
    if (ok) out = places[index];
    UNLOCK();
    return ok;
}

bool running() { return started; }

#ifdef ARDUINO_ARCH_ESP32
// ------------------------------------------------------------------ cache --
static void saveCache() {
    JsonDocument doc;
    JsonArray arr = doc["p"].to<JsonArray>();
    LOCK();
    for (const Place &p : places) {
        if (p.ext.empty()) continue;
        JsonObject o = arr.add<JsonObject>();
        o["n"] = p.name;
        o["v"] = p.vessel;
        o["s"] = p.source;
        o["d"] = p.datum;
        o["l"] = p.loaded;
        JsonArray e = o["e"].to<JsonArray>();
        for (const Extreme &x : p.ext) {
            JsonArray a = e.add<JsonArray>();
            a.add((long)x.t);
            a.add(roundf(x.level * 1000) / 1000);
            a.add(x.high ? 1 : 0);
        }
    }
    UNLOCK();
    File f = LittleFS.open(CACHE_FILE, "w");
    if (!f) return;
    serializeJson(doc, f);
    f.close();
}

static void loadCache() {
    File f = LittleFS.open(CACHE_FILE, "r");
    if (!f) return;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err) return;
    for (JsonObject o : doc["p"].as<JsonArray>()) {
        Place c;
        c.name = o["n"].as<String>();
        c.vessel = o["v"] | false;
        c.source = o["s"].as<String>();
        c.datum = o["d"].as<String>();
        c.loaded = o["l"] | 0.0;
        for (JsonArray a : o["e"].as<JsonArray>()) {
            Extreme x;
            x.t = a[0].as<double>();
            x.level = a[1].as<float>();
            x.high = a[2].as<int>() != 0;
            c.ext.push_back(x);
        }
        if (c.vessel) {
            places.push_back(c);
            continue;
        }
        for (size_t i = 0; i < ownCount; i++) {
            if (places[i].name == c.name) {
                places[i].ext = c.ext;
                places[i].loaded = c.loaded;
            }
        }
    }
}

// ------------------------------------------------------------------ loading --
static int httpGet(const String &url, const String &token, String &body) {
    HTTPClient http;
    http.setTimeout(15000);
    if (!http.begin(url)) return -1;
    if (token.length()) http.addHeader("Authorization", "Bearer " + token);
    int code = http.GET();
    if (code == 200) body = http.getString();
    http.end();
    return code;
}

static String httpError(int code) {
    if (code < 0) return "no internet";
    return "HTTP " + String(code);
}

// Open-Meteo marine API: hourly sea level (tide + surge model) from yesterday to 8 days ahead
static bool loadOwn(size_t i) {
    LOCK();
    double lat = places[i].lat, lon = places[i].lon;
    UNLOCK();
    String url = "http://marine-api.open-meteo.com/v1/marine?latitude=" + String(lat, 4) + "&longitude=" +
                 String(lon, 4) + "&hourly=sea_level_height_msl&past_days=1&forecast_days=8&timeformat=unixtime&timezone=UTC";
    String body;
    int code = httpGet(url, "", body);
    String status;
    std::vector<Extreme> ext;
    if (code != 200) {
        status = httpError(code);
    } else {
        JsonDocument doc;
        if (deserializeJson(doc, body)) {
            status = "bad answer";
        } else if (doc["error"] | false) {
            status = doc["reason"].as<String>().substring(0, 40);
        } else {
            std::vector<double> t;
            std::vector<float> h;
            JsonArray ta = doc["hourly"]["time"], ha = doc["hourly"]["sea_level_height_msl"];
            for (size_t k = 0; k < ta.size() && k < ha.size(); k++) {
                t.push_back(ta[k].as<double>());
                h.push_back(ha[k].isNull() ? NAN : ha[k].as<float>());
            }
            ext = extremesOf(t, h);
            if (ext.size() < 2) status = "no sea level here";
        }
    }
    LOCK();
    if (i < places.size()) {
        places[i].status = status;
        if (status.length() == 0) {
            places[i].ext = ext;
            places[i].loaded = now();
        }
    }
    UNLOCK();
    return status.length() == 0;
}

// Signal K plugin "signalk-tides": extremes of 7 days for the vessel position.
// Returns false when the server or the plugin is not there.
static bool loadVessel() {
    String server = skServer ? skServer() : String();
    if (server.length() == 0) return false;
    String body;
    int code = httpGet("http://" + server + "/signalk/v2/api/resources/tides", skToken, body);
    Place p;
    p.name = "Boot (Signal K)";
    p.vessel = true;
    if (code == 200) {
        JsonDocument doc;
        if (!deserializeJson(doc, body)) {
            p.datum = doc["datum"] | "CD";
            p.source = doc["station"]["name"] | "Signal K";
            for (JsonObject e : doc["extremes"].as<JsonArray>()) {
                Extreme x;
                x.t = parseIso(e["time"]);
                x.level = e["level"] | 0.0f;
                x.high = e["high"] | false;
                if (x.t > 0) p.ext.push_back(x);
            }
            p.loaded = now();
        }
    }
    LOCK();
    int idx = -1;
    for (size_t k = ownCount; k < places.size(); k++) {
        if (places[k].vessel) idx = k;
    }
    if (p.ext.size() >= 2) {
        if (idx >= 0) places[idx] = p;
        else places.push_back(p);
    } else if (idx >= 0) {
        // keep the last data, but tell why they are old
        places[idx].status = code == 200 ? String("no tides") : httpError(code);
    }
    UNLOCK();
    return p.ext.size() >= 2;
}

static void task(void *) {
    std::vector<unsigned long> next(ownCount, 0);
    unsigned long nextVessel = 0;
    bool anyLoaded = false;
    while (true) {
        unsigned long ms = millis();
        if (WiFi.status() == WL_CONNECTED) {
            for (size_t i = 0; i < ownCount; i++) {
                if ((long)(ms - next[i]) < 0) continue;
                bool ok = loadOwn(i);
                next[i] = millis() + (ok ? OWN_REFRESH : RETRY);
                anyLoaded |= ok;
                vTaskDelay(pdMS_TO_TICKS(500));
            }
            if (skServer && skServer().length() && (long)(ms - nextVessel) >= 0) {
                bool ok = loadVessel();
                nextVessel = millis() + (ok ? VESSEL_REFRESH : RETRY);
                anyLoaded |= ok;
            }
            if (anyLoaded) {
                saveCache();
                anyLoaded = false;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

void begin(const String &text, String (*server)(), const String &token, double (*utcNow)()) {
    if (started) return;
    mutex = xSemaphoreCreateMutex();
    places = parsePlaces(text);
    ownCount = places.size();
    skServer = server;
    skToken = token;
    clockFn = utcNow;
    loadCache();
    started = true;
    xTaskCreate(task, "tides", 8192, nullptr, 1, nullptr);
}

#else // simulator: no network
void begin(const String &text, String (*server)(), const String &token, double (*utcNow)()) {
    (void)server;
    (void)token;
    places = parsePlaces(text);
    ownCount = places.size();
    clockFn = utcNow;
    started = true;
}
#endif

} // namespace Tides
