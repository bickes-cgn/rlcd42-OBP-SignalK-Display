// Page "Map": chart around the own position from a Maps Converter server (see MapView.h).
// North up, the own position always in the middle. Arrow: where the boat is in 10 minutes
// (course and speed over ground, COG/SOG; without COG the heading HDT); without speed a short
// line in the heading direction.
// Soft keys: 1 ZOOM - / 2 ZOOM + (zoom 8 .. 17, kept in the FRAM data).
// Without a GPS position and with "useSimuData" the demo position of the anchor watch is used.
#include <math.h>
#include "Pagedata.h"
#include "OBP60Extensions.h"
#include "MapView.h"
#include "Anchor.h"

#define FRAM_MAP_ZOOM 0x0015

class PageMap : public Page {
    static const int ZMIN = 8, ZMAX = 17;
    static const int16_t TOP = 20, HEIGHT = 260;   // map area between header and footer
    static const int16_t CX = 200, CY = TOP + HEIGHT / 2;
    int zoom = 15;

    // text with a background box, so it stays readable on the map
    void label(int16_t x, int16_t y, const String &text, bool right = false) {
        uint16_t fg = commonData->fgcolor, bg = commonData->bgcolor;
        int16_t x1, y1;
        uint16_t tw, th;
        getdisplay().getTextBounds(text, 0, 0, &x1, &y1, &tw, &th);
        int16_t left = right ? x - tw - x1 : x;
        getdisplay().fillRect(left + x1 - 3, y + y1 - 2, tw + 6, th + 4, bg);
        getdisplay().setTextColor(fg);
        getdisplay().setCursor(left, y);
        getdisplay().print(text);
    }

    // thick line with a light border, visible on dark and on light map parts; len in pixels,
    // with an arrow head when arrow is set
    void heading(double rad, double len, bool arrow) {
        uint16_t fg = commonData->fgcolor, bg = commonData->bgcolor;
        double s = sin(rad), c = cos(rad);
        int16_t ex = CX + (int16_t)lround(len * s), ey = CY - (int16_t)lround(len * c);
        // arrow head: tip at the end, base 12 px back, 7 px to each side
        int16_t bx = CX + (int16_t)lround((len - 12) * s), by = CY - (int16_t)lround((len - 12) * c);
        int16_t lx = bx + (int16_t)lround(7 * c), ly = by + (int16_t)lround(7 * s);
        int16_t rx = bx - (int16_t)lround(7 * c), ry = by - (int16_t)lround(7 * s);
        for (int pass = 0; pass < 2; pass++) {
            int r = pass == 0 ? 3 : 1;
            uint16_t col = pass == 0 ? bg : fg;
            for (int ox = -r; ox <= r; ox++) {
                for (int oy = -r; oy <= r; oy++) {
                    if (ox * ox + oy * oy > r * r + 1) continue;
                    getdisplay().drawLine(CX + ox, CY + oy, (arrow ? bx : ex) + ox, (arrow ? by : ey) + oy, col);
                    if (arrow && pass == 0) {
                        getdisplay().drawLine(ex + ox, ey + oy, lx + ox, ly + oy, col);
                        getdisplay().drawLine(ex + ox, ey + oy, rx + ox, ry + oy, col);
                        getdisplay().drawLine(lx + ox, ly + oy, rx + ox, ry + oy, col);
                    }
                }
            }
            if (arrow && pass == 1) getdisplay().fillTriangle(ex, ey, lx, ly, rx, ry, fg);
        }
    }

    void boat() {
        uint16_t fg = commonData->fgcolor, bg = commonData->bgcolor;
        getdisplay().fillCircle(CX, CY, 9, bg);
        getdisplay().drawCircle(CX, CY, 8, fg);
        getdisplay().drawCircle(CX, CY, 7, fg);
        getdisplay().fillCircle(CX, CY, 3, fg);
    }

