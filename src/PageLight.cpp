// Light page: switches and dims the display light (LED filament at GPIO17, see Light.h).
// Soft keys: ON/OFF, "-" darker, "+" brighter (switches on when off).
#include "Pagedata.h"
#include "OBP60Extensions.h"
#include "Light.h"

class PageLight : public Page {
public:
    PageLight(CommonData &common) { commonData = &common; }

    void setupKeys() override {
        Page::setupKeys();
        // KEY changes the page, so the places of the page arrows are free
        commonData->keydata[0].label = Light::on() ? "OFF" : "ON";
        commonData->keydata[1].label = "-";
        commonData->keydata[2].label = "+";
        commonData->keydata[3].label = "";
    }

    int handleKey(int key) override {
        switch (key) {
        case 1: Light::toggle(); break;
        case 2: Light::step(-1); break;
        case 3: Light::step(+1); break;
        case 11: commonData->keylock = !commonData->keylock; break;
        default: return key;
        }
        commonData->keydata[0].label = Light::on() ? "OFF" : "ON";
        return 0;
    }

    int displayPage(PageData &pageData) override {
        (void)pageData;
        uint16_t fg = commonData->fgcolor, bg = commonData->bgcolor;
        // the state may also be changed in the web interface
        commonData->keydata[0].label = Light::on() ? "OFF" : "ON";
        getdisplay().setTextColor(fg);

        getdisplay().setFont(&Ubuntu_Bold12pt8b);
        getdisplay().setCursor(10, 52);
        getdisplay().print("Display light");

        getdisplay().setFont(&Ubuntu_Bold32pt8b);
        drawTextCenter(200, 118, Light::on() ? "ON" : "OFF");

        // brightness: one segment per step, filled up to the current level
        const int16_t x0 = 30, y0 = 160, w = 340, h = 50, gap = 6;
        const int n = Light::LEVELS;
        int16_t segW = (w - gap * (n - 1)) / n;
        for (int i = 0; i < n; i++) {
            int16_t x = x0 + i * (segW + gap);
            int16_t sh = h * (i + 3) / (n + 2);     // rising staircase
            int16_t y = y0 + h - sh;
            if (i < Light::level()) {
                if (Light::on()) getdisplay().fillRect(x, y, segW, sh, fg);
                else {
                    // off: remembered brightness as hatched segments
                    getdisplay().drawRect(x, y, segW, sh, fg);
                    for (int16_t yy = y + 3; yy < y + sh - 1; yy += 4) getdisplay().drawFastHLine(x + 2, yy, segW - 4, fg);
                }
            } else {
                getdisplay().drawRect(x, y, segW, sh, fg);
                getdisplay().fillRect(x + 1, y + 1, segW - 2, sh - 2, bg);
            }
        }

        getdisplay().setFont(&Ubuntu_Bold12pt8b);
        drawTextCenter(200, 240, String("Brightness ") + String(Light::level() * 100 / Light::LEVELS) + " %");
        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        drawTextCenter(200, 266, "Links: Men\xDC" "punkt, lang: ausl\xD6" "sen");
        return PAGE_UPDATE;
    }
};

static Page *createPage(CommonData &common) {
    return new PageLight(common);
}

PageDescription registerPageLight(
    "Light",
    createPage,
    0,
    true
);
