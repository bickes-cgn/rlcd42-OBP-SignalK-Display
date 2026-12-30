#include "MapView.h"
#include <math.h>
#include "OBP60Extensions.h"
#include "TileMap.h"

#ifdef ARDUINO_ARCH_ESP32
#include <WiFi.h>
#include <HTTPClient.h>
#include <LittleFS.h>
#include <esp_heap_caps.h>
#include <mbedtls/base64.h>
#endif

namespace MapView {

void offset(double clat, double clon, double lat, double lon, int zoom, double &dx, double &dy) {
    double world = 256.0 * pow(2.0, zoom); // pixels around the earth
    auto mercY = [](double la) { return log(tan(M_PI / 4 + la * DEG_TO_RAD / 2)); };
    dx = (lon - clon) / 360.0 * world;
    dy = (mercY(clat) - mercY(lat)) / (2 * M_PI) * world;
}

double metersPerPixel(double lat, int zoom) {
    return 156543.03392 * cos(lat * DEG_TO_RAD) / pow(2.0, zoom);
}

String attribution(int type) {
    // display font: "\x89" is the copyright sign
    switch (type) {
    case 2: case 3: case 4: return "\x89 Google, OpenSeaMap";
    case 5: return "\x89 OpenTopoMap, OpenSeaMap";
    case 6: return "\x89 Esri, OpenSeaMap";
    case 7: case 8: return "\x89 Stadia Maps, OpenSeaMap";
    case 9: return "\x89 FreeNauticalChart";
    default: return "\x89 OpenStreetMap, OpenSeaMap";
    }
}

#ifdef ARDUINO_ARCH_ESP32

struct Image {
    uint8_t *bits = nullptr;
    double lat = 0, lon = 0;
    int zoom = -1;
    bool valid = false;
};

static SemaphoreHandle_t lock = nullptr;
static Image front, back;               // front: drawn by the page, back: loaded by the task
static String server;
static int mapType = 1, dither = 1;
static bool started = false;
static bool direct = false;              // server "osm": tiles from OpenStreetMap, see TileMap.h
static char state[40] = "loading map";
// wish of the page
static double wantLat = 0, wantLon = 0;
static int wantZoom = 15;
static unsigned long wantTime = 0;      // millis() of the last want(); 0 = never

// --- offline copy ------------------------------------------------------------------------------
// Every image that was loaded is kept in the flash, one file per zoom (/map/z<zoom>.bin, 20 kB
// each, 8..17 = 200 kB). Without network the page shows this copy until a new image arrives;
// a copy that already covers the wish is used without asking the server at all.
static const uint32_t CACHE_MAGIC = 0x4D415031; // "MAP1"
static const int ZMAX_CACHE = 22;
struct CacheHead {
    uint32_t magic = 0, key = 0;
    double lat = 0, lon = 0;
    int32_t zoom = -1;
};
static CacheHead heads[ZMAX_CACHE + 1]; // what is on the flash, read once at the start
static uint32_t cacheKey = 0;          // server, map type and dither of the images

static String cachePath(int z) { return "/map/z" + String(z) + ".bin"; }

static void readHeads() {
    for (int z = 0; z <= ZMAX_CACHE; z++) {
        File f = LittleFS.open(cachePath(z), "r");
        if (!f) continue;
        CacheHead h;
        if (f.size() == sizeof(h) + BPR * H && f.read((uint8_t *)&h, sizeof(h)) == sizeof(h) &&
            h.magic == CACHE_MAGIC && h.zoom == z)
            heads[z] = h;
        f.close();
    }
}

static void saveImage(const Image &img) {
    if (img.zoom < 0 || img.zoom > ZMAX_CACHE) return;
    CacheHead h;
    h.magic = CACHE_MAGIC;
    h.key = cacheKey;
    h.lat = img.lat;
    h.lon = img.lon;
    h.zoom = img.zoom;
    File f = LittleFS.open(cachePath(img.zoom), "w");
    if (!f) return;
    bool ok = f.write((const uint8_t *)&h, sizeof(h)) == sizeof(h) && f.write(img.bits, BPR * H) == (size_t)(BPR * H);
    f.close();
    if (ok) heads[img.zoom] = h;
}

// the copy for zoom z, if there is one of the current settings; dx/dy: wish from its centre
static bool cached(int z, double lat, double lon, double &dx, double &dy) {
    if (z < 0 || z > ZMAX_CACHE) return false;
    const CacheHead &h = heads[z];
    if (h.magic != CACHE_MAGIC || h.key != cacheKey) return false;
    offset(h.lat, h.lon, lat, lon, z, dx, dy);
    return true;
}

static bool loadImage(int z, Image &dst) {
    File f = LittleFS.open(cachePath(z), "r");
    if (!f) return false;
    CacheHead h;
    bool ok = f.read((uint8_t *)&h, sizeof(h)) == sizeof(h) && h.magic == CACHE_MAGIC && h.zoom == z &&
              f.read(dst.bits, BPR * H) == (size_t)(BPR * H);
    f.close();
    if (!ok) return false;
    dst.lat = h.lat;
    dst.lon = h.lon;
    dst.zoom = z;
    dst.valid = true;
    return true;
}

bool running() { return started; }

void want(double lat, double lon, int zoom) {
    if (!started) return;
    xSemaphoreTake(lock, portMAX_DELAY);
    wantLat = lat;
    wantLon = lon;
    wantZoom = zoom;
    wantTime = millis();
    xSemaphoreGive(lock);
}

String status() {
    if (!started) return "no map server";
    xSemaphoreTake(lock, portMAX_DELAY);
    String s = state;
    xSemaphoreGive(lock);
    return s;
}

static void setState(const char *s) {
    xSemaphoreTake(lock, portMAX_DELAY);
    strncpy(state, s, sizeof(state) - 1);
    state[sizeof(state) - 1] = 0;
    xSemaphoreGive(lock);
}

bool draw(int16_t x0, int16_t y0, int16_t w, int16_t h, double lat, double lon, int zoom, uint16_t color) {
    if (!started) return false;
    xSemaphoreTake(lock, portMAX_DELAY);
    bool ok = front.valid && front.zoom == zoom;
    if (ok) {
        double dx, dy;
        offset(front.lat, front.lon, lat, lon, zoom, dx, dy);
        // source pixel of the area's top left corner
        int sx0 = (int)lround(W / 2 + dx) - w / 2;
        int sy0 = (int)lround(H / 2 + dy) - h / 2;
        for (int y = 0; y < h; y++) {
            int sy = sy0 + y;
            if (sy < 0 || sy >= H) continue;
            const uint8_t *row = front.bits + sy * BPR;
            for (int x = 0; x < w; x++) {
                int sx = sx0 + x;
                if (sx < 0 || sx >= W) continue;
                if (row[sx >> 3] & (0x80 >> (sx & 7))) getdisplay().drawPixel(x0 + x, y0 + y, color);
            }
        }
    }
    xSemaphoreGive(lock);
    return ok;
}

// reads the whole answer into a PSRAM buffer; returns the length or -1
static int readBody(HTTPClient &http, char *buf, int cap) {
    int len = http.getSize();
    if (len <= 0 || len >= cap) return -1;
    WiFiClient *s = http.getStreamPtr();
    int got = 0;
    unsigned long start = millis();
    while (got < len && millis() - start < 20000) {
        int n = s->available();
        if (n > 0) {
            got += s->readBytes(buf + got, min(n, len - got));
        } else if (!s->connected()) {
            break;
        } else {
            vTaskDelay(pdMS_TO_TICKS(5));
        }
    }
    buf[got] = 0;
    return got == len ? got : -1;
}

static const char *load(double lat, double lon, int zoom) {
    static char *body = nullptr;
    static const int CAP = 40000;  // JSON of a 480 x 360 image: about 29 kB
    if (body == nullptr) body = (char *)heap_caps_malloc(CAP, MALLOC_CAP_SPIRAM);
    if (body == nullptr) return "no memory";
    char url[300];
    snprintf(url, sizeof(url),
             "%s/get_image_json?oformat=4&itype=4&dtype=%d&zoom=%d&lat=%.6f&lon=%.6f&mtype=%d&mrot=0"
             "&width=%d&height=%d&cutout=0&border=0&symbol=0&grid=0",
             server.c_str(), dither, zoom, lat, lon, mapType, W, H);
    HTTPClient http;
    http.setTimeout(20000);
    if (!http.begin(url)) return "bad server address";
    int code = http.GET();
    if (code != 200) {
        http.end();
        static char msg[24];
        if (code < 0) return "server not reachable";
        snprintf(msg, sizeof(msg), "HTTP %d", code);
        return msg;
    }
    int len = readBody(http, body, CAP);
    http.end();
    if (len < 0) return "answer incomplete";
    // "picture_base64":"...."  (no JSON parser needed for one string)
    const char *key = "\"picture_base64\":\"";
    char *p = strstr(body, key);
    if (p == nullptr) return "no picture in answer";
    p += strlen(key);
    char *e = strchr(p, '"');
    if (e == nullptr) return "answer incomplete";
    size_t out = 0;
    if (mbedtls_base64_decode(back.bits, BPR * H, &out, (const unsigned char *)p, e - p) != 0 || out != (size_t)(BPR * H))
        return "wrong picture size";
    back.lat = lat;
    back.lon = lon;
    back.zoom = zoom;
    back.valid = true;
    return nullptr;
}

// makes the image in back the one the page draws
static void swapIn(const char *st) {
    xSemaphoreTake(lock, portMAX_DELAY);
    Image t = front;
    front = back;
    back = t;
    back.valid = false;
    strncpy(state, st, sizeof(state) - 1);
    state[sizeof(state) - 1] = 0;
    xSemaphoreGive(lock);
}

static void task(void *) {
    unsigned long retryAt = 0;
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(300));
        xSemaphoreTake(lock, portMAX_DELAY);
        double la = wantLat, lo = wantLon;
        int z = wantZoom;
        unsigned long asked = wantTime;
        bool need = !front.valid || front.zoom != z;
        if (!need) {
            double dx, dy;
            offset(front.lat, front.lon, la, lo, z, dx, dy);
            need = fabs(dx) > RELOAD || fabs(dy) > RELOAD;
        }
        xSemaphoreGive(lock);
        // only while the page is shown (asked within the last 10 s)
        if (asked == 0 || millis() - asked > 10000 || !need) continue;

