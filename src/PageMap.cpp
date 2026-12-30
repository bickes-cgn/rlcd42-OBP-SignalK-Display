// Page "Map": chart around the own position from a Maps Converter server (see MapView.h).
// North up, the own position always in the middle. Arrow: where the boat is in 10 minutes
// (course and speed over ground, COG/SOG; without COG the heading HDT); without speed a short
// line in the heading direction.
// Soft keys: 1 ZOOM - / 2 ZOOM + (zoom 8 .. 17, kept in the FRAM data), 5 AIS, 6 AUTO (zoom).
// Without a GPS position and with "useSimuData" the demo position of the anchor watch is used.
#include <math.h>
#include "Pagedata.h"
#include "OBP60Extensions.h"
#include "MapView.h"
#include "Anchor.h"
#include "Ais.h"

#define FRAM_MAP_ZOOM 0x0015
#define FRAM_MAP_AIS 0x0016   // other vessels: see AisMode
#define FRAM_MAP_AUTO 0x0017  // 1 = automatic zoom

class PageMap : public Page {
    static const int ZMIN = 8, ZMAX = 17;
    static const int16_t CX = 200;
    // map area: between header and footer, or the whole screen while both are hidden
    int16_t TOP = 20, HEIGHT = 260, CY = 150;
    int zoom = 15;
    bool autoZoom = false;
    unsigned long autoChanged = 0;    // millis() of the last automatic change, 0 = none yet
    unsigned long closeSince = 0;     // automatic zoom is closer than the wide view since, 0 = it is not
    unsigned long handSince = 0;      // zoomed by hand while AUTO is on, 0 = not
    static const unsigned long WIDEN_MS = 7UL * 60 * 1000; // then the view goes wide again

    // Automatic zoom, the boat stays in the middle: far enough out that every moving vessel within
    // 20 km is on the map, so the river is seen as far as there is traffic; without one a fixed
    // wide view. A change waits 60 s, the map must not reload and flash all the time.
    static const int AUTO_MIN = 11, AUTO_MAX = 14, AUTO_IDLE = 12;
    void chooseZoom(double la, double lo) {
        static Ais::Ship list[Ais::MAX_SHIPS];
        int n = Ais::ships(list, Ais::MAX_SHIPS);
        int best = AUTO_MAX;
        bool any = false;
        for (int i = 0; i < n; i++) {
            if (list[i].sog < Ais::MOVING_MS) continue;
            double north = (list[i].lat - la) * 111320.0, east = (list[i].lon - lo) * 111320.0 * cos(la * DEG_TO_RAD);
            if (hypot(north, east) > 20000) continue;
            any = true;
            while (best > AUTO_MIN) {
                double dx, dy;
                MapView::offset(la, lo, list[i].lat, list[i].lon, best, dx, dy);
                if (fabs(dx) <= CX - 20 && fabs(dy) <= HEIGHT / 2 - 20) break;
                best--;
            }
        }
        if (!any) best = AUTO_IDLE;
        // a close view only for a while: after 7 minutes wide again, until the traffic allows it anew
        if (best <= AUTO_IDLE) closeSince = 0;
        else if (!closeSince) closeSince = millis() | 1;
        else if (millis() - closeSince > WIDEN_MS) best = AUTO_IDLE;
        if (best == zoom) return;
        if (autoChanged && millis() - autoChanged < 60000) return;
        zoom = best;
        autoChanged = millis();
    }
    enum AisMode { AIS_MOVING = 0, AIS_OFF = 1, AIS_ALL = 2 }; // key AIS: off -> on -> all
    int ais = AIS_MOVING;

    // string of beads (dark rings with a light centre) along the way the vessel has come
    void track(const Ais::Ship &s, double la, double lo) {
        static Ais::Point p[Ais::TRACK_POINTS];
        int n = Ais::track(s.id, p, Ais::TRACK_POINTS);
        uint16_t fg = commonData->fgcolor, bg = commonData->bgcolor;
        double px = 0, py = 0, rest = 0;
        for (int i = 0; i <= n; i++) { // the last segment ends at the vessel
            double dx, dy;
            MapView::offset(la, lo, i < n ? p[i].lat : s.lat, i < n ? p[i].lon : s.lon, zoom, dx, dy);
            double x = CX + dx, y = CY + dy;
            if (i > 0) {
                double len = hypot(x - px, y - py), d = rest;
                for (; d < len; d += 8) {
                    int16_t qx = (int16_t)lround(px + (x - px) * d / len), qy = (int16_t)lround(py + (y - py) * d / len);
                    if (qx < 4 || qx > 395 || qy < TOP + 4 || qy > TOP + HEIGHT - 5) continue;
                    getdisplay().fillCircle(qx, qy, 4, fg);
                    getdisplay().fillCircle(qx, qy, 1, bg);
                }
                rest = d - len;
            }
            px = x;
            py = y;
        }
    }

