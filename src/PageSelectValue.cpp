// One big value, chosen on the display itself from everything the Signal K server knows
// (SkBrowser). Soft key 1 WERT opens the menu: the paths as a tree, "navigation" > ...
// In the menu: Links short = next line, Links long = open/take, Rechts = one level back.
// Every page of this type in the page list keeps its own value (Preferences "selval").
#include <Arduino.h>
#include <Preferences.h>
#include <math.h>
#include <vector>
#include "Pagedata.h"
#include "OBP60Extensions.h"
#include "SkBrowser.h"
#include "SelectValue.h"

static bool open_ = false;
bool SelectValue::menuOpen() { return open_; }

class PageSelectValue : public Page {
    struct Item {
        String label;     // text of the line
        String prefix;    // group: its paths start with this; "" = a value
        int index = -1;   // value: index in the SkBrowser list
        int n = 0;        // group: number of values
    };
    struct Level { String prefix; int sel; };
    static const int ROWS = 9;

    int pageNo = 0;
    String path;                // chosen value, "" = none
    std::vector<Item> items;
    std::vector<Level> levels;  // way from the top to the shown level
    String prefix;
    int sel = 0, top = 0;
    uint32_t builtFor = 0;

    // --- text ---------------------------------------------------------------------
    static String disp(const String &utf8) { // UTF-8 for the display fonts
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
    static int width(const String &s) {
        int16_t x, y;
        uint16_t w, h;
        getdisplay().getTextBounds(s, 0, 100, &x, &y, &w, &h);
        return x + w;
    }
    // shortens at the front: the end of a path tells more
    static String fitEnd(String s, int w) {
        if (width(s) <= w) return s;
        while (s.length() > 1 && width("..." + s) > w) s.remove(0, 1);
        return "..." + s;
    }
    static String fit(String s, int w) {
        if (width(s) <= w) return s;
        while (s.length() > 1 && width(s + "...") > w) s.remove(s.length() - 1);
        return s + "...";
    }

    // --- units --------------------------------------------------------------------
    String setting(const String &key) const { return commonData->config->getString(key); }

    static String number(double v, int decimals = -1) {
        double a = fabs(v);
        if (decimals < 0) decimals = a >= 1000 ? 0 : a >= 10 ? 1 : 2;
        String s = String(v, (unsigned int)decimals);
        if (s.toDouble() == 0 && s.startsWith("-")) s.remove(0, 1);
        return s;
    }

    // value in the units of the settings; the server sends SI units
    void format(const SkBrowser::Value &v, String &text, String &unit) const {
        unit = "";
        if (v.type == SkBrowser::EMPTY) { text = "---"; return; }
        if (v.type == SkBrowser::TEXT) { text = disp(v.text); return; }
        String p = v.path, u = v.unit;
        double x = v.number;
        if (v.type == SkBrowser::BOOL || u == "bool") { text = x != 0 ? "EIN" : "AUS"; return; }
        if (u == "m/s") {
            String f = setting(p.indexOf("wind") >= 0 ? commonData->config->windspeedFormat : commonData->config->speedFormat);
            if (f == "km/h") { x *= 3.6; unit = f; }
            else if (f == "m/s") unit = f;
            else { x *= 3.6 / 1.852; unit = "kn"; }
            text = number(x, fabs(x) >= 100 ? 0 : 1);
        } else if (u == "rad") {
            unit = "\x90";
            text = number(x * RAD_TO_DEG, 0);
        } else if (u == "rad/s") {
            unit = "\x90/min";
            text = number(x * RAD_TO_DEG * 60, 1);
        } else if (u == "deg") {
            unit = "\x90";
            text = number(x, v.path[0] == 'n' ? 5 : 1); // position: about 1 m
        } else if (u == "K") {
            String f = setting(commonData->config->tempFormat);
            if (f == "F") { x = (x - 273.15) * 1.8 + 32; unit = "\x90" "F"; }
            else if (f == "K") unit = "K";
            else { x -= 273.15; unit = "\x90" "C"; }
            text = number(x, 1);
        } else if (u == "Pa") {
            bool air = p.startsWith("environment.");
            unit = air ? "hPa" : "bar";
            text = air ? number(x / 100, 0) : number(x / 100000, 2);
        } else if (u == "ratio") {
            unit = "%";
            text = number(x * 100, 1);
        } else if (u == "Hz" && p.startsWith("propulsion.")) {
            unit = "rpm";
            text = number(x * 60, 0);
        } else if (u == "m3") {
            unit = "L";
            text = number(x * 1000);
        } else if (u == "m3/s") {
            unit = "L/h";
            text = number(x * 3600000.0, 1);
        } else if (u == "C") {
            unit = "Ah";
            text = number(x / 3600, 1);
        } else if (u == "J") {
            unit = "kWh";
            text = number(x / 3600000.0, 2);
        } else if (u == "s" && fabs(x) >= 7200) {
            unit = "h";
            text = number(x / 3600, 1);
        } else if (u == "s" && fabs(x) >= 120) {
            unit = "min";
            text = number(x / 60, 1);
        } else if (u == "m" && (p.indexOf("depth") >= 0 || fabs(x) < 1000)) {
            bool ft = setting(commonData->config->lengthFormat) == "ft";
            unit = ft ? "ft" : "m";
            text = number(ft ? x / 0.3048 : x, 1);
        } else if (u == "m") {
            String f = setting(commonData->config->distanceFormat);
            if (f == "km" || f == "m") { x /= 1000; unit = "km"; }
            else { x /= 1852; unit = "nm"; }
            text = number(x);
        } else {
            unit = disp(u);
            text = number(x);
        }
    }

    // --- menu ---------------------------------------------------------------------
    static bool isSep(char c) { return c == '.' || c == '#'; }

    // lines of the level: direct values and groups; a group with a single value becomes that
    // value, and steps that all paths of a group share are taken at once ("batteries.house")
    void build() {
        items.clear();
        builtFor = SkBrowser::listVersion();
        int n = SkBrowser::count();
        size_t skip = prefix.length() ? prefix.length() + 1 : 0;
        SkBrowser::Value v;
        std::vector<String> common; // per item: what its paths have in common, up to a separator
        for (int i = 0; i < n; i++) {
            if (!SkBrowser::entry(i, v)) break;
            String p = v.path;
            if (skip && (!p.startsWith(prefix) || p.length() <= skip || !isSep(p[prefix.length()]))) continue;
            size_t e = skip;
            while (e < p.length() && !isSep(p[e])) e++;
            Item it;
            if (e == p.length()) { // a value of this level
                it.label = p.substring(skip);
                it.index = i;
                it.n = 1;
                items.push_back(it);
                common.push_back(p);
                continue;
            }
            String group = p.substring(0, e);
            int found = -1;
            for (int k = (int)items.size() - 1; k >= 0; k--) {
                if (items[k].prefix == group) { found = k; break; }
            }
            if (found < 0) {
                it.prefix = group;
                it.index = i;
                it.n = 1;
                items.push_back(it);
                common.push_back(p);
                continue;
            }
            items[found].n++;
            // shorten the common part to the last separator both have at the same place
            const String &c = common[found];
            size_t last = e;
            for (size_t k = 0; k < c.length() && k < p.length() && c[k] == p[k]; k++) {
                if (isSep(p[k])) last = k;
            }
            common[found] = p.substring(0, last < e ? e : last) + "."; // keeps a separator at the end
        }
        for (size_t k = 0; k < items.size(); k++) {
            Item &it = items[k];
            if (it.prefix.length() == 0) continue;
            if (it.n == 1) {
                it.prefix = "";
                it.label = common[k].substring(skip);
            } else {
                it.prefix = common[k].substring(0, common[k].length() - 1);
                it.label = it.prefix.substring(skip);
                it.index = -1;
            }
        }
        if (sel >= (int)items.size()) sel = items.empty() ? 0 : items.size() - 1;
    }

    void openMenu() {
        open_ = true;
        SkBrowser::wantList();
        build();
        keys();
    }
    void closeMenu() {
        open_ = false;
        keys();
    }
    void back() {
        if (levels.empty()) {
            closeMenu();
            return;
        }
        prefix = levels.back().prefix;
        sel = levels.back().sel;
        levels.pop_back();
        top = 0;
        build();
    }
    void take() {
        if (sel < 0 || sel >= (int)items.size()) return;
        const Item it = items[sel];
        if (it.prefix.length()) {
            levels.push_back({prefix, sel});
            prefix = it.prefix;
            sel = top = 0;
            build();
            return;
        }
        SkBrowser::Value v;
        if (!SkBrowser::entry(it.index, v)) return;
        path = v.path;
        Preferences p;
        if (p.begin("selval", false)) {
            p.putString(("p" + String(pageNo)).c_str(), path);
            p.end();
        }
        closeMenu();
    }

    void keys() {
        // open menu: no soft keys, the buttons act on the list directly (see drawButtons)
        for (int i = 0; i < 6; i++) commonData->keydata[i].label = "";
        if (!open_) commonData->keydata[0].label = "WERT";
    }

    // what the two buttons do in the menu, in place of the soft keys of the footer
    void drawButtons() {
        uint16_t fg = commonData->fgcolor;
        getdisplay().fillRect(0, 279, 400, 21, commonData->bgcolor);
        getdisplay().drawFastHLine(0, 280, 400, fg);
#ifdef HW_OBP40
        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        getdisplay().setTextColor(fg);
        drawTextCenter(200, 290, levels.empty() ? "Rad: bl\xC4ttern   dr\xDC" "cken: w\xC4hlen   EXIT: Ende"
                                                : "Rad: bl\xC4ttern   dr\xDC" "cken: w\xC4hlen   EXIT: zur\xDC" "ck");
        return;
#endif
        getdisplay().drawFastVLine(116, 280, 20, fg);
        getdisplay().drawFastVLine(270, 280, 20, fg);
        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        getdisplay().setTextColor(fg);
        drawTextCenter(58, 290, "Links: weiter");
        drawTextCenter(193, 290, "Links lang: w\xC4hlen");
        drawTextCenter(335, 290, levels.empty() ? "Rechts: Ende" : "Rechts: zur\xDC" "ck");
    }

    void drawMenu() {
        uint16_t fg = commonData->fgcolor, bg = commonData->bgcolor;
        if (builtFor != SkBrowser::listVersion()) build(); // the new list has arrived
        getdisplay().setTextColor(fg);
        getdisplay().setFont(&Ubuntu_Bold10pt8b);
        String place = items.empty() ? String() : String(sel + 1) + "/" + String((int)items.size());
        int pw = width(place);
        drawTextRalign(392, 38, place);
        getdisplay().setCursor(8, 38);
        getdisplay().print(fitEnd(prefix.length() ? prefix : String("Signal K"), 376 - pw));
        getdisplay().drawFastHLine(0, 44, 400, fg);

        String st = SkBrowser::listStatus();
        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        if (items.empty()) {
            getdisplay().setFont(&Ubuntu_Bold10pt8b);
            drawTextCenter(200, 140, st.length() ? st : String("Keine Werte"));
            getdisplay().setFont(&Ubuntu_Bold8pt8b);
        }
        if (sel < top) top = sel;
        if (sel >= top + ROWS) top = sel - ROWS + 1;
        for (int r = 0; r < ROWS && top + r < (int)items.size(); r++) {
            const Item &it = items[top + r];
            int16_t y = 48 + r * 23;
            bool on = top + r == sel;
            if (on) getdisplay().fillRect(4, y, 384, 22, fg);
            getdisplay().setTextColor(on ? bg : fg);
            String right;
            if (it.prefix.length()) {
                right = String(it.n) + " >";
            } else {
                SkBrowser::Value v;
                String t, u;
                if (SkBrowser::entry(it.index, v)) format(v, t, u);
                right = fit(t, 150) + (u.length() ? " " + u : "");
            }
            int rw = width(right);
            drawTextRalign(382, y + 16, right);
            getdisplay().setCursor(10, y + 16);
            getdisplay().print(fitEnd(it.label, 360 - rw));
        }
        getdisplay().setTextColor(fg);
        if ((int)items.size() > ROWS) { // scroll bar
            int h = ROWS * 23, n = items.size();
            getdisplay().drawRect(392, 48, 6, h, fg);
            getdisplay().fillRect(392, 48 + h * top / n, 6, max(6, h * ROWS / n), fg);
        }
        if (st.length() && !items.empty()) drawTextCenter(200, 268, st);
        drawButtons();
    }

    void drawValue() {
        uint16_t fg = commonData->fgcolor;
        getdisplay().setTextColor(fg);
        if (path.length() == 0) {
            getdisplay().setFont(&Ubuntu_Bold16pt8b);
            drawTextCenter(200, 110, "Kein Wert gew\xC4hlt");
            getdisplay().setFont(&Ubuntu_Bold10pt8b);
#ifdef HW_OBP40
            drawTextCenter(200, 160, "MENU: WERT markieren");
            drawTextCenter(200, 185, "Rad dr\xDC" "cken: Liste \xD6" "ffnen");
#else
            drawTextCenter(200, 160, "Links kurz: WERT markieren");
            drawTextCenter(200, 185, "Links lang: Liste \xD6" "ffnen");
#endif
            return;
        }
        SkBrowser::want(path);
        SkBrowser::Value v;
        unsigned long unchanged = 0;
        bool demo = false;
        String status, text = "---", unit;
        bool ok = SkBrowser::current(v, unchanged, demo, status);
        if (ok) format(v, text, unit);

        // name: the last part of the path, the rest above it
        int cut = max(path.lastIndexOf('.'), path.lastIndexOf('#'));
        String name = path.substring(cut + 1), group = cut > 0 ? path.substring(0, cut) : String();
        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        getdisplay().setCursor(12, 42);
        getdisplay().print(fitEnd(group, 376));
        getdisplay().setFont(&Ubuntu_Bold20pt8b);
        int uw = unit.length() ? width(unit) + 14 : 0;
        if (uw) drawTextRalign(386, 92, unit);
        const GFXfont *nameFonts[] = {&Ubuntu_Bold20pt8b, &Ubuntu_Bold16pt8b, &Ubuntu_Bold12pt8b, &Ubuntu_Bold10pt8b};
        for (int i = 0; i < 4; i++) {
            getdisplay().setFont(nameFonts[i]);
            if (width(name) <= 374 - uw) break;
        }
        getdisplay().setCursor(12, 92);
        getdisplay().print(fitEnd(name, 374 - uw));

        // as large as it fits: numbers in seven segments, texts in the normal font
        bool digits = !ok || v.type == SkBrowser::EMPTY || (v.type == SkBrowser::NUMBER && String(v.unit) != "bool");
        const GFXfont *big[] = {&DSEG7Classic_BoldItalic60pt7b, &DSEG7Classic_BoldItalic42pt7b, &DSEG7Classic_BoldItalic30pt7b, &DSEG7Classic_BoldItalic20pt7b};
        const GFXfont *txt[] = {&Ubuntu_Bold32pt8b, &Ubuntu_Bold20pt8b, &Ubuntu_Bold16pt8b, &Ubuntu_Bold12pt8b};
        for (int i = 0; i < 4; i++) {
            getdisplay().setFont(digits ? big[i] : txt[i]);
            if (width(text) <= 370) break;
        }
        int16_t x, y;
        uint16_t w, h;
        getdisplay().getTextBounds(text, 0, 200, &x, &y, &w, &h);
        // right aligned like the other value pages, vertically centred in 105 .. 245
        getdisplay().setCursor(386 - w - x, 200 + (175 - (y + (int)h / 2)));
        getdisplay().print(text);

        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        String info;
        if (!ok) info = status;
        else if (demo) info = "Demowert";
        else if (v.type == SkBrowser::EMPTY) info = "Server hat gerade keinen Wert";
        else if (unchanged > 15000) {
            unsigned long s = unchanged / 1000;
            info = "Seit " + (s < 120 ? String(s) + " s" : String(s / 60) + " min") + " kein neuer Wert vom Server";
        }
        getdisplay().setCursor(12, 268);
        getdisplay().print(info);
    }

public:
    PageSelectValue(CommonData &common) { commonData = &common; }

    void setupKeys() override {
        Page::setupKeys();
        keys();
    }

    void displayNew(PageData &pageData) override {
        open_ = false;
        pageNo = pageData.pageNumber;
        Preferences p;
        if (path.length() == 0 && p.begin("selval", true)) {
            String key = "p" + String(pageNo);
            if (p.isKey(key.c_str())) path = p.getString(key.c_str());
            p.end();
        }
        keys();
    }

    void leavePage(PageData &) override { open_ = false; }

    int handleKey(int key) override {
        if (key == 11) {
            commonData->keylock = !commonData->keylock;
            return 0;
        }
        if (!open_) {
            if (key != 1) return key;
            openMenu();
            return 0;
        }
        int n = items.size();
        switch (key) {
        case SelectValue::KEY_OK: take(); break;
        case SelectValue::KEY_DOWN: if (n) sel = (sel + 1) % n; break;
        case SelectValue::KEY_UP: if (n) sel = (sel + n - 1) % n; break;
        case SelectValue::KEY_BACK: back(); break;
        case SelectValue::KEY_CLOSE: closeMenu(); break;
        default: return key;
        }
        return 0;
    }

    int displayPage(PageData &) override {
        if (open_) drawMenu();
        else drawValue();
        return PAGE_UPDATE;
    }
};

static Page *createPage(CommonData &common) { return new PageSelectValue(common); }

PageDescription registerPageSelectValue("SelectValue", createPage, 0, true);
