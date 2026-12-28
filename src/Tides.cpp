#include "Tides.h"
#include <ArduinoJson.h>
#include <math.h>
#include <time.h>
#include <algorithm>
#ifdef ARDUINO_ARCH_ESP32
#include <HTTPClient.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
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
static String (*skToken)() = nullptr;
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
        if (a <= 0) continue;
        String second = trimmed(b >= 0 ? line.substring(a + 1, b) : line.substring(a + 1));
        if (second.startsWith("bsh:")) {
            Place p;
            p.name = trimmed(line.substring(0, a));
            p.bsh = trimmed(second.substring(4));
            p.source = "BSH";
            p.datum = "SKN";
            if (p.name.length() && p.bsh.length()) out.push_back(p);
            continue;
        }
        if (second.startsWith("rws:")) {
            Place p;
            p.name = trimmed(line.substring(0, a));
            p.rws = trimmed(second.substring(4));
            p.source = "RWS";
            p.datum = "NAP";
            if (p.name.length() && p.rws.length()) out.push_back(p);
            continue;
        }
        if (b < 0) continue;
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

// "2025-03-29T00:45:00.000Z" or "2026-12-18 00:40:00+01:00" -> UTC seconds (0 on error)
static double parseIso(const char *s) {
    int y, mo, d, h, mi;
    float sec = 0;
    if (!s || sscanf(s, "%d-%d-%d%*c%d:%d:%f", &y, &mo, &d, &h, &mi, &sec) < 5) return 0;
    double t = daysFromCivil(y, mo, d) * 86400.0 + h * 3600.0 + mi * 60.0 + sec;
    // time zone offset after the time: +hh:mm / -hh:mm (Z or nothing = UTC)
    size_t n = strlen(s);
    if (n >= 6 && (s[n - 6] == '+' || s[n - 6] == '-') && s[n - 3] == ':') {
        int oh = atoi(s + n - 5), om = atoi(s + n - 2);
        double off = oh * 3600.0 + om * 60.0;
        t += s[n - 6] == '+' ? -off : off;
    }
    return t;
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
            if (places[i].name == c.name && places[i].source == c.source) {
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

// ArduinoJson documents of the BSH answer go to the PSRAM (the curve has ~900 entries)
struct SpiRamAllocator : ArduinoJson::Allocator {
    void *allocate(size_t n) override { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM); }
    void deallocate(void *p) override { heap_caps_free(p); }
    void *reallocate(void *p, size_t n) override { return heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM); }
};
static SpiRamAllocator spiRam;

static float bshNumber(JsonVariantConst v) {
    if (v.isNull()) return NAN;
    if (v.is<const char *>()) {
        const char *s = v.as<const char *>();
        return (s && *s) ? atof(s) : NAN;
    }
    return v.as<float>();
}

// BSH water level forecast: 10 minute curve (astronomical before now, forecast with surge after)
// and the official high and low waters, which replace the extremes found in the curve.
static String loadBsh(const String &id, std::vector<Extreme> &ext) {
    // "helgoland" was the wrong default up to 0.14.0 and may still be in the configuration
    String gauge = id == "helgoland" ? String("helgoland_binnenhafen") : id;
    String url = "https://gdi.bsh.de/ldproxy/rest/services/WaterLevelForecast/collections/"
                 "waterlevelforecastdata/items/" + gauge + "?lang=en&f=json";
    WiFiClientSecure client;
    client.setInsecure(); // public data; the device has no certificate store
    HTTPClient http;
    http.useHTTP10(true); // no chunked transfer: parse the stream directly
    http.setTimeout(20000);
    if (!http.begin(client, url)) return "no internet";
    int code = http.GET();
    if (code != 200) {
        http.end();
        return code == 404 ? String("unknown gauge") : httpError(code);
    }
    JsonDocument filter;
    filter["properties"]["chartdatum_relative_to_gaugezero"] = true;
    JsonObject fe = filter["properties"]["high_water_low_water"].add<JsonObject>();
    for (const char *k : {"event_timestamp", "event", "tidal_prediction_value", "forecast_value", "mos_forecast_r0_value"}) fe[k] = true;
    JsonObject fc = filter["properties"]["curve"].add<JsonObject>();
    for (const char *k : {"timestamp", "tidal_prediction", "automated_curve_forecast"}) fc[k] = true;
    JsonDocument doc(&spiRam);
    DeserializationError err = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    http.end();
    if (err) return String("bad answer: ") + err.c_str();
    JsonObject p = doc["properties"];
    float zero = p["chartdatum_relative_to_gaugezero"] | 0.0f; // cm above gauge zero
    std::vector<double> t;
    std::vector<float> h;
    for (JsonObject c : p["curve"].as<JsonArray>()) {
        float v = bshNumber(c["automated_curve_forecast"]);
        if (isnan(v)) v = bshNumber(c["tidal_prediction"]);
        double ts = parseIso(c["timestamp"]);
        if (ts <= 0) continue;
        t.push_back(ts);
        h.push_back(isnan(v) ? NAN : (v - zero) / 100.0f);
    }
    ext = extremesOf(t, h);
    for (JsonObject e : p["high_water_low_water"].as<JsonArray>()) {
        Extreme x;
        x.t = parseIso(e["event_timestamp"]);
        x.high = String(e["event"] | "") == "HW";
        float v = bshNumber(e["forecast_value"]);
        if (isnan(v)) v = bshNumber(e["mos_forecast_r0_value"]);
        if (isnan(v)) v = bshNumber(e["tidal_prediction_value"]);
        if (x.t <= 0 || isnan(v)) continue;
        x.level = (v - zero) / 100.0f;
        bool replaced = false;
        for (auto &c : ext) {
            if (c.high == x.high && fabs(c.t - x.t) < 5400) {
                c = x;
                replaced = true;
                break;
            }
        }
        if (!replaced) ext.push_back(x);
    }
    std::sort(ext.begin(), ext.end(), [](const Extreme &a, const Extreme &b) { return a.t < b.t; });
    return ext.size() < 2 ? String("no tides at this gauge") : String();
}

