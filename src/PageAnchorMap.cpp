// Page AnchorMap: the anchor watch of the device (as AnchorWatch, see Anchor.h) on a chart
// from the Maps Converter (see MapView.h). Anchor in the middle (the boat while the anchor is
// up), alarm circle, track of the last hour, boat with heading. The zoom follows the radius
// and the largest distance. Position: Signal K (navigation.position), or the demo.
// Soft keys: DROP / RAISE, "R -" and "R +" for the alarm radius.
#include <math.h>
#include "Pagedata.h"
#include "OBP60Extensions.h"
#include "Anchor.h"
#include "AnchorDraw.h"
#include "MapView.h"

class PageAnchorMap : public Page {
    static const int16_t TOP = 20, HEIGHT = 260;   // map area between header and footer
    static const int16_t CX = 200, CY = TOP + HEIGHT / 2;
    static const int ZMIN = 10, ZMAX = 17;

    void labels() {
        commonData->keydata[0].label = Anchor::local().set ? "RAISE" : "DROP";
        commonData->keydata[1].label = "R -";
        commonData->keydata[2].label = "R +";
        commonData->keydata[3].label = "";
    }

    // largest zoom at which "need" metres fit into "pixels"
    static int zoomFor(double lat, double need, double pixels) {
        double mpp = need / pixels;
        int z = (int)floor(log2(156543.03392 * cos(lat * DEG_TO_RAD) / mpp));
        return constrain(z, ZMIN, ZMAX);
    }

    // circle with a light border, visible on the map
    void ring(int16_t r, uint16_t fg, uint16_t bg) {
        for (int16_t d = -2; d <= 2; d++) {
            if (r + d > 0) getdisplay().drawCircle(CX, CY, r + d, d == -2 || d == 2 ? bg : fg);
        }
    }

    void scale(double lat, int zoom) {
        static const int steps[] = {5, 10, 20, 25, 50, 100, 200, 250, 500, 1000, 2000};
        double mpp = MapView::metersPerPixel(lat, zoom);
        int meters = steps[0];
        for (int s : steps) {
            if (s / mpp <= 110) meters = s;
        }
        int px = (int)lround(meters / mpp);
        uint16_t fg = commonData->fgcolor, bg = commonData->bgcolor;
        int16_t x = 6, y = TOP + HEIGHT - 10;
        getdisplay().fillRect(x - 3, y - 20, max(px, 40) + 6, 27, bg);
        getdisplay().fillRect(x, y, px, 3, fg);
        getdisplay().fillRect(x, y - 5, 2, 8, fg);
        getdisplay().fillRect(x + px - 2, y - 5, 2, 8, fg);
        getdisplay().setCursor(x, y - 6);
        getdisplay().print(meters >= 1000 ? String(meters / 1000) + " km" : String(meters) + " m");
    }

    static String meters(double m) { return isnan(m) ? String("---") : String((int)lround(m)) + " m"; }

public:
    PageAnchorMap(CommonData &common) { commonData = &common; }

    void setupKeys() override {
        Page::setupKeys();
        labels();
    }

    int handleKey(int key) override {
        switch (key) {
        case 1:
            if (Anchor::local().set) Anchor::raise();
            else Anchor::drop();
            break;
        case 2: Anchor::stepRadius(-1); break;
        case 3: Anchor::stepRadius(+1); break;
        case 11: commonData->keylock = !commonData->keylock; break;
        default: return key;
        }
        labels();
        return 0;
    }

