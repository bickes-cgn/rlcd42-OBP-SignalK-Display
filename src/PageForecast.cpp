// Weather forecast page in the style of the tides page: wind, gusts, direction, pressure and
// rain as a curve over 12/24/48/72 hours, below the values now, in the middle and at the end of it.
// Places: setting "weatherPlaces" and the boat position (see Weather.h).
// Soft keys: 1 ORT = next place, 2 = 12/24/48/72 hours.
#include <math.h>
#include <time.h>
#include "Pagedata.h"
#include "OBP60Extensions.h"
#include "Weather.h"
#include "RiseSet.h"

#define FRAM_WEATHER_PLACE 0x0013
#define FRAM_WEATHER_SPAN 0x0014

class PageForecast : public Page {
    int place = 0;
    int span = 1; // 0 = 24 h, 1 = 48 h, 2 = 72 h, 3 = 12 h (added later, keeps the stored values)
    // next sunrise, sunset, moonrise, moonset; kept, because the search takes a while
    double event[4] = {0, 0, 0, 0};
    double evAt = 0, evLat = 0, evLon = 0;

    void updateEvents(double now, double lat, double lon) {
        bool old = now < evAt || now - evAt > 3600 || fabs(lat - evLat) > 0.02 || fabs(lon - evLon) > 0.02;
        for (double e : event) {
            if (e > 0 && e <= now) old = true; // this one is over: the next one
        }
        if (!old) return;
        for (int i = 0; i < 4; i++) event[i] = RiseSet::next(now, lat, lon, i >= 2, i % 2 == 0);
        evAt = now;
        evLat = lat;
        evLon = lon;
    }

    static String two(int v) { return v < 10 ? "0" + String(v) : String(v); }
    double tz() const { return commonData->config->getString(commonData->config->timeZone).toFloat() * 3600.0; }
    struct tm local(double utc) const {
        time_t t = (time_t)(utc + tz());
        struct tm tm;
        gmtime_r(&t, &tm);
        return tm;
    }
    String day(double utc) const {
        static const char *names[] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};
        return names[local(utc).tm_wday];
    }
    String hhmm(double utc) const {
        struct tm tm = local(utc);
        return two(tm.tm_hour) + ":" + two(tm.tm_min);
    }
    static String disp(const String &utf8) { // UTF-8 names for the display fonts
        String out;
        for (size_t i = 0; i < utf8.length(); i++) {
            uint8_t c = utf8[i];
            if ((c == 0xC2 || c == 0xC3) && i + 1 < utf8.length()) {
                uint8_t latin1 = (uint8_t)utf8[++i] + (c == 0xC3 ? 0x40 : 0);
                if (latin1 >= 0xA0) out += (char)(latin1 - 0x20);
            } else if (c < 0x80) {
                out += (char)c;
            }
        }
        return out;
    }
    static String deg(float v) { return isnan(v) ? String("--") : String((int)lroundf(v)) + "\x90"; }
    static String kn(float v) { return isnan(v) ? String("--") : String((int)lroundf(v)); }

    void keys() {
        commonData->keydata[0].label = Weather::count() > 1 ? "ORT" : "";
        static const char *spans[] = {"24 H", "48 H", "72 H", "12 H"};
        commonData->keydata[1].label = spans[span];
    }

    // arrow in the direction the wind blows to (dir = where it comes from)
    void arrow(int16_t x, int16_t y, float dir, uint16_t fg) {
        if (isnan(dir)) return;
        float a = (dir + 180.0f) * DEG_TO_RAD;
        float dx = sinf(a), dy = -cosf(a);
        int16_t x0 = x - dx * 6, y0 = y - dy * 6, x1 = x + dx * 3, y1 = y + dy * 3;
        getdisplay().drawLine(x0, y0, x1, y1, fg);
        getdisplay().drawLine(x0 + 1, y0, x1 + 1, y1, fg);
        getdisplay().drawLine(x0, y0 + 1, x1, y1 + 1, fg);
        float px = -dy, py = dx; // perpendicular
        getdisplay().fillTriangle(x + dx * 8, y + dy * 8, x1 + px * 5, y1 + py * 5, x1 - px * 5, y1 - py * 5, fg);
    }