    // other vessels; moving: triangle in the direction of the course, line = way in 2 minutes, name
    void vessels(double la, double lo) {
        static Ais::Ship list[Ais::MAX_SHIPS];
        uint16_t fg = commonData->fgcolor, bg = commonData->bgcolor;
        int n = Ais::ships(list, Ais::MAX_SHIPS);
        double mpp = MapView::metersPerPixel(la, zoom);
        // tracks first, so that no track covers a vessel
        for (int i = 0; i < n; i++) {
            if (list[i].sog >= Ais::MOVING_MS && !commonData->quiet) track(list[i], la, lo);
        }
        for (int i = 0; i < n; i++) {
            const Ais::Ship &s = list[i];
            double dx, dy;
            MapView::offset(la, lo, s.lat, s.lon, zoom, dx, dy);
            if (fabs(dx) > CX - 8 || fabs(dy) > HEIGHT / 2 - 8) continue; // outside the map
            int16_t x = CX + (int16_t)lround(dx), y = CY + (int16_t)lround(dy);
            if (s.sog < Ais::MOVING_MS) {
                if (ais != AIS_ALL) continue;
                // moored or at anchor: hollow diamond without direction, name only when zoomed in;
                // filled light inside and around, so it differs from the symbols of the chart
                auto diamond = [&](int16_t r, uint16_t col) {
                    getdisplay().fillTriangle(x - r, y, x, y - r, x + r, y, col);
                    getdisplay().fillTriangle(x - r, y, x, y + r, x + r, y, col);
                };
                diamond(9, bg);
                diamond(7, fg);
                diamond(4, bg);
                if (!commonData->quiet && zoom >= 15 && s.name[0] && y < TOP + HEIGHT - 30 && y > TOP + 30)
                    label(x + 9, y + 4, String(s.name).substring(0, 12), x > 290);
                continue;
            }
            double dir = isnan(s.cog) ? 0 : s.cog, sn = sin(dir), cs = cos(dir);
            auto px = [&](double ahead, double side) { return (int16_t)lround(x + ahead * sn + side * cs); };
            auto py = [&](double ahead, double side) { return (int16_t)lround(y - ahead * cs + side * sn); };
            if (!isnan(s.cog)) {
                double len = fmin(s.sog * 120.0 / mpp, 90.0);
                // stop at the edge of the map: header and footer stay free
                while (len > 0 && (px(len, 0) < 1 || px(len, 0) > 398 || py(len, 0) < TOP + 1 || py(len, 0) > TOP + HEIGHT - 2)) len -= 2;
                if (len > 9) {
                    getdisplay().drawLine(x + 1, y, px(len, 0) + 1, py(len, 0), bg);
                    getdisplay().drawLine(x, y, px(len, 0), py(len, 0), fg);
                }
            }
            getdisplay().fillTriangle(px(11, 0), py(11, 0), px(-8, 8), py(-8, 8), px(-8, -8), py(-8, -8), bg);
            getdisplay().fillTriangle(px(8, 0), py(8, 0), px(-6, 5), py(-6, 5), px(-6, -5), py(-6, -5), fg);
            if (!commonData->quiet && zoom >= 13 && s.name[0] && y < TOP + HEIGHT - 30 && y > TOP + 30)
                label(x + 10, y + 4, String(s.name).substring(0, 12), x > 290);
        }
    }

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

    struct ShipCards {
        String name, card[5];
        int count = 0;
    };

