// Tides page: curve of the next 24 hours and the next high and low waters of one place.
// Places: own places (setting "tidePlaces", Open-Meteo) and the vessel position from the
// Signal K plugin "signalk-tides" (see Tides.h). Soft key ORT: next place.
#include <math.h>
#include <time.h>
#include "Pagedata.h"
#include "OBP60Extensions.h"
#include "Tides.h"

#define FRAM_TIDE_PLACE 0x0012

class PageTides : public Page {
    int place = 0;

    static String two(int v) { return v < 10 ? "0" + String(v) : String(v); }

    // local time from UTC with the time zone of the settings
    double tz() const { return commonData->config->getString(commonData->config->timeZone).toFloat() * 3600.0; }
    String hhmm(double utc) const {
        time_t t = (time_t)(utc + tz());
        struct tm tm;
        gmtime_r(&t, &tm);
        return two(tm.tm_hour) + ":" + two(tm.tm_min);
    }
    String day(double utc) const {
        static const char *names[] = {"So", "Mo", "Di", "Mi", "Do", "Fr", "Sa"};
        time_t t = (time_t)(utc + tz());
        struct tm tm;
        gmtime_r(&t, &tm);
        return names[tm.tm_wday];
    }
    static String metres(float v) { return String(v, 2) + " m"; }