        if (direct) {
            // the flash holds single tiles here, so no whole images are kept
            if (retryAt && (long)(millis() - retryAt) < 0) continue;
            setState("loading map");
            const char *why = TileMap::compose(la, lo, z, back.bits, W, H);
            if (why) {
                setState(why);
                retryAt = millis() + 10000;
                continue;
            }
            retryAt = 0;
            back.lat = la;
            back.lon = lo;
            back.zoom = z;
            back.valid = true;
            swapIn("");
            continue;
        }

        // offline copy: used without the server when it covers the wish like a fresh image would
        double cdx, cdy;
        bool haveCopy = cached(z, la, lo, cdx, cdy);
        bool copyInFront = haveCopy && front.valid && front.zoom == z && front.lat == heads[z].lat && front.lon == heads[z].lon;
        if (haveCopy && !copyInFront && fabs(cdx) <= RELOAD && fabs(cdy) <= RELOAD) {
            if (loadImage(z, back)) {
                swapIn("");
                continue;
            }
        }
        // without network: the copy as long as the wish lies on it, until a new image arrives
        auto offline = [&](const char *why) {
            bool onCopy = haveCopy && fabs(cdx) < W / 2 && fabs(cdy) < H / 2;
            if (onCopy && !copyInFront && loadImage(z, back)) swapIn("offline map");
            else if (onCopy && copyInFront) setState("offline map");
            else setState(why);
        };
        if (retryAt && (long)(millis() - retryAt) < 0) continue;
        if (WiFi.status() != WL_CONNECTED) {
            offline("no WiFi");
            continue;
        }
        setState("loading map");
        const char *err = load(la, lo, z);
        if (err) {
            offline(err);
            retryAt = millis() + 30000; // try again in 30 s
            continue;
        }
        retryAt = 0;
        saveImage(back);
        swapIn("");
    }
}

