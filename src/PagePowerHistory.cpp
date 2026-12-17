// PowerHistory page of the RLCD / Signal K firmware: three values as history
// charts over 1 h, 4 h, 8 h or 24 h (default: battery state of charge, battery
// current, solar panel voltage). The values are chosen in the web interface
// like on every other page; the start range is the page option "range".
// Soft key 1 changes the range on the device.
#include "Pagedata.h"
#include "OBP60Extensions.h"
#include "ValueHistory.h"
#include <math.h>

class PagePowerHistory : public Page {
    int range = 1; // 4h, as the default of the web interface
    bool rangeLoaded = false;

    // value conversion SI -> display unit is affine for every formatter used here
    static void conversion(GwApi::BoatValue *bv, CommonData &cd, double &a, double &b) {
        b = convertValue(0.0, bv->getFormat(), cd);
        a = convertValue(1.0, bv->getFormat(), cd) - b;
        if (isnan(a) || isnan(b) || a == 0) { a = 1; b = 0; }
    }

    static String number(double v) {
        double av = fabs(v);
        if (av >= 100 || v == (long)v) return String(v, 0);
        if (av >= 10) return String(v, 1);
        return String(v, 2);
    }

    void label(int16_t x, int16_t y, const String &text, bool right) {
        int16_t x1, y1;
        uint16_t w, h;
        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        getdisplay().getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
        int16_t tx = right ? x - w - 2 : x + 2;
        getdisplay().fillRect(tx - 1, y - h - 1, w + 3, h + 3, commonData->bgcolor);
        getdisplay().setCursor(tx - x1, y);
        getdisplay().print(text);
    }

    void drawChart(GwApi::BoatValue *bv, int16_t top, int16_t height) {
        uint16_t fg = commonData->fgcolor;
        const int16_t textW = 100;               // left column: name and current value
        const int16_t cx = textW, cw = 396 - textW; // chart area
        const int16_t cy = top + 2, ch = height - 4;

        // --- name and current value
        String name = bv->getName();
        if (name.startsWith("xdr")) name = name.substring(3);
        getdisplay().setTextColor(fg);
        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        getdisplay().setCursor(4, top + 16);
        getdisplay().print(name.length() ? name : String("---"));
        String unit;
        if (bv->valid) {
            FormattedData f = formatValue(bv, *commonData, true); // demo values are in bv itself
            String sv = f.svalue;
            sv.replace("!", "");
            sv.trim();
            unit = f.unit;
            getdisplay().setFont(&Ubuntu_Bold16pt8b);
            getdisplay().setCursor(4, top + 46);
            getdisplay().print(sv);
        } else {
            getdisplay().setFont(&Ubuntu_Bold16pt8b);
            getdisplay().setCursor(4, top + 46);
            getdisplay().print("---");
        }
        if (unit.length() == 0) {
            // unit even without a current value
            GwApi::BoatValue tmp("unit");
            tmp.setFormat(bv->getFormat());
            tmp.value = 0;
            tmp.valid = true;
            unit = formatValue(&tmp, *commonData, true).unit;
        }
        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        getdisplay().setCursor(4, top + 66);
        getdisplay().print(unit);

        // --- frame and time grid (4 divisions)
        getdisplay().drawRect(cx, cy, cw, ch, fg);
        for (int d = 1; d < 4; d++) {
            int16_t x = cx + cw * d / 4;
            for (int16_t y = cy + 2; y < cy + ch - 1; y += 4) getdisplay().drawPixel(x, y, fg);
        }

        const ValueHistory::Series *s = valueHistory.find(bv);
        if (s == nullptr || name.length() == 0) return;

        // --- scale
        double a, b;
        conversion(bv, *commonData, a, b);
        const int N = ValueHistory::POINTS;
        double lo = INFINITY, hi = -INFINITY;
        for (int i = 0; i < N; i++) {
            float p = s->point(range, i);
            if (isnan(p)) continue;
            double v = a * p + b;
            if (v < lo) lo = v;
            if (v > hi) hi = v;
        }
        if (isinf(lo)) {
            label(cx + cw / 2 - 30, cy + ch / 2 + 6, "no data", false);
            return;
        }
        bool percent = unit == "%";
        if (percent) {
            lo = 0;
            hi = 100;
        } else {
            double span = hi - lo;
            double minSpan = fmax(fabs(hi), fabs(lo)) * 0.05;
            if (minSpan < 0.2) minSpan = 0.2;
            if (span < minSpan) {
                double mid = (hi + lo) / 2;
                lo = mid - minSpan / 2;
                hi = mid + minSpan / 2;
            }
            double pad = (hi - lo) * 0.08;
            lo -= pad;
            hi += pad;
        }
        auto ypix = [&](double v) {
            double t = (v - lo) / (hi - lo);
            int16_t y = cy + ch - 2 - (int16_t)lround(t * (ch - 4));
            if (y < cy + 1) y = cy + 1;
            if (y > cy + ch - 2) y = cy + ch - 2;
            return y;
        };

        // zero line (current changes sign between charging and discharging)
        if (lo < 0 && hi > 0) {
            int16_t y0 = ypix(0);
            for (int16_t x = cx + 1; x < cx + cw - 1; x += 2) getdisplay().drawPixel(x, y0, fg);
        }

        // --- curve: per pixel column the min/max of its points, joined to the previous column
        int plotW = cw - 2;
        bool havePrev = false;
        int16_t prevY = 0;
        for (int c = 0; c < plotW; c++) {
            int i0 = c * N / plotW, i1 = (c + 1) * N / plotW;
            if (i1 <= i0) i1 = i0 + 1;
            double cmin = INFINITY, cmax = -INFINITY, last = NAN;
            for (int i = i0; i < i1 && i < N; i++) {
                float p = s->point(range, i);
                if (isnan(p)) continue;
                double v = a * p + b;
                if (v < cmin) cmin = v;
                if (v > cmax) cmax = v;
                last = v;
            }
            if (isnan(last)) {
                havePrev = false;
                continue;
            }
            int16_t yTop = ypix(cmax), yBot = ypix(cmin);
            if (havePrev) {
                if (prevY < yTop) yTop = prevY;
                if (prevY > yBot) yBot = prevY;
            }
            int16_t x = cx + 1 + c;
            getdisplay().drawFastVLine(x, yTop, yBot - yTop + 1, fg);
            prevY = ypix(last);
            havePrev = true;
        }

        // --- scale labels
        label(cx + 1, cy + 14, number(hi), false);
        label(cx + 1, cy + ch - 2, number(lo), false);
    }

public:
    PagePowerHistory(CommonData &common) { commonData = &common; }