    // UTF-8 names (Büsum) for the display fonts: Latin-1 0xA0..0xFF sits at 0x80..0xDF
    static String disp(const String &utf8) {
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

public:
    PageTides(CommonData &common) {
        commonData = &common;
        place = fram.read(FRAM_TIDE_PLACE);
    }

    void setupKeys() override {
        Page::setupKeys();
        commonData->keydata[0].label = Tides::count() > 1 ? "ORT" : "";
    }

    int handleKey(int key) override {
        if (key == 1 && Tides::count() > 1) {
            place = (place + 1) % Tides::count();
            fram.write(FRAM_TIDE_PLACE, place);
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
        int n = Tides::count();
        // the vessel entry may appear later: keep the key up to date
        commonData->keydata[0].label = n > 1 ? "ORT" : "";
        if (place >= n) place = 0;

        Tides::Place p;
        if (!Tides::get(place, p)) {
            getdisplay().setFont(&Ubuntu_Bold12pt8b);
            drawTextCenter(200, 120, "Gezeiten");
            getdisplay().setFont(&Ubuntu_Bold8pt8b);
            drawTextCenter(200, 160, "Keine Orte eingestellt.");
            drawTextCenter(200, 180, "Weboberfl\xC4" "che: Einstellungen > Gezeiten");
            return PAGE_UPDATE;
        }

        // title: place, source and datum
        getdisplay().setFont(&Ubuntu_Bold12pt8b);
        getdisplay().setCursor(8, 42);
        getdisplay().print(disp(p.name));
        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        String src = p.source + ", " + p.datum;
        if (src.length() > 26) src = src.substring(0, 26);
        drawTextRalign(392, 42, src);

        double now = Tides::now();
        if (p.ext.size() < 2 || now <= 0) {
            getdisplay().setFont(&Ubuntu_Bold10pt8b);
            drawTextCenter(200, 130, p.ext.size() < 2 ? "Noch keine Daten" : "Uhrzeit unbekannt");
            getdisplay().setFont(&Ubuntu_Bold8pt8b);
            if (p.ext.size() < 2) drawTextCenter(200, 155, p.status.length() ? p.status : String("wird geladen ..."));
            else drawTextCenter(200, 155, "Zeit kommt von GPS (Signal K) oder Internet");
            return PAGE_UPDATE;
        }

        // ---- curve: 3 hours back, 21 hours ahead
        const int16_t gx0 = 36, gx1 = 392, gy0 = 54, gy1 = 166;
        const double t0 = now - 3 * 3600.0, t1 = now + 21 * 3600.0;
        float lo = 1e9, hi = -1e9, v;
        for (int i = 0; i <= 144; i++) {
            if (Tides::levelAt(p, t0 + i * 600.0, v)) {
                lo = fminf(lo, v);
                hi = fmaxf(hi, v);
            }
        }
        if (lo > hi) { // window outside the data
            getdisplay().setFont(&Ubuntu_Bold10pt8b);
            drawTextCenter(200, 130, "Daten veraltet");
            getdisplay().setFont(&Ubuntu_Bold8pt8b);
            drawTextCenter(200, 155, p.status.length() ? p.status : String("wird geladen ..."));
            return PAGE_UPDATE;
        }
        float pad = fmaxf(0.1f, (hi - lo) * 0.12f);
        lo -= pad;
        hi += pad;
        auto X = [&](double t) -> int16_t { return gx0 + (int16_t)lround((t - t0) / (t1 - t0) * (gx1 - gx0)); };
        auto Y = [&](float lv) -> int16_t { return gy1 - (int16_t)lround((lv - lo) / (hi - lo) * (gy1 - gy0)); };

        getdisplay().drawFastHLine(gx0, gy1, gx1 - gx0, fg);
        getdisplay().drawFastVLine(gx0, gy0, gy1 - gy0, fg);
        // height axis in metres: round steps, marks at least 18 pixels apart, dotted lines
        static const float steps[] = {0.1f, 0.2f, 0.5f, 1, 2, 5};
        float step = steps[5];
        for (float s : steps) {
            if (s / (hi - lo) * (gy1 - gy0) >= 18) {
                step = s;
                break;
            }
        }
        for (int i = (int)ceilf(lo / step); i * step <= hi; i++) { // i * step: no "-0.0"
            int16_t y = Y(i * step);
            getdisplay().drawFastHLine(gx0 - 4, y, 4, fg);
            drawTextRalign(gx0 - 6, y + 5, String(i * step, step < 1 ? 1 : 0));
            for (int16_t x = gx0 + 5; x < gx1; x += 5) getdisplay().drawPixel(x, y, fg);
        }
        getdisplay().setCursor(4, gy1 + 14);
        getdisplay().print("m");
        // hour marks every 3 hours of local time
        double firstTick = ceil((t0 + tz()) / 10800.0) * 10800.0 - tz();
        for (double t = firstTick; t <= t1; t += 10800.0) {
            int16_t x = X(t);
            getdisplay().drawFastVLine(x, gy1 - 3, 7, fg);
            for (int16_t y = gy0; y < gy1 - 3; y += 6) getdisplay().drawPixel(x, y, fg);
            drawTextCenter(x, gy1 + 14, hhmm(t).substring(0, 2));
        }
        // curve, 2 pixels thick
        int16_t px = -1, py = 0;
        for (int16_t x = gx0; x <= gx1; x++) {
            double t = t0 + (double)(x - gx0) / (gx1 - gx0) * (t1 - t0);
            if (!Tides::levelAt(p, t, v)) {
                px = -1;
                continue;
            }
            int16_t y = Y(v);
            if (px >= 0) {
                getdisplay().drawLine(px, py, x, y, fg);
                getdisplay().drawLine(px, py + 1, x, y + 1, fg);
            }
            px = x;
            py = y;
        }
        // high and low waters in the window: time at the point
        for (const auto &e : p.ext) {
            if (e.t < t0 || e.t > t1) continue;
            int16_t x = X(e.t), y = Y(e.level);
            getdisplay().fillCircle(x, y, 3, fg);
            String s = hhmm(e.t);
            int16_t ty = e.high ? y - 7 : y + 17;
            if (ty < gy0 + 10) ty = y + 17;
            if (ty > gy1 - 2) ty = y - 7;
            int16_t tx = constrain(x, gx0 + 22, gx1 - 22);
            // background box so the curve does not run through the text
            getdisplay().fillRect(tx - 21, ty - 12, 42, 14, bg);
            drawTextCenter(tx, ty - 5, s);
        }
        // now
        float nowLevel = 0;
        bool haveNow = Tides::levelAt(p, now, nowLevel);
        int16_t xn = X(now);
        for (int16_t y = gy0; y < gy1; y += 4) getdisplay().drawFastVLine(xn, y, 2, fg);
        if (haveNow) {
            getdisplay().fillCircle(xn, Y(nowLevel), 5, fg);
            getdisplay().fillCircle(xn, Y(nowLevel), 2, bg);
        }

        // ---- now and the next four high and low waters
        const Tides::Extreme *next = nullptr;
        for (const auto &e : p.ext) {
            if (e.t > now) {
                next = &e;
                break;
            }
        }
        getdisplay().setFont(&Ubuntu_Bold10pt8b);
        getdisplay().setCursor(8, 206);
        if (haveNow) {
            String s = "Jetzt " + metres(nowLevel);
            if (next) s += next->high ? ", steigend" : ", fallend";
            getdisplay().print(s);
        }
        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        int shown = 0;
        for (const auto &e : p.ext) {
            if (e.t <= now || shown >= 4) continue;
            int16_t x = (shown % 2) ? 204 : 8, y = 228 + (shown / 2) * 20;
            getdisplay().setCursor(x, y);
            getdisplay().print(String(e.high ? "HW " : "NW ") + day(e.t) + " " + hhmm(e.t));
            drawTextRalign(x + 184, y, metres(e.level));
            shown++;
        }
        if (shown == 0) {
            getdisplay().setCursor(8, 228);
            getdisplay().print("Keine weiteren Daten");
        }
        // age of the data and why they are not newer
        String info;
        if (p.loaded > 0) info = "Stand " + day(p.loaded) + " " + hhmm(p.loaded);
        if (p.status.length()) info += (info.length() ? ", " : "") + p.status;
        if (p.bsh.length()) info += (info.length() ? ", " : "") + String("Daten (c) BSH"); // CC BY 4.0
        if (p.rws.length()) info += (info.length() ? ", " : "") + String("Daten Rijkswaterstaat");
        getdisplay().setCursor(8, 272);
        getdisplay().print(info);
        return PAGE_UPDATE;
    }
};

static Page *createPage(CommonData &common) {
    return new PageTides(common);
}

PageDescription registerPageTides("Tides", createPage, 0, true);
