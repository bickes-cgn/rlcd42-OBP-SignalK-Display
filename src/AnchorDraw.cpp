#include "AnchorDraw.h"
#include <math.h>
#include "OBP60Extensions.h"
#include "Graphics.h"

namespace AnchorDraw {

static const int16_t CX = 132, CY = 150, R = 118; // plot circle

// small anchor symbol, centre at x/y
static void anchorSymbol(int16_t x, int16_t y, uint16_t fg) {
    getdisplay().drawCircle(x, y - 8, 2, fg);
    getdisplay().drawFastVLine(x, y - 6, 15, fg);
    getdisplay().drawFastVLine(x + 1, y - 6, 15, fg);
    getdisplay().drawFastHLine(x - 5, y - 3, 12, fg);
    // flukes: lower arc
    for (int a = 20; a <= 160; a += 4) {
        double r = a * DEG_TO_RAD;
        getdisplay().fillRect(x + (int16_t)lround(8 * cos(r)), y + 1 + (int16_t)lround(7 * sin(r)), 2, 2, fg);
    }
}

// GPS position as 54°23.430'N / 10°11.340'E ("\x90" is the degree sign of the display font)
static String degMin(double v, char pos, char neg) {
    char hemi = v < 0 ? neg : pos;
    v = fabs(v);
    int deg = (int)v;
    double min = (v - deg) * 60.0;
    if (min >= 59.9995) {
        deg++;
        min = 0;
    }
    char buf[24];
    snprintf(buf, sizeof(buf), "%d\x90%06.3f'%c", deg, min, hemi);
    return String(buf);
}

// text with a background box so the dotted frame does not run through it
static void label(int16_t x, int16_t y, const String &text, bool right, uint16_t fg, uint16_t bg) {
    int16_t x1, y1;
    uint16_t tw, th;
    getdisplay().getTextBounds(text, 0, 0, &x1, &y1, &tw, &th);
    int16_t left = right ? x - tw - x1 : x;
    getdisplay().fillRect(left + x1 - 2, y + y1 - 2, tw + 4, th + 4, bg);
    getdisplay().setCursor(left, y);
    getdisplay().print(text);
}

static double niceView(double need) {
    static const double steps[] = {20, 30, 40, 50, 60, 80, 100, 120, 150, 200, 250, 300, 400, 500, 600, 800, 1000};
    for (double s : steps) {
        if (s >= need) return s;
    }
    return need;
}

void plot(CommonData &cd, const Anchor::Watch &w, GwApi::BoatValue *hdt) {
    uint16_t fg = cd.fgcolor, bg = cd.bgcolor;
    Anchor::Fix boat = Anchor::boat();

    // outer frame (dotted) and north mark
    for (int a = 0; a < 360; a += 3) {
        double r = a * DEG_TO_RAD;
        getdisplay().drawPixel(CX + (int16_t)lround(R * sin(r)), CY - (int16_t)lround(R * cos(r)), fg);
    }
    getdisplay().setFont(&Ubuntu_Bold8pt8b);
    getdisplay().setTextColor(fg);
    getdisplay().fillRect(CX - 7, CY - R - 8, 15, 15, bg);
    drawTextCenter(CX, CY - R, "N");

    // centre of the plot: anchor, or the boat without anchor
    double lat0, lon0;
    if (w.set) {
        lat0 = w.lat;
        lon0 = w.lon;
    } else if (boat.valid) {
        lat0 = boat.lat;
        lon0 = boat.lon;
    } else {
        drawTextCenter(CX, CY, "no position");
        return;
    }

    double need = 20;
    if (w.set && !isnan(w.radius)) need = fmax(need, w.radius * 1.15);
    if (w.set && !isnan(w.dist)) need = fmax(need, w.dist * 1.1);
    double view = niceView(need);
    double ppm = R / view;
    double coslat = cos(lat0 * DEG_TO_RAD);
    auto px = [&](double lat, double lon, int16_t &x, int16_t &y) {
        double dn = (lat - lat0) * DEG_TO_RAD * 6371000.0;
        double de = (lon - lon0) * DEG_TO_RAD * 6371000.0 * coslat;
        x = CX + (int16_t)lround(de * ppm);
        y = CY - (int16_t)lround(dn * ppm);
        double dx = x - CX, dy = y - CY;
        return dx * dx + dy * dy <= (double)(R - 2) * (R - 2);
    };

    // alarm radius
    if (w.set && !isnan(w.radius)) {
        int16_t rr = (int16_t)lround(w.radius * ppm);
        getdisplay().drawCircle(CX, CY, rr, fg);
        getdisplay().drawCircle(CX, CY, rr - 1, fg);
    }

    // track
    int n = Anchor::trackCount();
    for (int i = 0; i < n; i++) {
        Anchor::Fix f = Anchor::trackPoint(i);
        int16_t x, y;
        if (f.valid && px(f.lat, f.lon, x, y)) getdisplay().drawPixel(x, y, fg);
    }

    // anchor and dashed line to the boat
    int16_t bx = CX, by = CY;
    bool boatVisible = boat.valid && px(boat.lat, boat.lon, bx, by);
    if (w.set) {
        if (boatVisible) {
            int steps = (int)(hypot(bx - CX, by - CY) / 3);
            for (int s = 3; s < steps - 3; s += 2) {
                getdisplay().drawPixel(CX + (bx - CX) * s / steps, CY + (by - CY) * s / steps, fg);
            }
        }
        getdisplay().fillCircle(CX, CY, 11, bg);
        anchorSymbol(CX, CY, fg);
    }

    // boat: arrow along the heading, a circle without heading
    if (boatVisible) getdisplay().fillCircle(bx, by, 10, bg); // keep the boat free of track points
    if (boatVisible) {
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

    // scale: radius of the outer circle
    getdisplay().setFont(&Ubuntu_Bold8pt8b);
    getdisplay().setCursor(4, 274);
    getdisplay().print(String("view ") + String((int)view) + " m");
    if (!w.set) drawTextCenter(CX, CY + 40, "no anchor");

    // GPS position of the boat: top left, latitude above longitude
    if (boat.valid) {
        label(2, 38, degMin(boat.lat, 'N', 'S'), false, fg, bg);
        label(2, 54, degMin(boat.lon, 'E', 'W'), false, fg, bg);
    } else {
        label(2, 38, "no GPS", false, fg, bg);
    }
}

static void row(int16_t y, const char *label, const String &value) {
    getdisplay().setFont(&Ubuntu_Bold8pt8b);
    getdisplay().setCursor(262, y);
    getdisplay().print(label);
    drawTextRalign(396, y, value);
}

static String meters(double m) {
    if (isnan(m)) return "---";
    return String((int)lround(m)) + " m";
}

void panel(CommonData &cd, const char *title, const Anchor::Watch &w, GwApi::BoatValue *dbt,
           GwApi::BoatValue *aws, const String &note) {
    uint16_t fg = cd.fgcolor, bg = cd.bgcolor;
    getdisplay().setTextColor(fg);
    getdisplay().setFont(&Ubuntu_Bold8pt8b);
    getdisplay().setCursor(262, 38);
    getdisplay().print(title);

    // state, inverted while alarming
    bool alarm = w.state == Anchor::ALARM || w.state == Anchor::NO_GPS;
    if (alarm) getdisplay().fillRect(260, 44, 138, 30, fg);
    getdisplay().setTextColor(alarm ? bg : fg);
    getdisplay().setFont(&Ubuntu_Bold12pt8b);
    drawTextCenter(329, 59, Anchor::stateName(w.state));
    getdisplay().setTextColor(fg);

    getdisplay().setFont(&Ubuntu_Bold8pt8b);
    getdisplay().setCursor(262, 96);
    getdisplay().print("Distance");
    getdisplay().setFont(&Ubuntu_Bold20pt8b);
    drawTextRalign(396, 130, meters(w.dist));

    row(154, "Radius", meters(w.radius));
    row(172, "Max", w.set ? meters(w.maxDist) : String("---"));
    String brg = "---";
    if (!isnan(w.bearing)) {
        int deg = (int)lround(fmod(w.bearing * RAD_TO_DEG + 180.0, 360.0)) % 360;
        char b[8];
        snprintf(b, sizeof(b), "%03d\x90", deg); // degree sign of the display font
        brg = b;
    }
    row(190, "To anchor", brg);
    auto value = [&](GwApi::BoatValue *bv) -> String {
        if (bv == nullptr || !bv->valid) return String("---");
        FormattedData f = formatValue(bv, cd, true);
        String s = f.svalue;
        s.replace("!", "");
        s.trim();
        return s + " " + f.unit;
    };
    row(214, "Depth", value(dbt));
    row(232, "Wind", value(aws));
    if (note.length()) {
        // cut off what does not fit into the column
        String text = note;
        int16_t x1, y1;
        uint16_t tw, th;
        getdisplay().getTextBounds(text, 0, 0, &x1, &y1, &tw, &th);
        while (tw > 136 && text.length() > 1) {
            text.remove(text.length() - 1);
            getdisplay().getTextBounds(text, 0, 0, &x1, &y1, &tw, &th);
        }
        getdisplay().setCursor(262, 262);
        getdisplay().print(text);
    }
}

} // namespace AnchorDraw
