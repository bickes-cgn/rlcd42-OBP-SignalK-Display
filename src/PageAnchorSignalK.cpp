// Page AnchorSignalK: shows the anchor of the Signal K plugin "Anchor Alarm"
// (navigation.anchor.position / maxRadius / currentRadius) and sounds when the
// boat is outside maxRadius (see Anchor.h). The anchor is set in the plugin's app.
#include "Pagedata.h"
#include "OBP60Extensions.h"
#include "Anchor.h"
#include "AnchorDraw.h"

class PageAnchorSignalK : public Page {
public:
    PageAnchorSignalK(CommonData &common) { commonData = &common; }

    void setupKeys() override {
        Page::setupKeys();
        for (int i = 0; i < 4; i++) commonData->keydata[i].label = "";
    }

    int displayPage(PageData &pageData) override {
        // values: AnchorLat, AnchorLon, AnchorRadius, AnchorDist, LAT, LON, HDT, DBT, AWS (fixed)
        GwApi::BoatValue *hdt = pageData.values[6], *dbt = pageData.values[7], *aws = pageData.values[8];
        const Anchor::Watch &w = Anchor::signalk();
        AnchorDraw::plot(*commonData, w, hdt);
        String note;
        if (Anchor::sounding()) note = "Any key: silence";
        else if (!w.set) note = "set it in the SK app";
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
