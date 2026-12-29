// Page handling: the part of the OBP60 main task that builds the pages from the
// configuration, feeds them with data and draws them - plus the navigation
// with the two buttons of the RLCD board.
#pragma once
#include <Arduino.h>
#include <vector>
#include <ArduinoJson.h>
#include "AppConfig.h"
#include "SkValues.h"
#include "Pagedata.h"
#include "OBP60Extensions.h"
#include "OBPDataOperations.h"

enum ButtonEvent { BTN_KEY_SHORT, BTN_KEY_LONG, BTN_BOOT_SHORT, BTN_BOOT_LONG, BTN_PREV, BTN_BACK };

// tones of the buttons [Hz]
#define TONE_KEY 1200   // key tones: lower and softer than the anchor alarm (2600/1900 Hz)
#define TONE_PRESS 1600
#define TONE_ERROR 600
#define KEY_TONE_MS 50 // 15 ms were too short to be heard

// Board state shown on the system page (filled by the hardware code)
struct SystemInfo {
    float boardBattery = 0;     // V of the 18650 cell, 0 = none
    float boardTemp = NAN;      // SHTC3 on the board
    float boardHum = NAN;
    int rssi = 0;
    uint32_t freeHeap = 0;
    String skState = "-";       // text describing the Signal K connection
};
extern SystemInfo systemInfo;

class PageManager : public GwApi {
public:
    PageManager(AppConfig &cfg) : cfg(cfg) {}
    void begin();                 // build everything from the configuration
    void loop();                  // call often: draws when a refresh is due
    void button(ButtonEvent ev);
    void gotoPage(int index);
    void showSystemPage(bool on);
    bool position(double &lat, double &lon) const;
    void fluidTitle(int pageNumber); // tank content instead of "Fluid" on the Fluid page // GPS position from Signal K, false if unknown
    void redraw() { forceDraw = true; } // draw at the next loop() (state changed from outside)
    void holdStartScreen() { startHold = true; } // keep the start screen until a key (or an anchor alarm)
    bool startScreenShown() const { return startHold; }
    bool systemPageShown() const { return systemPage; }
    int pageIndex() const { return pageNumber; }
    int pageCount() const { return pages.size(); }
    bool softkeyMode() const { return menuActive; }
    String metaJson() const;      // page types for the web editor
    void fillState(JsonDocument &doc); // page, soft keys and current values for the web interface
    String sendSoftkey(int key);  // key 1..6 from the web interface

    SkStore store;
    GwApi::Status status;         // maintained by the network code
    CommonData commonData;

    // GwApi
    GwConfigHandler *getConfig() override { return &config; }
    GwLog *getLogger() override { return &logger; }
    void getBoatDataValues(int, BoatValue **) override {}
    void getStatus(Status &s) override { s = status; }
    GwBoatData *getBoatData() override { return &store.boatData; }

private:
    AppConfig &cfg;
    GwLog logger;
    GwConfigHandler config;
    BoatValueList boatValues;
    HstryBuffers *hstry = nullptr;
    WindUtils *trueWind = nullptr;
    std::vector<PageStruct> pages;
    Page *sysPage = nullptr;
    PageData sysParams;
    GwApi::BoatValue *date = nullptr, *time = nullptr, *lat = nullptr, *lon = nullptr, *hdop = nullptr;
    GwApi::BoatValue *aws = nullptr, *maxAws = nullptr, *tws = nullptr, *maxTws = nullptr;
    static const int MAX_KEY = 5;  // key 6: maximum wind on the wind pages
    // values of the power and environment pages (the OBP60 reads them from I2C sensors)
    struct SensorValue { double value = 0; bool valid = false; };
    SensorValue sBatV, sBatA, sSolV, sSolA, sGenV, sGenA, sAirT, sAirP, sAirH, sRot;
    static const int AVG = 300;
    float histV[AVG], histA[AVG];
    int histCount = 0, histPos = 0;
    unsigned long lastSensor = 0;

    bool startHold = false;
    bool demoSats = false, isDemoSky = false; // demo satellites for SkyView
    unsigned long demoTill = 0;
    int pageNumber = 0;
    int lastPage = -1;
    bool systemPage = false;
    bool systemPageNew = false;
    bool forceDraw = true;
    bool keypressed = false;
    unsigned long lastDraw = 0;
    // soft key selection with two buttons
    bool keyBeep = true;
    bool menuActive = false;
    int menuKey = -1;
    unsigned long menuTouched = 0;
    unsigned long lastKeyTime = 0;    // last key press, for hiding the key labels

    bool selectable(int key) const;
    int nextSelectable(int from) const;
    void activatePage();
    void handleKeyCode(int code);
    bool isWindPage() const;
    void addPageKeys();          // keys the firmware adds to OBP60 pages (MAX on the wind pages)
    void resetMaxWind();
    void updateSensors(unsigned long now);
    void draw();
};
