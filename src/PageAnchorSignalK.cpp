// Page AnchorSignalK: shows the anchor of the Signal K plugin "Anchor Alarm"
// (navigation.anchor.position / maxRadius / currentRadius) and sounds when the
// boat is outside maxRadius (see Anchor.h).
// Soft keys DROP / RAISE, "R -", "R +" send the commands to the plugin; the page
// shows the answer of the server for some seconds.
#include "Pagedata.h"
#include "OBP60Extensions.h"
#include "Anchor.h"
#include "AnchorDraw.h"

class PageAnchorSignalK : public Page {
    void labels() {
        commonData->keydata[0].label = Anchor::signalk().set ? "RAISE" : "DROP";
        commonData->keydata[1].label = "R -";
        commonData->keydata[2].label = "R +";
        commonData->keydata[3].label = "";
    }

public:
    PageAnchorSignalK(CommonData &common) { commonData = &common; }

    void setupKeys() override {
        Page::setupKeys();
        labels();
    }

    int handleKey(int key) override {
        switch (key) {
        case 1:
            if (Anchor::signalk().set) Anchor::skRaise();
            else Anchor::skDrop();
            break;
        case 2: Anchor::skStepRadius(-1); break;
        case 3: Anchor::skStepRadius(+1); break;
        case 11: commonData->keylock = !commonData->keylock; break;
        default: return key;
        }
        return 0;
    }

    int displayPage(PageData &pageData) override {
        // values: AnchorLat, AnchorLon, AnchorRadius, AnchorDist, LAT, LON, HDT, DBT, AWS (fixed)
        GwApi::BoatValue *hdt = pageData.values[6], *dbt = pageData.values[7], *aws = pageData.values[8];
        labels(); // the anchor is also set by the plugin's app
        Anchor::Watch w = Anchor::signalk();
        if (!w.set) w.radius = Anchor::skRadius(); // radius DROP will send
        AnchorDraw::plot(*commonData, w, hdt);
        String note;
        if (Anchor::sounding()) note = "Any key: silence";
        else if (Anchor::skStatus().length()) note = "Server: " + Anchor::skStatus();
        else if (!w.set) note = "DROP or the SK app";
        else if (isnan(w.radius)) note = "no radius from SK";
        AnchorDraw::panel(*commonData, "Anchor (Signal K)", w, dbt, aws, note);
        return PAGE_UPDATE;
    }
};

static Page *createPage(CommonData &common) {
    return new PageAnchorSignalK(common);
}

PageDescription registerPageAnchorSignalK(
    "AnchorSignalK",
    createPage,
    0,
    {"AnchorLat", "AnchorLon", "AnchorRadius", "AnchorDist", "LAT", "LON", "HDT", "DBT", "AWS"},
    true
);
