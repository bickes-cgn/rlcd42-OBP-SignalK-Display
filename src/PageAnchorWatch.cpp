// Page AnchorWatch: the device itself watches the anchor (see Anchor.h).
// Soft keys: DROP / RAISE, "R -" and "R +" for the alarm radius.
#include "Pagedata.h"
#include "OBP60Extensions.h"
#include "Anchor.h"
#include "AnchorDraw.h"

class PageAnchorWatch : public Page {
    void labels() {
        commonData->keydata[0].label = Anchor::local().set ? "RAISE" : "DROP";
        commonData->keydata[1].label = "R -";
        commonData->keydata[2].label = "R +";
        commonData->keydata[3].label = "";
    }

public:
    PageAnchorWatch(CommonData &common) { commonData = &common; }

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
        // values: LAT, LON, HDT, DBT, AWS (fixed)
        GwApi::BoatValue *hdt = pageData.values[2], *dbt = pageData.values[3], *aws = pageData.values[4];
        labels(); // the anchor may also be set in the web interface
        const Anchor::Watch &w = Anchor::local();
        AnchorDraw::plot(*commonData, w, hdt);
        String note;
        if (Anchor::sounding()) note = "Any key: silence";
        else if (!w.set) note = Anchor::boat().valid ? "DROP sets the anchor" : "waiting for GPS";
        AnchorDraw::panel(*commonData, "Anchor watch", w, dbt, aws, note);
        return PAGE_UPDATE;
    }
};

static Page *createPage(CommonData &common) {
    return new PageAnchorWatch(common);
}

PageDescription registerPageAnchorWatch(
    "AnchorWatch",
    createPage,
    0,
    {"LAT", "LON", "HDT", "DBT", "AWS"},
    true
);