    // data of the nearest moving vessel; false = none
    bool nearest(double la, double lo, ShipCards &out) {
        static Ais::Ship list[Ais::MAX_SHIPS];
        int n = Ais::ships(list, Ais::MAX_SHIPS);
        double mx = 111320.0 * cos(la * DEG_TO_RAD), my = 111320.0;
        int best = -1;
        double bestDist = 0, east = 0, north = 0;
        for (int i = 0; i < n; i++) {
            if (list[i].sog < Ais::MOVING_MS) continue;
            double e = (list[i].lon - lo) * mx, no = (list[i].lat - la) * my, d = hypot(e, no);
            if (best < 0 || d < bestDist) {
                best = i;
                bestDist = d;
                east = e;
                north = no;
            }
        }
        if (best < 0) return false;
        const Ais::Ship &s = list[best];
        out.name = s.name[0] ? s.name : "Schiff";
        static const char *points[] = {"N", "NO", "O", "SO", "S", "SW", "W", "NW"};
        double bearing = atan2(east, north) * RAD_TO_DEG;
        out.count = 0;
        auto add = [&](const String &t) { out.card[out.count++] = t; };
        add(out.name);
        // AIS only sends a destination; "A-B" or "A>B" entered on board is shown as from - to
        String dest = s.dest;
        dest.replace("<", "");
        while (dest.indexOf("  ") >= 0) dest.replace("  ", " ");
        dest.trim();
        int sep = dest.indexOf('>');
        if (sep < 0 && dest.indexOf(' ') < 0) sep = dest.indexOf('-');
        if (sep > 0 && sep < (int)dest.length() - 1)
            add("von " + dest.substring(0, sep) + " bis " + dest.substring(sep + 1));
        else if (dest.length())
            add("bis " + dest);
        String size;
        if (s.length > 0) {
            size = String((int)lround(s.length));
            if (s.beam > 0) size += " x " + String((int)lround(s.beam));
            size += " m";
        }
        if (s.draft > 0) size += (size.length() ? ", " : "") + String("Tg ") + String(s.draft, 1) + " m";
        if (size.length()) add(size);
        const char *flag = nation(s.mid);
        if (flag) add(String("Nat: ") + flag);
        String move = (bestDist < 1000 ? String((int)(bestDist / 10) * 10) + " m " : String(bestDist / 1000, 1) + " km ") +
                      points[(int)lround((bearing + 360) / 45) % 8] + ", " + String(s.sog * 3.6, 1) + " km/h";
        if (!isnan(s.cog)) move += ", " + String((int)lround(s.cog * RAD_TO_DEG) % 360) + "\x90";
        add(move);
        return true;
    }

    // no vessel moving: the names of the last three, grey (every second pixel) above the copyright
    void recentShips() {
        char names[3][21];
        int n = Ais::recent(names, 3);
        uint16_t bg = commonData->bgcolor;
        for (int i = 0; i < n; i++) {
            int16_t y = TOP + HEIGHT - 6 - 19 * (n - i); // newest at the top
            int16_t x1, y1;
            uint16_t tw, th;
            getdisplay().getTextBounds(names[i], 0, 0, &x1, &y1, &tw, &th);
            label(394, y, names[i], true);
            int16_t left = 394 - tw, top = y + y1;
            for (int16_t py = top; py < top + (int16_t)th; py++)
                for (int16_t px = left + ((left + py) & 1); px <= 394; px += 2) getdisplay().drawPixel(px, py, bg);
        }
    }

    // flag state by the maritime identification digits of the MMSI (ships seen on the Danube)
    static const char *nation(int mid) {
        switch (mid) {
        case 201: return "Albanien";
        case 203: return "\xB6sterreich";
        case 205: return "Belgien";
        case 207: return "Bulgarien";
        case 209: case 210: case 212: return "Zypern";
        case 211: case 218: return "Deutschland";
        case 215: case 229: case 248: case 249: case 256: return "Malta";
        case 227: case 228: return "Frankreich";
        case 238: return "Kroatien";
        case 243: return "Ungarn";
        case 244: case 245: case 246: return "Niederlande";
        case 253: return "Luxemburg";
        case 261: return "Polen";
        case 264: return "Rum\xC4nien";
        case 267: return "Slowakei";
        case 269: return "Schweiz";
        case 270: return "Tschechien";
        case 272: return "Ukraine";
        case 279: return "Serbien";
        default: return nullptr;
        }
    }

    // bottom line: the data of the vessel as cards that replace each other, then the copyright
    static const unsigned long CARD_MS = 4000, COPYRIGHT_MS = 1000;
    static const unsigned long OPENED_MS = 5000; // the copyright after opening the map (attribution guideline)
    unsigned long openedAt = 0;
    static const int16_t CARD_W = 244;
    String cardShip;                  // vessel of the cards
    unsigned long cardStart = 0;

    void card(const ShipCards &ship, const String &copyright) {
        if (ship.name != cardShip) {  // another vessel: start with its name
            cardShip = ship.name;
            cardStart = millis();
        }
        unsigned long t = (millis() - cardStart) % (ship.count * CARD_MS + COPYRIGHT_MS);
        int i = t / CARD_MS; // == count: the copyright, shorter than a card
        String text = i < ship.count ? ship.card[i] : copyright;
        int16_t x1, y1;
        uint16_t tw, th;
        for (getdisplay().getTextBounds(text, 0, 0, &x1, &y1, &tw, &th); tw > CARD_W && text.length();
             getdisplay().getTextBounds(text, 0, 0, &x1, &y1, &tw, &th))
            text.remove(text.length() - 1);
        label(394, TOP + HEIGHT - 6, text, true);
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
        autoZoom = fram.read(FRAM_MAP_AUTO) == 1;
        ais = fram.read(FRAM_MAP_AIS);
        if (ais != AIS_OFF && ais != AIS_ALL) ais = AIS_MOVING;
    }

