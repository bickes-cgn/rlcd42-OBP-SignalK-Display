#include "TileMap.h"
#ifdef ARDUINO_ARCH_ESP32
#include <HTTPClient.h>
#include <LittleFS.h>
#include <PNGdec.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <new>
#include <time.h>
#include "AppConfig.h"
#include "LogBuffer.h"

namespace TileMap {

static const int TS = 256;                       // tile size
static const int TILE_BYTES = TS * TS / 8;
static const int MAX_TILES = 80;                 // in the flash, about 1 MB
static const time_t REFRESH_S = 30L * 24 * 3600; // older tiles are fetched again (policy: keep 7 days or more)
static const unsigned long BLOCKED_MS = 10UL * 60 * 1000;
static const int PNG_CAP = 200000;
static const uint32_t MAGIC = 0x334C4954;        // "TIL3": change when the look of the tiles changes
static const char *USER_AGENT = "OBP40-SignalK-Display/" FW_VERSION;

struct Head {
    uint32_t magic;
    uint32_t fetched; // seconds since 1970, 0 = the clock was not set
};

static int dither = 1;
static uint8_t *gray, *water, *bits256, *pngBuf;
static PNG *png = nullptr;
static bool overlay = false;      // the image being decoded lies over the other one
static unsigned long refusedAt = 0;

void begin(int d) {
    dither = d;
    gray = (uint8_t *)heap_caps_malloc(TS * TS, MALLOC_CAP_SPIRAM);
    water = (uint8_t *)heap_caps_malloc(TS * TS, MALLOC_CAP_SPIRAM);
    bits256 = (uint8_t *)heap_caps_malloc(TILE_BYTES, MALLOC_CAP_SPIRAM);
    pngBuf = (uint8_t *)heap_caps_malloc(PNG_CAP, MALLOC_CAP_SPIRAM);
    void *m = heap_caps_malloc(sizeof(PNG), MALLOC_CAP_SPIRAM);
    if (m) png = new (m) PNG();
    if (!LittleFS.exists("/tiles")) LittleFS.mkdir("/tiles");
    // whole images of a map server are not used in this mode: free their space
    for (int z = 0; z <= 22; z++) {
        String p = "/map/z" + String(z) + ".bin";
        if (LittleFS.exists(p)) LittleFS.remove(p);
    }
}

// one decoded line, mixed into gray/water by its opacity
static void pngLine(PNGDRAW *d) {
    if (d->y >= TS) return;
    const uint8_t *s = d->pPixels;
    for (int x = 0; x < d->iWidth && x < TS; x++) {
        int r = 0, g = 0, b = 0, a = 255;
        int v = 0;
        if (d->iPixelType == PNG_PIXEL_INDEXED || d->iPixelType == PNG_PIXEL_GRAYSCALE) {
            int bpp = d->iBpp;
            v = bpp >= 8 ? s[x] : (s[(x * bpp) >> 3] >> (8 - bpp - ((x * bpp) & 7))) & ((1 << bpp) - 1);
        }
        switch (d->iPixelType) {
        case PNG_PIXEL_INDEXED:
            r = d->pPalette[v * 3];
            g = d->pPalette[v * 3 + 1];
            b = d->pPalette[v * 3 + 2];
            if (d->iHasAlpha) a = d->pPalette[768 + v];
            break;
        case PNG_PIXEL_GRAYSCALE: r = g = b = d->iBpp >= 8 ? v : v * 255 / ((1 << d->iBpp) - 1); break;
        case PNG_PIXEL_GRAY_ALPHA: r = g = b = s[x * 2]; a = s[x * 2 + 1]; break;
        case PNG_PIXEL_TRUECOLOR: r = s[x * 3]; g = s[x * 3 + 1]; b = s[x * 3 + 2]; break;
        default: r = s[x * 4]; g = s[x * 4 + 1]; b = s[x * 4 + 2]; a = s[x * 4 + 3]; break;
        }
        int i = d->y * TS + x;
        int l = (r * 77 + g * 150 + b * 29) >> 8;
        if (!overlay) {
            // roads are of no use on the water and compete with the river. They become white:
            // the warm colours of motorways and main roads (fill and casing), and the light grey
            // edges of the small ones
            int low = min(r, min(g, b)), high = max(r, max(g, b));
            if ((r >= 100 && r - b > 45) || (high - low < 14 && l >= 165)) l = 255;
            gray[i] = (l * a + 255 * (255 - a)) / 255;
            water[i] = b > r + 25 && b > 180 && g > r + 10; // the blue of rivers and lakes
        } else if (a > 0) {
            gray[i] = (l * a + gray[i] * (255 - a)) / 255;
            if (a > 100) water[i] = 0;
        }
    }
}

static bool decode(int len) {
    if (png->openRAM(pngBuf, len, pngLine) != PNG_SUCCESS) return false;
    bool ok = png->getWidth() == TS && png->getHeight() == TS && png->decode(nullptr, 0) == PNG_SUCCESS;
    png->close();
    return ok;
}

// water pixel with land at most 2 pixels away (beyond the tile edge counts as water)
static bool bank(int x, int y) {
    for (int d = 1; d <= 2; d++) {
        if ((x >= d && !water[y * TS + x - d]) || (x < TS - d && !water[y * TS + x + d]) ||
            (y >= d && !water[(y - d) * TS + x]) || (y < TS - d && !water[(y + d) * TS + x]))
            return true;
    }
    return false;
}

// gray -> bits256
static void toBits() {
    static const uint8_t bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    memset(bits256, 0, TILE_BYTES);
    static int16_t err[2][TS + 2];
    memset(err, 0, sizeof(err));
    for (int y = 0; y < TS; y++) {
        int16_t *cur = err[y & 1], *next = err[(y + 1) & 1];
        memset(next, 0, sizeof(err[0]));
        for (int x = 0; x < TS; x++) {
            int i = y * TS + x, v = gray[i];
            bool black;
            if (water[i]) {
                // rivers and lakes: a third black with a black bank line, so the river stands out
                // (narrow streams become solid lines)
                black = bank(x, y) || (x + y) % 3 == 0;
            } else if (dither == 2 || dither == 4) {
                v += cur[x + 1] / 16;
                black = v < 128;
                int e = v - (black ? 0 : 255);
                cur[x + 2] += e * 7;
                next[x] += e * 3;
                next[x + 1] += e * 5;
                next[x + 2] += e;
            } else if (dither == 3) {
                black = v < bayer[y & 3][x & 3] * 16 + 8;
            } else {
                black = v < 189; // threshold as the converter uses it
            }
            if (black) bits256[y * TS / 8 + x / 8] |= 0x80 >> (x & 7);
        }
    }
}

// GET into pngBuf; returns the length, 0 for "not there" (404) or -1
static int get(HTTPClient &http, WiFiClient &client, const String &url) {
    if (!http.begin(client, url)) return -1;
    static const char *keys[] = {"x-blocked"};
    http.collectHeaders(keys, 1);
    int code = http.GET();
    if (code == 403 || code == 429 || http.hasHeader("x-blocked")) {
        refusedAt = millis() | 1;
        logBook.printf("map: tile server refuses (HTTP %d), pause of 10 min\n", code);
        http.end();
        return -1;
    }
    if (code == 404) {
        http.end();
        return 0;
    }
    int len = http.getSize();
    if (code != 200 || len <= 0 || len > PNG_CAP) {
        http.end();
        return -1;
    }
    WiFiClient *s = http.getStreamPtr();
    int got = 0;
    unsigned long start = millis();
    while (got < len && millis() - start < 15000) {
        int n = s->available();
        if (n > 0) got += s->readBytes(pngBuf + got, min(n, len - got));
        else if (!s->connected()) break;
        else vTaskDelay(pdMS_TO_TICKS(5));
    }
    http.end();
    return got == len ? got : -1;
}

// removes the oldest tiles until there is room for one more
static void makeRoom() {
    while (true) {
        File dir = LittleFS.open("/tiles");
        int count = 0;
        String oldest;
        uint32_t oldestTime = UINT32_MAX;
        for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
            Head h = {};
            f.read((uint8_t *)&h, sizeof(h));
            count++;
            if (h.fetched < oldestTime) {
                oldestTime = h.fetched;
                oldest = String("/tiles/") + f.name();
            }
        }
        bool full = count >= MAX_TILES || LittleFS.totalBytes() - LittleFS.usedBytes() < 100000;
        if (!full || count == 0) return;
        if (!LittleFS.remove(oldest)) return;
    }
}