static String isoUtc(double t) {
    time_t s = (time_t)t;
    struct tm tm;
    gmtime_r(&s, &tm);
    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S.000Z", &tm);
    return String(buf);
}

// Rijkswaterstaat: astronomical high and low waters ("Getijextreem berekend") from yesterday
// to 14 days ahead. The answer does not say high or low: a value above both neighbours is high.
static String loadRws(const String &code, std::vector<Extreme> &ext) {
    double t = now();
    if (t <= 0) return "no time yet";
    String body = "{\"Locatie\":{\"Code\":\"" + code + "\"},\"AquoPlusWaarnemingMetadata\":{\"AquoMetadata\":"
                  "{\"Compartiment\":{\"Code\":\"OW\"},\"Grootheid\":{\"Code\":\"WATHTE\"},"
                  "\"Groepering\":{\"Code\":\"GETETBRKD2\"},\"ProcesType\":\"astronomisch\"}},"
                  "\"Periode\":{\"Begindatumtijd\":\"" + isoUtc(t - 86400) + "\",\"Einddatumtijd\":\"" +
                  isoUtc(t + 14 * 86400.0) + "\"}}";
    WiFiClientSecure client;
    client.setInsecure(); // public data; the device has no certificate store
    HTTPClient http;
    http.useHTTP10(true);
    http.setTimeout(20000);
    if (!http.begin(client, "https://ddapi20-waterwebservices.rijkswaterstaat.nl/ONLINEWAARNEMINGENSERVICES/OphalenWaarnemingen"))
        return "no internet";
    http.addHeader("Content-Type", "application/json");
    int code2 = http.POST(body);
    if (code2 != 200) {
        http.end();
        return code2 == 204 ? String("no tides at this gauge") : httpError(code2);
    }
    JsonDocument filter;
    JsonObject fm = filter["WaarnemingenLijst"][0]["MetingenLijst"].add<JsonObject>();
    fm["Tijdstip"] = true;
    fm["Meetwaarde"]["Waarde_Numeriek"] = true;
    JsonDocument doc(&spiRam);
    DeserializationError err = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    http.end();
    if (err) return String("bad answer: ") + err.c_str();
    std::vector<double> ts;
    std::vector<float> lv;
    for (JsonObject m : doc["WaarnemingenLijst"][0]["MetingenLijst"].as<JsonArray>()) {
        double x = parseIso(m["Tijdstip"]);
        JsonVariant v = m["Meetwaarde"]["Waarde_Numeriek"];
        if (x <= 0 || v.isNull()) continue;
        ts.push_back(x);
        lv.push_back(v.as<float>() / 100.0f);
    }
    ext.clear();
    for (size_t i = 0; i < ts.size(); i++) {
        float prev = i > 0 ? lv[i - 1] : NAN, next = i + 1 < ts.size() ? lv[i + 1] : NAN;
        Extreme e;
        e.t = ts[i];
        e.level = lv[i];
        if (!isnan(prev)) e.high = lv[i] > prev;
        else if (!isnan(next)) e.high = lv[i] > next;
        else continue;
        ext.push_back(e);
    }
    return ext.size() < 2 ? String("no tides at this gauge") : String();
}

// Open-Meteo marine API: hourly sea level (tide + surge model) from yesterday to 8 days ahead
static bool loadOwn(size_t i) {
    LOCK();
    double lat = places[i].lat, lon = places[i].lon;
    String bsh = places[i].bsh, rws = places[i].rws;
    UNLOCK();
    if (bsh.length() || rws.length()) {
        std::vector<Extreme> ext;
        String status = bsh.length() ? loadBsh(bsh, ext) : loadRws(rws, ext);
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
    int code = httpGet("http://" + server + "/signalk/v2/api/resources/tides", skToken ? skToken() : String(), body);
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

void begin(const String &text, String (*server)(), String (*token)(), double (*utcNow)()) {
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
void begin(const String &text, String (*server)(), String (*token)(), double (*utcNow)()) {
    (void)server;
    (void)token;
    places = parsePlaces(text);
    ownCount = places.size();
    clockFn = utcNow;
    started = true;
}
#endif

} // namespace Tides