    void displayNew(PageData &) override { openedAt = millis(); }

    void setupKeys() override {
        Page::setupKeys();
        commonData->keydata[0].label = "ZOOM -";
        commonData->keydata[1].label = "ZOOM +";
        commonData->keydata[4].label = "AIS";
        commonData->keydata[5].label = "AUTO";
    }

    int handleKey(int key) override {
        if (key == 1 || key == 2) {
            int z = constrain(zoom + (key == 2 ? 1 : -1), ZMIN, ZMAX);
            // by hand: with AUTO on, the automatic zoom comes back after 7 minutes
            if (autoZoom) handSince = millis() | 1;
            zoom = z;
            fram.write(FRAM_MAP_ZOOM, zoom);
            return 0;
        }
        if (key == 5) {
            ais = ais == AIS_OFF ? AIS_MOVING : ais == AIS_MOVING ? AIS_ALL : AIS_OFF;
            fram.write(FRAM_MAP_AIS, ais);
            return 0;
        }
        if (key == 6) {
            autoZoom = !autoZoom;
            autoChanged = closeSince = handSince = 0;
            fram.write(FRAM_MAP_AUTO, autoZoom ? 1 : 0);
            if (!autoZoom) zoom = constrain((int)fram.read(FRAM_MAP_ZOOM), ZMIN, ZMAX);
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
        TOP = commonData->barsHidden ? 0 : 20;
        HEIGHT = commonData->barsHidden ? 300 : 260;
        CY = TOP + HEIGHT / 2;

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

        Ais::want();
        if (handSince && millis() - handSince > WIDEN_MS) handSince = autoChanged = closeSince = 0;
        bool automatic = autoZoom && !handSince;
        if (automatic) chooseZoom(la, lo);
        bool quiet = commonData->quiet;
        MapView::want(la, lo, zoom);
        bool drawn = MapView::draw(0, TOP, 400, HEIGHT, la, lo, zoom, fg);
        String st = MapView::status();
        if (!drawn) {
            getdisplay().setFont(&Ubuntu_Bold12pt8b);
            drawTextCenter(CX, CY - 40, st.length() ? st : String("loading map"));
            getdisplay().setFont(&Ubuntu_Bold8pt8b);
        }

        if (ais != AIS_OFF) {
            vessels(la, lo);
        }

        // 10-minute arrow: SOG (m/s) * 600 s in pixels of this zoom; COG first, else the heading
        double dir = cog->valid ? cog->value : hd;
        double mpp = MapView::metersPerPixel(la, zoom);
        double len = sog->valid ? sog->value * 600.0 / mpp : 0;
        bool arrow = !isnan(dir) && len >= 15;
        if (arrow) heading(dir, fmin(len, 240.0), true);
        else if (!isnan(hd)) heading(hd, 30, false); // standing still or no speed: heading only
        boat();

        if (quiet) {
            // only map, vessels and own boat
            refreshtime = 1000;
            return PAGE_UPDATE;
        }
        label(6, TOP + 16, "Zoom " + String(zoom) + (automatic ? " auto" : "") + (ais == AIS_OFF ? "  AIS aus" : ais == AIS_ALL ? "  AIS alle" : "  AIS ein"));
        if (drawn && st.length()) label(394, TOP + 16, st, true);
        scale(la);
        String copyright = MapView::attribution(commonData->config->getString("mapType").toInt());
        ShipCards ship;
        if (millis() - openedAt < OPENED_MS) {
            label(394, TOP + HEIGHT - 6, copyright, true);
        } else if (ais != AIS_OFF && nearest(la, lo, ship)) {
            refreshtime = 1000;
            card(ship, copyright);
        } else {
            refreshtime = 1000;
            cardShip = "";
            label(394, TOP + HEIGHT - 6, copyright, true);
            if (ais != AIS_OFF) recentShips();
        }
        return PAGE_UPDATE;
    }
};

static Page *createPage(CommonData &common) {
    return new PageMap(common);
}

PageDescription registerPageMap("Map", createPage, 0, {"LAT", "LON", "HDT", "COG", "SOG"}, true);