struct Net { // connections kept open for the tiles of one image
    WiFiClientSecure osm, seamark;
    HTTPClient http1, http2;
};

// the tile into bits256: from the flash, else from the servers
static const char *tile(int z, int x, int y, Net &net) {
    char path[48];
    snprintf(path, sizeof(path), "/tiles/%d_%d_%d_%d", dither, z, x, y);
    Head h = {};
    bool have = false;
    File f = LittleFS.open(path, "r");
    if (f) {
        have = f.size() == sizeof(h) + TILE_BYTES && f.read((uint8_t *)&h, sizeof(h)) == sizeof(h) &&
               h.magic == MAGIC && f.read(bits256, TILE_BYTES) == TILE_BYTES;
        f.close();
    }
    time_t now = time(nullptr);
    bool clock = now > 1700000000;
    if (have && (!clock || !h.fetched || now - (time_t)h.fetched < REFRESH_S)) return nullptr;

    // an old copy is better than nothing
    auto fail = [&](const char *why) -> const char * { return have ? nullptr : why; };
    if (WiFi.status() != WL_CONNECTED) return fail("no WiFi");
    if (refusedAt && millis() - refusedAt < BLOCKED_MS) return fail("tile server refuses");
    char url[96];
    snprintf(url, sizeof(url), "https://tile.openstreetmap.org/%d/%d/%d.png", z, x, y);
    int len = get(net.http1, net.osm, url);
    if (len <= 0) return fail("no map tiles");
    overlay = false;
    if (!decode(len)) return fail("bad map tile");

    bool complete = true;
    snprintf(url, sizeof(url), "https://t1.openseamap.org/seamark/%d/%d/%d.png", z, x, y);
    len = get(net.http2, net.seamark, url);
    if (len > 0) {
        overlay = true;
        complete = decode(len);
    } else if (len < 0) {
        complete = false; // without sea marks for now, fetched again next time
    }
    toBits();
    if (!complete) return nullptr;
    makeRoom();
    f = LittleFS.open(path, "w");
    if (f) {
        Head nh = {MAGIC, clock ? (uint32_t)now : 0};
        bool ok = f.write((const uint8_t *)&nh, sizeof(nh)) == sizeof(nh) && f.write(bits256, TILE_BYTES) == TILE_BYTES;
        f.close();
        if (!ok) LittleFS.remove(path);
    }
    return nullptr;
}