    // scale bar bottom left: a round length of 50 .. 130 pixels
    void scale(double lat) {
        static const int steps[] = {10, 20, 50, 100, 200, 250, 500, 1000, 2000, 5000, 10000, 20000};
        double mpp = MapView::metersPerPixel(lat, zoom);
        int meters = steps[0];
        for (int s : steps) {
            if (s / mpp <= 130) meters = s;
        }
        int px = (int)lround(meters / mpp);
        String text = meters >= 1000 ? String(meters / 1000) + " km" : String(meters) + " m";
        uint16_t fg = commonData->fgcolor, bg = commonData->bgcolor;
        int16_t x = 6, y = TOP + HEIGHT - 10;
        getdisplay().fillRect(x - 3, y - 20, px + 6, 27, bg);
        getdisplay().fillRect(x, y, px, 3, fg);
        getdisplay().fillRect(x, y - 5, 2, 8, fg);
        getdisplay().fillRect(x + px - 2, y - 5, 2, 8, fg);
        getdisplay().setTextColor(fg);
        getdisplay().setCursor(x, y - 6);
        getdisplay().print(text);
    }

public:
    PageMap(CommonData &common) {
        commonData = &common;
        int z = fram.read(FRAM_MAP_ZOOM);
        if (z >= ZMIN && z <= ZMAX) zoom = z;
    }

    void setupKeys() override {
        Page::setupKeys();
        commonData->keydata[0].label = "ZOOM -";
        commonData->keydata[1].label = "ZOOM +";
    }

    int handleKey(int key) override {
        if (key == 1 || key == 2) {
            int z = constrain(zoom + (key == 2 ? 1 : -1), ZMIN, ZMAX);
            if (z != zoom) {
                zoom = z;
                fram.write(FRAM_MAP_ZOOM, zoom);
            }
            return 0;
        }
        if (key == 11) {
            commonData->keylock = !commonData->keylock;
            return 0;
        }
        return key;
    }

    int displayPage(PageData &pageData) override {
        // values: LAT, LON, HDT, COG, SOG (fixed)
        GwApi::BoatValue *lat = pageData.values[0], *lon = pageData.values[1], *hdt = pageData.values[2];
        GwApi::BoatValue *cog = pageData.values[3], *sog = pageData.values[4];
        uint16_t fg = commonData->fgcolor;
        getdisplay().setFont(&Ubuntu_Bold8pt8b);

        double la = 0, lo = 0, hd = NAN;
        bool pos = lat->valid && lon->valid;
        if (pos) {
            la = lat->value;
            lo = lon->value;
            if (hdt->valid) hd = hdt->value;
        } else {
            Anchor::Fix f;
            double h;
            if (Anchor::demoPosition(millis(), f, h)) {
                pos = true;
                la = f.lat;
                lo = f.lon;
                hd = hdt->valid ? hdt->value : h;
            }
        }
        if (!pos) {
            getdisplay().setFont(&Ubuntu_Bold12pt8b);
            drawTextCenter(CX, CY, "no GPS position");
            return PAGE_UPDATE;
        }

        MapView::want(la, lo, zoom);
        bool drawn = MapView::draw(0, TOP, 400, HEIGHT, la, lo, zoom, fg);
        String st = MapView::status();
        if (!drawn) {
            getdisplay().setFont(&Ubuntu_Bold12pt8b);
            drawTextCenter(CX, CY - 40, st.length() ? st : String("loading map"));
            getdisplay().setFont(&Ubuntu_Bold8pt8b);
        }

        // 10-minute arrow: SOG (m/s) * 600 s in pixels of this zoom; COG first, else the heading
        double dir = cog->valid ? cog->value : hd;
        double mpp = MapView::metersPerPixel(la, zoom);
        double len = sog->valid ? sog->value * 600.0 / mpp : 0;
        bool arrow = !isnan(dir) && len >= 15;
        if (arrow) heading(dir, fmin(len, 240.0), true);
        else if (!isnan(hd)) heading(hd, 30, false); // standing still or no speed: heading only
        boat();

        label(6, TOP + 16, "Zoom " + String(zoom) + (arrow ? ", Pfeil 10 min" : ""));
        if (drawn && st.length()) label(394, TOP + 16, st, true);
        scale(la);
        int mtype = commonData->config->getString("mapType").toInt();
        label(394, TOP + HEIGHT - 6, MapView::attribution(mtype), true);
        return PAGE_UPDATE;
    }
};

static Page *createPage(CommonData &common) {
    return new PageMap(common);
}

PageDescription registerPageMap("Map", createPage, 0, {"LAT", "LON", "HDT", "COG", "SOG"}, true);
