// System page of the RLCD / Signal K firmware (replaces the OBP60 system page,
// which is tied to the OBP60 hardware). Opened with a long press on BOOT.
#include "Pagedata.h"
#include "OBP60Extensions.h"
#include "PageManager.h"
#include "Board.h"

class PageSystemSK : public Page {
    void line(int16_t y, const char *label, const String &text) {
        getdisplay().setCursor(8, y);
        getdisplay().print(label);
        getdisplay().setCursor(96, y);
        getdisplay().print(text);
    }

public:
    PageSystemSK(CommonData &common) { commonData = &common; }

    void setupKeys() override {
        for (int i = 0; i < 6; i++) commonData->keydata[i].label = "";
        commonData->keydata[0].label = "EXIT";
    }

    int displayPage(PageData &pageData) override {
        (void)pageData;
        GwApi::Status &st = commonData->status;
        getdisplay().setTextColor(commonData->fgcolor);
        getdisplay().setFont(&Ubuntu_Bold12pt8b);
        getdisplay().setCursor(8, 48);
        getdisplay().print("System");
        getdisplay().setFont(&Ubuntu_Bold8pt8b);
        drawTextRalign(392, 48, String(BOARD_NAME " Signal K  v") + FW_VERSION);
        getdisplay().drawLine(8, 56, 392, 56, commonData->fgcolor);

        int16_t y = 76;
        const int16_t dy = 19;
        line(y, "Name", st.systemName + "  (http://" + st.systemName + ".local)");
        y += dy;
        if (st.wifiClientConnected) {
            line(y, "WiFi", st.wifiClientSSID + "  " + String(systemInfo.rssi) + " dBm");
            y += dy;
            line(y, "IP", st.wifiClientIp);
        } else if (st.wifiClientOn) {
            line(y, "WiFi", st.wifiClientSSID + "  (not connected)");
            y += dy;
            line(y, "IP", "-");
        } else {
            line(y, "WiFi", "not configured");
            y += dy;
            line(y, "IP", "-");
        }
        y += dy;
        if (st.wifiApOn) {
            line(y, "Setup AP", st.systemName + "  /  " + st.wifiApPass);
            y += dy;
            line(y, "AP IP", "http://" + st.wifiApIp);
        } else {
            line(y, "Setup AP", "off");
            y += dy;
            line(y, "AP IP", "-");
        }
        y += dy;
        line(y, "Signal K", st.skServer.length() ? st.skServer : String("searching (mDNS)"));
        y += dy;
        line(y, "State", systemInfo.skState + "  (" + String(st.skRx) + " msg)");
        y += dy;
        String board;
        if (!isnan(systemInfo.boardTemp)) {
            board = String(systemInfo.boardTemp, 1) + " C  " + String(systemInfo.boardHum, 0) + " %  ";
        }
        board += systemInfo.boardBattery > 2.5 ? String(systemInfo.boardBattery, 2) + " V" : String("no battery");
        line(y, "Board", board);
        y += dy;
        unsigned long up = millis() / 1000;
        char buf[48];
        snprintf(buf, sizeof(buf), "%lu:%02lu:%02lu   heap %u kB", up / 3600, (up / 60) % 60, up % 60,
                 (unsigned)(systemInfo.freeHeap / 1024));
        line(y, "Uptime", buf);

        getdisplay().drawLine(8, 238, 392, 238, commonData->fgcolor);
        getdisplay().setCursor(8, 254);
#ifdef HW_OBP40
        getdisplay().print("Rad: Seite bl\xC4ttern  MENU lang: Systemseite");
        getdisplay().setCursor(8, 272);
        getdisplay().print("MENU: Men\xDC" "punkt  Rad dr\xDC" "cken: ausl\xD6" "sen");
#else
        getdisplay().print("Rechts: n\xC4" "chste Seite  lang: Systemseite");
        getdisplay().setCursor(8, 272);
        getdisplay().print("Links: Men\xDC" "punkt  lang: ausl\xD6" "sen");
#endif
        return PAGE_UPDATE;
    }
};

static Page *createPage(CommonData &common) {
    return new PageSystemSK(common);
}

PageDescription registerPageSystemSK(
    "System",
    createPage,
    0,
    true
);