void begin(const String &srv, int type, int dith) {
    if (started) return;
    server = srv;
    server.trim();
    while (server.endsWith("/")) server.remove(server.length() - 1);
    if (server.length() == 0) return;
    direct = server.equalsIgnoreCase("osm");
    if (!direct && !server.startsWith("http://") && !server.startsWith("https://")) server = "http://" + server;
    mapType = type < 1 ? 1 : type;
    dither = constrain(dith, 1, 4);
    front.bits = (uint8_t *)heap_caps_malloc(BPR * H, MALLOC_CAP_SPIRAM);
    back.bits = (uint8_t *)heap_caps_malloc(BPR * H, MALLOC_CAP_SPIRAM);
    if (front.bits == nullptr || back.bits == nullptr) return;
    lock = xSemaphoreCreateMutex();
    // images of other settings are not used (and overwritten by new ones)
    String k = server + "|" + String(mapType) + "|" + String(dither);
    cacheKey = 2166136261u;
    for (size_t i = 0; i < k.length(); i++) cacheKey = (cacheKey ^ (uint8_t)k[i]) * 16777619u;
    if (!LittleFS.exists("/map")) LittleFS.mkdir("/map");
    if (direct) TileMap::begin(dither);
    else readHeads();
    started = true;
    xTaskCreate(task, "map", 12288, nullptr, 1, nullptr); // HTTPClient and DNS need some stack
}

#else // simulator: no network

bool running() { return false; }
void begin(const String &, int, int) {}
void want(double, double, int) {}
bool draw(int16_t, int16_t, int16_t, int16_t, double, double, int, uint16_t) { return false; }
String status() { return "no network (simulator)"; }

#endif

} // namespace MapView
