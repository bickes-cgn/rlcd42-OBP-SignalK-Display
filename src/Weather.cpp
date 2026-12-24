#include "Weather.h"
#include <ArduinoJson.h>
#include <math.h>
#include <time.h>
#include "Tides.h" // parsePlaces() for the "Name;lat;lon" lines
#ifdef ARDUINO_ARCH_ESP32
#include <HTTPClient.h>
#include <LittleFS.h>
#include <WiFi.h>
#endif

namespace Weather {

static const char *CACHE_FILE = "/weather.json";
static const unsigned long REFRESH = 60UL * 60UL * 1000UL; // every hour
static const unsigned long RETRY = 10UL * 60UL * 1000UL;
static const double VESSEL_MOVE_KM = 5.0;                  // reload the boat after this distance

static std::vector<Place> places; // own places, then the boat
static size_t ownCount = 0;
static bool (*boatPos)(double &, double &) = nullptr;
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

double now() {
    double t = clockFn ? clockFn() : 0;
    if (t > 0) return t;
    time_t sys = time(nullptr);
    return sys > 1700000000 ? (double)sys : 0; // NTP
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

float at(const Place &p, double t, float Hour::*field) {
    const auto &h = p.hours;
    for (size_t i = 0; i + 1 < h.size(); i++) {
        if (t < h[i].t || t > h[i + 1].t) continue;
        float a = h[i].*field, b = h[i + 1].*field;
        if (isnan(a) || isnan(b)) return NAN;
        double f = (t - h[i].t) / (h[i + 1].t - h[i].t);
        if (field == &Hour::dir) { // shortest way round the compass
            float d = fmodf(b - a + 540.0f, 360.0f) - 180.0f;
            return fmodf(a + d * f + 360.0f, 360.0f);
        }
        return a + (b - a) * f;
    }
    return NAN;
}

const Hour *hourAt(const Place &p, double t) {
    for (const auto &h : p.hours) {
        if (t >= h.t && t < h.t + 3600) return &h;
    }
    return nullptr;
}

String compass(float dir) {
    static const char *names[] = {"N", "NO", "O", "SO", "S", "SW", "W", "NW"};
    if (isnan(dir)) return "--";
    return names[(int)lround(fmodf(dir + 360.0f, 360.0f) / 45.0f) % 8];
}

static const float BFT_LIMITS[] = {1, 4, 7, 11, 17, 22, 28, 34, 41, 48, 56, 64};

float beaufortLimit(int bft) { return bft < 1 ? 0 : BFT_LIMITS[(bft > 12 ? 12 : bft) - 1]; }

int beaufort(float kn) {
    int b = 0;
    while (b < 12 && kn >= BFT_LIMITS[b]) b++;
    return b;
}

String weatherText(int c) {
    // the display fonts hold Latin-1 0xA0..0xFF at 0x80..0xDF: ö = \xD6, ü = \xDC
    if (c < 0) return "";
    if (c == 0) return "klar";
    if (c == 1) return "heiter";
    if (c == 2) return "wolkig";
    if (c == 3) return "bedeckt";
    if (c == 45 || c == 48) return "Nebel";
    if (c >= 51 && c <= 57) return "Niesel";
    if (c >= 61 && c <= 67) return c >= 65 ? "starker Regen" : "Regen";
    if (c >= 71 && c <= 77) return "Schnee";
    if (c >= 80 && c <= 82) return c == 82 ? "heftige Schauer" : "Schauer";
    if (c == 85 || c == 86) return "Schneeschauer";
    if (c == 95) return "Gewitter";
    if (c == 96 || c == 99) return "Gewitter, Hagel";
    return "";
}

#ifdef ARDUINO_ARCH_ESP32
static double distanceKm(double la1, double lo1, double la2, double lo2) {
    double x = (lo2 - lo1) * cos((la1 + la2) * 0.5 * DEG_TO_RAD), y = la2 - la1;
    return sqrt(x * x + y * y) * 111.2;
}

static float num(JsonVariant v) { return v.isNull() ? NAN : v.as<float>(); }

static void saveCache() {
    JsonDocument doc;
    JsonArray arr = doc["p"].to<JsonArray>();
    LOCK();
    for (const Place &p : places) {
        if (p.hours.empty()) continue;
        JsonObject o = arr.add<JsonObject>();
        o["n"] = p.name;
        o["v"] = p.vessel;
        o["la"] = p.lat;
        o["lo"] = p.lon;
        o["l"] = p.loaded;
        JsonArray hs = o["h"].to<JsonArray>();
        for (const Hour &h : p.hours) {
            JsonArray a = hs.add<JsonArray>();
            a.add((long)h.t);
            for (float v : {h.temp, h.rain, h.pressure, h.wind, h.dir, h.gust}) {
                if (isnan(v)) a.add(nullptr);
                else a.add(roundf(v * 10) / 10);
            }
            a.add(h.code);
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
        c.lat = o["la"] | 0.0;
        c.lon = o["lo"] | 0.0;
        c.loaded = o["l"] | 0.0;
        for (JsonArray a : o["h"].as<JsonArray>()) {
            Hour h;
            h.t = a[0].as<double>();
            h.temp = num(a[1]);
            h.rain = num(a[2]);
            h.pressure = num(a[3]);
            h.wind = num(a[4]);
            h.dir = num(a[5]);
            h.gust = num(a[6]);
            h.code = a[7] | -1;
            c.hours.push_back(h);
        }
        if (c.vessel) {
            places.push_back(c);
            continue;
        }
        for (size_t i = 0; i < ownCount; i++) {
            if (places[i].name == c.name && fabs(places[i].lat - c.lat) < 0.01 && fabs(places[i].lon - c.lon) < 0.01) {
                places[i].hours = c.hours;
                places[i].loaded = c.loaded;
            }
        }
    }
}

// Open-Meteo forecast: hourly values from yesterday to 3 days ahead, wind in knots
static String load(double lat, double lon, std::vector<Hour> &out) {
    String url = "http://api.open-meteo.com/v1/forecast?latitude=" + String(lat, 4) + "&longitude=" + String(lon, 4) +
                 "&hourly=temperature_2m,precipitation,weather_code,pressure_msl,wind_speed_10m,wind_direction_10m,"
                 "wind_gusts_10m&wind_speed_unit=kn&past_days=1&forecast_days=4&timeformat=unixtime&timezone=UTC";
    HTTPClient http;
    http.setTimeout(15000);
    if (!http.begin(url)) return "no internet";
    int code = http.GET();
    if (code != 200) {
        http.end();
        return code < 0 ? String("no internet") : "HTTP " + String(code);
    }
    String body = http.getString();
    http.end();
    JsonDocument doc;
    if (deserializeJson(doc, body)) return "bad answer";
    if (doc["error"] | false) return doc["reason"].as<String>().substring(0, 40);
    JsonObject h = doc["hourly"];
    JsonArray t = h["time"];
    out.clear();
    for (size_t i = 0; i < t.size(); i++) {
        Hour x;
        x.t = t[i].as<double>();
        x.temp = num(h["temperature_2m"][i]);
        x.rain = num(h["precipitation"][i]);
        x.pressure = num(h["pressure_msl"][i]);
        x.wind = num(h["wind_speed_10m"][i]);
        x.dir = num(h["wind_direction_10m"][i]);
        x.gust = num(h["wind_gusts_10m"][i]);
        x.code = h["weather_code"][i].isNull() ? -1 : h["weather_code"][i].as<int>();
        out.push_back(x);
    }
    return out.size() < 2 ? String("no data") : String();
}

static bool loadPlace(size_t i, double lat, double lon) {
    std::vector<Hour> hours;
    String status = load(lat, lon, hours);
    LOCK();
    if (i < places.size()) {
        places[i].status = status;
        if (status.length() == 0) {
            places[i].hours = hours;
            places[i].loaded = now();
            places[i].lat = lat;
            places[i].lon = lon;
        }
    }
    UNLOCK();
    return status.length() == 0;
}

static void task(void *) {
    std::vector<unsigned long> next(ownCount, 0);
    unsigned long nextBoat = 0;
    while (true) {
        unsigned long ms = millis();
        bool changed = false;
        if (WiFi.status() == WL_CONNECTED) {
            for (size_t i = 0; i < ownCount; i++) {
                if ((long)(ms - next[i]) < 0) continue;
                LOCK();
                double la = places[i].lat, lo = places[i].lon;
                UNLOCK();
                bool ok = loadPlace(i, la, lo);
                next[i] = millis() + (ok ? REFRESH : RETRY);
                changed |= ok;
                vTaskDelay(pdMS_TO_TICKS(500));
            }
            double la, lo;
            if (boatPos && boatPos(la, lo)) {
                LOCK();
                int idx = -1;
                for (size_t k = ownCount; k < places.size(); k++) {
                    if (places[k].vessel) idx = k;
                }
                bool moved = idx >= 0 && distanceKm(places[idx].lat, places[idx].lon, la, lo) > VESSEL_MOVE_KM;
                if (idx < 0) {
                    Place p;
                    p.name = "Boot (GPS)";
                    p.vessel = true;
                    p.lat = la;
                    p.lon = lo;
                    places.push_back(p);
                    idx = places.size() - 1;
                }
                UNLOCK();
                if (moved || (long)(ms - nextBoat) >= 0) {
                    bool ok = loadPlace(idx, la, lo);
                    nextBoat = millis() + (ok ? REFRESH : RETRY);
                    changed |= ok;
                }
            }
            if (changed) saveCache();
        }
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

void begin(const String &text, bool (*boatPosition)(double &, double &), double (*utcNow)()) {
    if (started) return;
    mutex = xSemaphoreCreateMutex();
    for (const auto &t : Tides::parsePlaces(text)) {
        if (t.bsh.length() || t.rws.length()) continue; // weather needs coordinates
        Place p;
        p.name = t.name;
        p.lat = t.lat;
        p.lon = t.lon;
        places.push_back(p);
    }
    ownCount = places.size();
    boatPos = boatPosition;
    clockFn = utcNow;
    loadCache();
    started = true;
    xTaskCreate(task, "weather", 8192, nullptr, 1, nullptr);
}

#else // simulator: no network
void begin(const String &text, bool (*boatPosition)(double &, double &), double (*utcNow)()) {
    (void)boatPosition;
    for (const auto &t : Tides::parsePlaces(text)) {
        Place p;
        p.name = t.name;
        p.lat = t.lat;
        p.lon = t.lon;
        places.push_back(p);
    }
    ownCount = places.size();
    clockFn = utcNow;
    started = true;
}
#endif

} // namespace Weather