const char *compose(double lat, double lon, int zoom, uint8_t *out, int w, int h) {
    if (!gray || !water || !bits256 || !pngBuf || !png) return "no memory";
    double world = 256.0 * pow(2.0, zoom);
    double wx = (lon + 180.0) / 360.0 * world;
    double wy = (1.0 - log(tan(M_PI / 4 + lat * DEG_TO_RAD / 2)) / M_PI) / 2.0 * world;
    long x0 = lround(wx) - w / 2, y0 = lround(wy) - h / 2;
    long n = 1L << zoom;
    memset(out, 0, (size_t)w / 8 * h);
    Net *net = new Net();
    net->osm.setInsecure();     // public map tiles; the device has no certificate store
    net->seamark.setInsecure();
    for (HTTPClient *c : {&net->http1, &net->http2}) {
        c->setUserAgent(USER_AGENT);
        c->setReuse(true);
        c->setTimeout(15000);
    }
    const char *err = nullptr;
    for (long ty = y0 >> 8; ty <= (y0 + h - 1) >> 8 && !err; ty++) {
        for (long tx = x0 >> 8; tx <= (x0 + w - 1) >> 8 && !err; tx++) {
            if (ty < 0 || ty >= n) continue;
            err = tile(zoom, (int)((tx + n) % n), (int)ty, *net);
            if (err) break;
            long ox = tx * TS - x0, oy = ty * TS - y0; // tile corner in the image
            for (long y = max(0L, -oy); y < TS && oy + y < h; y++) {
                for (long x = max(0L, -ox); x < TS && ox + x < w; x++) {
                    if (bits256[y * TS / 8 + x / 8] & (0x80 >> (x & 7)))
                        out[(oy + y) * (w / 8) + (ox + x) / 8] |= 0x80 >> ((ox + x) & 7);
                }
            }
        }
    }
    delete net;
    return err;
}

} // namespace TileMap

#else // simulator: no network

namespace TileMap {
void begin(int) {}
const char *compose(double, double, int, uint8_t *, int, int) { return "no network (simulator)"; }
}
#endif