    void setupKeys() override {
        Page::setupKeys();
        commonData->keydata[0].label = ValueHistory::rangeName(range);
    }

    int handleKey(int key) override {
        if (key == 1) {
            range = (range + 1) % ValueHistory::RANGES;
            commonData->keydata[0].label = ValueHistory::rangeName(range);
            return 0;
        }
        if (key == 11) {
            commonData->keylock = !commonData->keylock;
            return 0;
        }
        return key;
    }

    void displayNew(PageData &pageData) override {
        if (!rangeLoaded) {
            String r = commonData->config->getString("page" + String(pageData.pageNumber) + "range");
            for (int i = 0; i < ValueHistory::RANGES; i++) {
                if (r == ValueHistory::rangeName(i)) range = i;
            }
            rangeLoaded = true;
            commonData->keydata[0].label = ValueHistory::rangeName(range);
        }
    }

    int displayPage(PageData &pageData) override {
        const int16_t top = 22, band = 86;
        for (int i = 0; i < 3; i++) {
            if (i < (int)pageData.values.size()) drawChart(pageData.values[i], top + i * band, band);
        }
        // time range in the upper right corner of the first chart
        static const char *grid[ValueHistory::RANGES] = {"15 min", "1 h", "2 h", "6 h"};
        label(396 - 1, top + 2 + 14, String(ValueHistory::rangeName(range)) + ", grid " + grid[range], true);
        return PAGE_UPDATE;
    }
};

static Page *createPage(CommonData &common) {
    return new PagePowerHistory(common);
}

// three values, chosen in the web interface (defaults: SOC, battery current, solar panel voltage)
PageDescription registerPagePowerHistory(
    "PowerHistory",
    createPage,
    3,
    true
);