    int displayPage(PageData &pageData) override {
        // values: LAT, LON, HDT (fixed)
        GwApi::BoatValue *hdt = pageData.values[2];
        uint16_t fg = commonData->fgcolor, bg = commonData->bgcolor;
        labels(); // the anchor may also be set in the web interface
        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        getdisplay().setTextColor(fg);

        const Anchor::Watch &w = Anchor::local();
        Anchor::Fix boat = Anchor::boat();
        double lat0, lon0;
        if (w.set) {
            lat0 = w.lat;
            lon0 = w.lon;
        } else if (boat.valid) {
            lat0 = boat.lat;
            lon0 = boat.lon;
        } else {
            getdisplay().setFont(&Ubuntu_Bold12pt8b);
            drawTextCenter(CX, CY - 10, "no position");
            getdisplay().setFont(&Ubuntu_Bold8pt8b);
            drawTextCenter(CX, CY + 15, "position comes from Signal K");
            return PAGE_UPDATE;
        }

        // zoom: radius (and the largest distance) with some room in the map height
        double need = 30;
        if (w.set) need = fmax(need, fmax(w.radius * 1.25, w.maxDist * 1.1));
        int zoom = zoomFor(lat0, need, HEIGHT / 2 - 8);
        MapView::want(lat0, lon0, zoom);
        bool drawn = MapView::draw(0, TOP, 400, HEIGHT, lat0, lon0, zoom, fg);
        String st = MapView::status();

        auto px = [&](double lat, double lon, int16_t &x, int16_t &y) {
            double dx, dy;
            MapView::offset(lat0, lon0, lat, lon, zoom, dx, dy);
            x = CX + (int16_t)lround(dx);
            y = CY + (int16_t)lround(dy);
            return x >= 0 && x < 400 && y >= TOP && y < TOP + HEIGHT;
        };
        double mpp = MapView::metersPerPixel(lat0, zoom);

        if (w.set) ring((int16_t)lround(w.radius / mpp), fg, bg);

        // track: small dots with a light halo
        int n = Anchor::trackCount();
        for (int i = 0; i < n; i++) {
            Anchor::Fix f = Anchor::trackPoint(i);
            int16_t x, y;
            if (f.valid && px(f.lat, f.lon, x, y)) getdisplay().fillRect(x, y, 2, 2, fg);
        }

        int16_t bx = CX, by = CY;
        bool boatVisible = boat.valid && px(boat.lat, boat.lon, bx, by);
        if (w.set) {
            if (boatVisible) { // dashed line anchor - boat
                int steps = (int)(hypot(bx - CX, by - CY) / 3);
                for (int s = 3; s < steps - 3; s += 2) {
                    getdisplay().fillRect(CX + (bx - CX) * s / steps, CY + (by - CY) * s / steps, 2, 2, fg);
                }
            }
            getdisplay().fillCircle(CX, CY, 12, bg);
            AnchorDraw::anchorSymbol(CX, CY, fg);
        }
        if (boatVisible) {
            getdisplay().fillCircle(bx, by, 11, bg);
            if (hdt && hdt->valid) {
                Point c = {(double)bx, (double)by};
                std::vector<Point> hull = {{c.x, c.y - 11}, {c.x + 5, c.y - 3}, {c.x + 5, c.y + 9},
                                           {c.x - 5, c.y + 9}, {c.x - 5, c.y - 3}, {c.x, c.y - 11}};
                std::vector<Point> r = rotatePoints(c, hull, hdt->value * RAD_TO_DEG);
                for (size_t i = 0; i + 1 < r.size(); i++) {
                    getdisplay().drawLine(r[i].x, r[i].y, r[i + 1].x, r[i + 1].y, fg);
                    getdisplay().drawLine(r[i].x + 1, r[i].y, r[i + 1].x + 1, r[i + 1].y, fg);
                }
            } else {
                getdisplay().fillCircle(bx, by, 5, fg);
            }
        }

        // state box top right
        getdisplay().setFont(&Ubuntu_Bold12pt8b);
        int16_t boxW = 150, boxX = 400 - boxW;
        getdisplay().fillRect(boxX, TOP, boxW, 76, bg);
        getdisplay().drawRect(boxX, TOP, boxW, 76, fg);
        bool alarm = w.state == Anchor::ALARM;
        if (alarm) getdisplay().fillRect(boxX + 1, TOP + 1, boxW - 2, 26, fg);
        getdisplay().setTextColor(alarm ? bg : fg);
        drawTextCenter(boxX + boxW / 2, TOP + 13, w.set ? Anchor::stateName(w.state) : "ANCHOR UP");
        getdisplay().setTextColor(fg);
        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        getdisplay().setCursor(boxX + 6, TOP + 44);
        getdisplay().print("Dist");
        drawTextRalign(boxX + boxW - 6, TOP + 44, w.set ? meters(w.dist) : String("---"));
        getdisplay().setCursor(boxX + 6, TOP + 62);
        getdisplay().print("R / max");
        drawTextRalign(boxX + boxW - 6, TOP + 62, String((int)lround(w.radius)) + " / " + (w.set ? String((int)lround(w.maxDist)) : String("-")));

        // position top left, scale, notes
        if (boat.valid) {
            AnchorDraw::label(4, TOP + 16, AnchorDraw::degMin(boat.lat, 'N', 'S'), false, fg, bg);
            AnchorDraw::label(4, TOP + 32, AnchorDraw::degMin(boat.lon, 'E', 'W'), false, fg, bg);
        }
        scale(lat0, zoom);
        String note;
        if (Anchor::sounding()) note = "Any key: silence";
        else if (!w.set) note = "DROP sets the anchor";
        else if (!drawn) note = st.length() ? st : String("loading map");
        else note = MapView::attribution(commonData->config->getString("mapType").toInt());
        AnchorDraw::label(396, TOP + HEIGHT - 6, note, true, fg, bg);
        return PAGE_UPDATE;
    }
};

static Page *createPage(CommonData &common) {
    return new PageAnchorMap(common);
}

PageDescription registerPageAnchorMap("AnchorMap", createPage, 0, {"LAT", "LON", "HDT"}, true);