public:
    PageForecast(CommonData &common) {
        commonData = &common;
        place = fram.read(FRAM_WEATHER_PLACE);
        span = fram.read(FRAM_WEATHER_SPAN);
        if (span > 3) span = 1;
    }

    void setupKeys() override {
        Page::setupKeys();
        keys();
    }

    int handleKey(int key) override {
        if (key == 1 && Weather::count() > 1) {
            place = (place + 1) % Weather::count();
            fram.write(FRAM_WEATHER_PLACE, place);
            return 0;
        }
        if (key == 2) {
            span = (span + 1) % 4;
            fram.write(FRAM_WEATHER_SPAN, span);
            keys();
            return 0;
        }
        if (key == 11) {
            commonData->keylock = !commonData->keylock;
            return 0;
        }
        return key;
    }

    int displayPage(PageData &pageData) override {
        (void)pageData;
        uint16_t fg = commonData->fgcolor, bg = commonData->bgcolor;
        getdisplay().setTextColor(fg);
        int n = Weather::count();
        keys(); // the boat entry may appear later
        if (place >= n) place = 0;

        Weather::Place p;
        if (!Weather::get(place, p)) {
            getdisplay().setFont(&Ubuntu_Bold12pt8b);
            drawTextCenter(200, 120, "Wetter");
            getdisplay().setFont(&Ubuntu_Bold8pt8b);
            drawTextCenter(200, 160, "Keine Orte und keine GPS-Position.");
            drawTextCenter(200, 180, "Weboberfl\xC4" "che: Einstellungen > Wetter");
            return PAGE_UPDATE;
        }

        getdisplay().setFont(&Ubuntu_Bold12pt8b);
        getdisplay().setCursor(8, 42);
        getdisplay().print(disp(p.name));
        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        drawTextRalign(392, 42, "Wind Bft, Druck hPa");

        double now = Weather::now();
        float wNow = Weather::at(p, now, &Weather::Hour::wind);
        if (now <= 0 || isnan(wNow)) {
            getdisplay().setFont(&Ubuntu_Bold10pt8b);
            drawTextCenter(200, 130, now <= 0 ? "Uhrzeit unbekannt" : p.hours.empty() ? "Noch keine Daten" : "Daten veraltet");
            getdisplay().setFont(&Ubuntu_Bold8pt8b);
            if (now <= 0) drawTextCenter(200, 155, "Zeit kommt von GPS (Signal K) oder Internet");
            else drawTextCenter(200, 155, p.status.length() ? p.status : String("wird geladen ..."));
            return PAGE_UPDATE;
        }

        // ---- curve
        const double hours = span == 3 ? 12.0 : 24.0 * (span + 1);
        const int16_t gx0 = 36, gx1 = 392, gy0 = 54, gy1 = 150;
        const double t0 = now - hours / 12.0 * 3600.0, t1 = t0 + hours * 3600.0;
        auto X = [&](double t) -> int16_t { return gx0 + (int16_t)lround((t - t0) / (t1 - t0) * (gx1 - gx0)); };
        float wMax = 5, pLo = 1e9, pHi = -1e9;
        for (const auto &h : p.hours) {
            if (h.t < t0 - 3600 || h.t > t1 + 3600) continue;
            if (!isnan(h.gust)) wMax = fmaxf(wMax, h.gust);
            if (!isnan(h.wind)) wMax = fmaxf(wMax, h.wind);
            if (!isnan(h.pressure)) {
                pLo = fminf(pLo, h.pressure);
                pHi = fmaxf(pHi, h.pressure);
            }
        }
        // the scale ends at the limit of a wind force, 4 Bft (11 kn) at least
        int bTop = 4;
        while (bTop < 12 && Weather::beaufortLimit(bTop) < wMax) bTop++;
        wMax = fmaxf(ceilf(wMax), Weather::beaufortLimit(bTop));
        if (pLo <= pHi) {
            float mid = (pLo + pHi) / 2, half = fmaxf(5.0f, (pHi - pLo) / 2 + 1);
            pLo = mid - half;
            pHi = mid + half;
        }
        const int16_t wTop = gy0 + 18; // room for the direction arrows
        auto YW = [&](float v) -> int16_t { return gy1 - (int16_t)lround(v / wMax * (gy1 - wTop)); };
        auto YP = [&](float v) -> int16_t { return gy1 - (int16_t)lround((v - pLo) / (pHi - pLo) * (gy1 - wTop)); };

        getdisplay().drawFastHLine(gx0, gy1, gx1 - gx0, fg);
        getdisplay().drawFastVLine(gx0, gy0, gy1 - gy0, fg);
        // wind axis in Beaufort: the curve stays linear in knots, so the marks (lower limit of each
        // wind force) are not evenly spaced. All limits get a tick, numbers and a dotted line where
        // there is room, from the top down.
        int16_t lastLabel = -100;
        for (int b = bTop; b >= 1; b--) {
            int16_t y = YW(Weather::beaufortLimit(b));
            getdisplay().drawFastHLine(gx0 - 4, y, 4, fg);
            if (y - lastLabel < 14) continue;
            lastLabel = y;
            drawTextRalign(gx0 - 7, y + 5, String(b));
            for (int16_t x = gx0 + 5; x < gx1; x += 5) getdisplay().drawPixel(x, y, fg);
        }

        // rain: bars from the bottom, 1 mm/h = 6 pixels
        double step = (double)(gx1 - gx0) / hours;
        for (const auto &h : p.hours) {
            if (h.t < t0 || h.t + 3600 > t1 || isnan(h.rain) || h.rain < 0.05f) continue;
            int16_t x = X(h.t), w = max(1, (int)floor(step) - 1);
            int16_t hgt = min(30, max(2, (int)lroundf(h.rain * 6)));
            for (int16_t yy = gy1 - hgt; yy < gy1; yy++) {
                for (int16_t xx = x + 1; xx < x + w; xx++) {
                    if ((xx + yy) % 2 == 0) getdisplay().drawPixel(xx, yy, fg); // grey pattern
                }
            }
            getdisplay().drawRect(x, gy1 - hgt, w, hgt, fg);
        }

        // ticks: 2, 3, 6 or 12 hours of local time; at midnight the day name
        double tick = 3600.0 * (span == 3 ? 2 : span == 0 ? 3 : span == 1 ? 6 : 12);
        double firstTick = ceil((t0 + tz()) / tick) * tick - tz();
        for (double t = firstTick; t <= t1; t += tick) {
            int16_t x = X(t);
            struct tm tm = local(t);
            getdisplay().drawFastVLine(x, gy1 - 3, 7, fg);
            for (int16_t y = wTop; y < gy1 - 3; y += 6) getdisplay().drawPixel(x, y, fg);
            if (tm.tm_hour == 0) getdisplay().drawFastVLine(x, wTop, gy1 - wTop, fg);
            drawTextCenter(x, gy1 + 14, tm.tm_hour == 0 ? day(t) : two(tm.tm_hour));
            if (x > gx0 + 8 && x < gx1 - 8) arrow(x, gy0 + 8, Weather::at(p, t, &Weather::Hour::dir), fg);
        }

        // pressure: dashed line, value at the right end
        int16_t px = -1, py = 0, lastPx = -1, lastPy = 0;
        if (pLo <= pHi) {
            for (int16_t x = gx0; x <= gx1; x++) {
                float v = Weather::at(p, t0 + (double)(x - gx0) / (gx1 - gx0) * (t1 - t0), &Weather::Hour::pressure);
                if (isnan(v)) {
                    px = -1;
                    continue;
                }
                int16_t y = YP(v);
                if (px >= 0 && (x / 4) % 2 == 0) getdisplay().drawLine(px, py, x, y, fg);
                px = x;
                py = y;
                lastPx = x;
                lastPy = y;
            }
        }
        // gusts thin, wind 3 pixels thick
        for (int pass = 0; pass < 2; pass++) {
            float Weather::Hour::*field = pass == 0 ? &Weather::Hour::gust : &Weather::Hour::wind;
            px = -1;
            for (int16_t x = gx0; x <= gx1; x++) {
                float v = Weather::at(p, t0 + (double)(x - gx0) / (gx1 - gx0) * (t1 - t0), field);
                if (isnan(v)) {
                    px = -1;
                    continue;
                }
                int16_t y = YW(v);
                if (px >= 0) {
                    getdisplay().drawLine(px, py, x, y, fg);
                    if (pass == 1) {
                        getdisplay().drawLine(px, py - 1, x, y - 1, fg);
                        getdisplay().drawLine(px, py + 1, x, y + 1, fg);
                    }
                }
                px = x;
                py = y;
            }
        }
        if (lastPx > 0) {
            float pEnd = Weather::at(p, t0 + (double)(lastPx - gx0) / (gx1 - gx0) * (t1 - t0), &Weather::Hour::pressure);
            String s = String((int)lroundf(pEnd));
            int16_t ty = constrain(lastPy < (wTop + gy1) / 2 ? lastPy + 16 : lastPy - 6, wTop + 12, gy1 - 4);
            getdisplay().fillRect(gx1 - 36, ty - 12, 36, 14, bg);
            drawTextRalign(gx1, ty, s);
        }
        // now
        int16_t xn = X(now);
        for (int16_t y = wTop; y < gy1; y += 4) getdisplay().drawFastVLine(xn, y, 2, fg);
        getdisplay().fillCircle(xn, YW(wNow), 5, fg);
        getdisplay().fillCircle(xn, YW(wNow), 2, bg);

        // ---- now
        float dNow = Weather::at(p, now, &Weather::Hour::dir), gNow = Weather::at(p, now, &Weather::Hour::gust);
        getdisplay().setFont(&Ubuntu_Bold10pt8b);
        getdisplay().setCursor(8, 187);
        getdisplay().print("Jetzt " + Weather::compass(dNow) + " " + kn(wNow) + " kn (" + String(Weather::beaufort(wNow)) +
                           " Bft), B\xD6" "en " + kn(gNow));
        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        const Weather::Hour *h = Weather::hourAt(p, now);
        float pr = Weather::at(p, now, &Weather::Hour::pressure), prOld = Weather::at(p, now - 3 * 3600.0, &Weather::Hour::pressure);
        String line;
        if (h) line = Weather::weatherText(h->code);
        if (h) line += (line.length() ? ", " : "") + deg(h->temp);
        if (!isnan(pr)) {
            line += ", " + String((int)lroundf(pr)) + " hPa";
            if (!isnan(prOld)) {
                float d = pr - prOld;
                line += String(d >= 0 ? " +" : " ") + String(d, 1) + " in 3 h";
            }
        }
        getdisplay().setCursor(8, 205);
        getdisplay().print(line);

        // ---- forecast for the middle and the end of the period, one line each
        for (int i = 1; i <= 2; i++) {
            double t = now + i * hours / 2.0 * 3600.0;
            t = floor((t + tz()) / 3600.0) * 3600.0 - tz(); // full hour
            float w = Weather::at(p, t, &Weather::Hour::wind), g = Weather::at(p, t, &Weather::Hour::gust);
            if (isnan(w)) continue;
            String s = day(t) + " " + hhmm(t).substring(0, 2) + ": " + Weather::compass(Weather::at(p, t, &Weather::Hour::dir)) +
                       ", " + kn(w) + "-" + kn(g) + " kn, " + String(Weather::beaufort(w)) + " Bft, " +
                       deg(Weather::at(p, t, &Weather::Hour::temp));
            const Weather::Hour *ht = Weather::hourAt(p, t);
            String text = ht ? Weather::weatherText(ht->code) : String();
            if (text.length()) s += ", " + text;
            float hpa = Weather::at(p, t, &Weather::Hour::pressure);
            if (!isnan(hpa)) { // left out when a long weather text needs the room
                String all = s + ", " + String((int)lroundf(hpa)) + " hPa";
                int16_t bx, by;
                uint16_t bw, bh;
                getdisplay().getTextBounds(all, 8, 200, &bx, &by, &bw, &bh);
                if (bx + bw <= 396) s = all;
            }
            getdisplay().setCursor(8, 222 + (i - 1) * 17);
            getdisplay().print(s);
        }

        // sun and moon at the place: the next rise and set of each
        updateEvents(now, p.lat, p.lon);
        static const char *evNames[] = {"SA ", "SU ", "MA ", "MU "};
        for (int i = 0; i < 4; i++) {
            getdisplay().setCursor(8 + i * 98, 256);
            getdisplay().print(evNames[i] + (event[i] > 0 ? hhmm(floor(event[i] / 60 + 0.5) * 60) : String("--:--")));
        }

        String info;
        if (p.loaded > 0) info = "Stand " + day(p.loaded) + " " + hhmm(p.loaded);
        if (p.status.length()) info += (info.length() ? ", " : "") + p.status;
        info += (info.length() ? ", " : "") + String("Open-Meteo");
        getdisplay().setCursor(8, 273);
        getdisplay().print(info);
        return PAGE_UPDATE;
    }
};

static Page *createPage(CommonData &common) {
    return new PageForecast(common);
}

PageDescription registerPageForecast("Forecast", createPage, 0, true);
