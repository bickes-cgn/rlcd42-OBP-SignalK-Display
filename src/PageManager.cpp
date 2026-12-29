#include "PageManager.h"
#include <ArduinoJson.h>
#include "ValueHistory.h"
#include "SelectValue.h"
#include "Anchor.h"
#include "NoGoZone.h"
#include "Board.h"

SystemInfo systemInfo;

// --- BoatValueList (from obp60task.cpp) --------------------------------------
bool BoatValueList::addValueToList(GwApi::BoatValue *v) {
    for (int i = 0; i < numValues; i++) {
        if (allBoatValues[i] == v) return true;
    }
    if (numValues >= MAXVALUES) return false;
    allBoatValues[numValues] = v;
    numValues++;
    return true;
}

GwApi::BoatValue *BoatValueList::findValueOrCreate(String name) {
    for (int i = 0; i < numValues; i++) {
        if (allBoatValues[i]->getName() == name) return allBoatValues[i];
    }
    GwApi::BoatValue *rt = new GwApi::BoatValue(name);
    addValueToList(rt);
    return rt;
}

// --- page registry ------------------------------------------------------------
// Every page source file defines a PageDescription; list them here to make a
// page type available (same procedure as in the OBP60 firmware).
extern PageDescription registerPageOneValue, registerPageTwoValues, registerPageThreeValues,
    registerPageFourValues, registerPageFourValues2, registerPageSixValues, registerPageWind,
    registerPageWindPlot, registerPageWindRose, registerPageWindRoseFlex, registerPageVoltage,
    registerPageDST810, registerPageClock, registerPageCompass, registerPageCurrent, registerPageWhite,
    registerPageBME280, registerPageRudderPosition, registerPageKeelPosition, registerPageBattery,
    registerPageBattery2, registerPageRollPitch, registerPageSolar, registerPageGenerator,
    registerPageXTETrack, registerPageFluid, registerPageSkyView, registerPageAutopilot,
    registerPageWeather, registerPagePowerHistory, registerPageLight, registerPageAnchorWatch,
    registerPageAnchorSignalK, registerPageTides, registerPageForecast, registerPageMap, registerPageAnchorMap, registerPageSelectValue,
    registerPageSystemSK;

static std::vector<PageDescription *> &allPages() {
    static std::vector<PageDescription *> list = {
        &registerPageOneValue, &registerPageSelectValue, &registerPageTwoValues, &registerPageThreeValues, &registerPageFourValues,
        &registerPageFourValues2, &registerPageSixValues, &registerPageWind, &registerPageWindPlot,
        &registerPageWindRose, &registerPageWindRoseFlex, &registerPageCompass, &registerPageAutopilot,
        &registerPageXTETrack, &registerPageCurrent, &registerPageDST810, &registerPageRudderPosition,
        &registerPageKeelPosition, &registerPageRollPitch, &registerPageClock, &registerPageWeather,
        &registerPageBME280, &registerPageVoltage, &registerPageBattery, &registerPageBattery2,
        &registerPageSolar, &registerPageGenerator, &registerPagePowerHistory, &registerPageFluid, &registerPageSkyView,
        &registerPageAnchorWatch, &registerPageAnchorSignalK, &registerPageTides, &registerPageForecast, &registerPageMap, &registerPageAnchorMap,
#ifndef HW_OBP40
        &registerPageLight, // the OBP40 has no display light
#endif
        &registerPageWhite};
    return list;
}

static PageDescription *findPage(const String &name) {
    for (auto p : allPages()) {
        if (p->pageName == name) return p;
    }
    return nullptr;
}

String PageManager::metaJson() const {
    JsonDocument doc;
    JsonArray arr = doc["pages"].to<JsonArray>();
    for (auto p : allPages()) {
        JsonObject o = arr.add<JsonObject>();
        o["name"] = p->pageName;
        o["values"] = p->userParam;
        JsonArray fixed = o["fixed"].to<JsonArray>();
        for (auto &f : p->fixedParam) fixed.add(f);
    }
    doc["version"] = FW_VERSION;
    doc["maxPages"] = MAX_PAGES;
    String out;
    serializeJson(doc, out);
    return out;
}

// --- setup --------------------------------------------------------------------
void PageManager::begin() {
    logger.prefix = "obp: ";
    logger.logLevel = GwLog::ERROR;

    // settings in the form the OBP60 pages expect them
    for (const auto &kv : cfg.settings) config.setValue(kv.first, kv.second);
    config.setValue(config.systemName, cfg.hostname);
    config.setValue(config.apPassword, cfg.apPass);
    for (size_t i = 0; i < cfg.pages.size(); i++) {
        for (const auto &kv : cfg.pages[i].options) {
            config.setValue(String("page") + String(i + 1) + kv.first, kv.second);
        }
    }

    commonData.logger = &logger;
    commonData.config = &config;
    commonData.alarmList = nullptr;
    if (config.getString(config.displaycolor) == "Inverse") {
        commonData.fgcolor = GxEPD_WHITE;
        commonData.bgcolor = GxEPD_BLACK;
    } else {
        commonData.fgcolor = GxEPD_BLACK;
        commonData.bgcolor = GxEPD_WHITE;
    }
    commonData.backlight.mode = backlightMapping(config.getString(config.backlight));
    commonData.backlight.color = COLOR_BLACK;
    commonData.backlight.brightness = 0;
    commonData.backlight.on = false;
    commonData.powermode = config.getString(config.powerMode);
    initKeys(commonData);
    keyBeep = config.getBool("keyBeep", true);

    hstry = new HstryBuffers(1920, &boatValues, &logger); // 1920 values = 32 min history for the charts
    bool smoothCharts = config.getBool(config.smoothCharts, false);
    bool needSats = false;

    pages.clear();
    for (size_t i = 0; i < cfg.pages.size(); i++) {
        const PageCfg &pc = cfg.pages[i];
        PageDescription *description = findPage(pc.type);
        if (description == nullptr) {
            logger.logDebug(GwLog::ERROR, "page type %s not found", pc.type.c_str());
            continue;
        }
        PageStruct ps;
        ps.description = description;
        ps.page = description->creator(commonData);
        ps.parameters.pageName = pc.type;
        ps.parameters.pageNumber = i + 1;
        ps.parameters.api = this;
        // user defined values first ...
        for (int uid = 0; uid < description->userParam; uid++) {
            String name = uid < (int)pc.values.size() ? pc.values[uid] : String("");
            ps.parameters.values.push_back(boatValues.findValueOrCreate(name));
        }
        // ... then the values the page type always needs
        for (auto &fixed : description->fixedParam) {
            ps.parameters.values.push_back(boatValues.findValueOrCreate(fixed));
        }
        if (pc.type == "OneValue" || pc.type == "TwoValues" || pc.type == "WindPlot" || pc.type == "Weather") {
            for (auto pVal : ps.parameters.values) hstry->addBuffer(pVal->getName(), smoothCharts);
        }
        if (pc.type == "PowerHistory") {
            for (int uid = 0; uid < description->userParam; uid++) valueHistory.track(ps.parameters.values[uid], uid);
        }
        if (pc.type == "SkyView") needSats = true;
        ps.parameters.hstryBuffers = hstry;
        pages.push_back(ps);
    }

    if (pages.empty()) {
        // nothing usable configured: show at least one page
        PageStruct ps;
        ps.description = findPage("OneValue");
        ps.page = ps.description->creator(commonData);
        ps.parameters.pageName = "OneValue";
        ps.parameters.pageNumber = 1;
        ps.parameters.api = this;
        ps.parameters.values.push_back(boatValues.findValueOrCreate("SOG"));
        ps.parameters.hstryBuffers = hstry;
        hstry->addBuffer("SOG", smoothCharts);
        pages.push_back(ps);
    }

    // anchor watch in the background, as soon as one of the anchor pages is configured
    bool anchorLocal = false, anchorSk = false;
    for (auto &ps : pages) {
        if (ps.parameters.pageName == "AnchorWatch" || ps.parameters.pageName == "AnchorMap") anchorLocal = true;
        if (ps.parameters.pageName == "AnchorSignalK") anchorSk = true;
    }
    bool mapPage = false;
    for (auto &ps : pages) {
        if (ps.parameters.pageName == "Map") mapPage = true;
    }
    if (anchorLocal || anchorSk || mapPage) { // the map page uses the demo position of the anchor watch
        Anchor::Inputs in;
        in.lat = boatValues.findValueOrCreate("LAT");
        in.lon = boatValues.findValueOrCreate("LON");
        in.hdt = boatValues.findValueOrCreate("HDT");
        in.dbt = boatValues.findValueOrCreate("DBT");
        in.aws = boatValues.findValueOrCreate("AWS");
        if (anchorSk) {
            in.skLat = boatValues.findValueOrCreate("AnchorLat");
            in.skLon = boatValues.findValueOrCreate("AnchorLon");
            in.skRadius = boatValues.findValueOrCreate("AnchorRadius");
            in.skDist = boatValues.findValueOrCreate("AnchorDist");
        }
        Anchor::begin(in, anchorLocal, anchorSk, config.getBool(config.useSimuData, false));
    }

    // demo data for the PowerHistory page, with some hours of history already recorded
    if (config.getBool(config.useSimuData, false)) {
        valueHistory.startDemo(millis(), config.getString(config.batteryCapacity).toFloat());
    }

    sysPage = registerPageSystemSK.creator(commonData);
    sysParams.api = this;
    sysParams.pageName = "System";

    trueWind = new WindUtils(&boatValues, &logger);
    date = boatValues.findValueOrCreate("GPSD");
    time = boatValues.findValueOrCreate("GPST");
    lat = boatValues.findValueOrCreate("LAT");
    lon = boatValues.findValueOrCreate("LON");
    hdop = boatValues.findValueOrCreate("HDOP");
    aws = boatValues.findValueOrCreate("AWS");
    maxAws = boatValues.findValueOrCreate("MaxAws");
    maxAws->setFormat("formatKnots");
    tws = boatValues.findValueOrCreate("TWS");
    maxTws = boatValues.findValueOrCreate("MaxTws");
    maxTws->setFormat("formatKnots");
    commonData.time = time;
    commonData.date = date;

    // connect every boat value in use with its Signal K path
    store.clear();
    for (int i = 0; i < boatValues.numValues; i++) {
        GwApi::BoatValue *bv = boatValues.allBoatValues[i];
        const ValueCfg *def = cfg.findValue(bv->getName());
        if (def != nullptr) {
            store.bind(bv, *def);
        } else if (bv->getName().indexOf('.') > 0) {
            // a Signal K path used directly as value name
            ValueCfg direct;
            direct.name = bv->getName();
            direct.path = bv->getName();
            direct.format = "formatXdr:G:";
            store.bind(bv, direct);
        }
    }
    struct SensorBinding { const char *key; SensorValue *target; double scale; double offset; };
    const SensorBinding bindings[] = {
        {"batteryVoltage", &sBatV, 1, 0}, {"batteryCurrent", &sBatA, 1, 0},
        {"solarVoltage", &sSolV, 1, 0}, {"solarCurrent", &sSolA, 1, 0},
        {"generatorVoltage", &sGenV, 1, 0}, {"generatorCurrent", &sGenA, 1, 0},
        {"airTemperature", &sAirT, 1, -273.15},   // K -> deg C
        {"airPressure", &sAirP, 1, 0},            // Pa
        {"airHumidity", &sAirH, 100, 0},          // ratio -> %
        {"rotationAngle", &sRot, 1, 0},           // rad
    };
    for (const auto &b : bindings) {
        auto it = cfg.sensors.find(b.key);
        if (it == cfg.sensors.end() || it->second.length() == 0) continue;
        double scale = b.scale;
        // Signal K: negative current = discharging, the OBP60 pages expect the load as positive value
        if (String(b.key) == "batteryCurrent" && cfg.setting("batCurrentInvert") != "false") scale = -scale;
        store.bind(&b.target->value, &b.target->valid, it->second, scale, b.offset);
    }
    if (needSats) store.bindSatellites("navigation.gnss.satellitesInView");
    demoSats = needSats && config.getBool(config.useSimuData, false);

    // come back on the page that was shown last
    pageNumber = fram.read(FRAM_PAGE_NO);
    if (pageNumber >= (int)pages.size()) pageNumber = 0;
    lastPage = -1;
    forceDraw = true;
}

// --- data ---------------------------------------------------------------------
void PageManager::updateSensors(unsigned long now) {
    SensorData &d = commonData.data;
    d.batteryVoltage = sBatV.valid ? sBatV.value : 0;
    d.batteryCurrent = sBatA.valid ? sBatA.value : 0;
    d.batteryPower = d.batteryVoltage * d.batteryCurrent;
    d.solarVoltage = sSolV.valid ? sSolV.value : 0;
    d.solarCurrent = sSolA.valid ? sSolA.value : 0;
    d.solarPower = d.solarVoltage * d.solarCurrent;
    d.generatorVoltage = sGenV.valid ? sGenV.value : 0;
    d.generatorCurrent = sGenA.valid ? sGenA.value : 0;
    d.generatorPower = d.generatorVoltage * d.generatorCurrent;
    // without Signal K data the sensor of the board itself is used
    d.airTemperature = sAirT.valid ? sAirT.value : (isnan(systemInfo.boardTemp) ? 0 : systemInfo.boardTemp);
    d.airHumidity = sAirH.valid ? sAirH.value : (isnan(systemInfo.boardHum) ? 0 : systemInfo.boardHum);
    d.airPressure = sAirP.valid ? sAirP.value : 0;
    d.rotationAngle = sRot.valid ? sRot.value : 0;
    d.validRotAngle = sRot.valid;

    if (now - lastSensor >= 1000 || histCount == 0) {
        // sliding averages over 10, 60 and 300 seconds like the OBP60 sensor task
        lastSensor = now;
        histV[histPos] = d.batteryVoltage;
        histA[histPos] = d.batteryCurrent;
        histPos = (histPos + 1) % AVG;
        if (histCount < AVG) histCount++;
        auto avg = [this](const float *h, int n) {
            if (n > histCount) n = histCount;
            double sum = 0;
            for (int i = 1; i <= n; i++) sum += h[(histPos - i + AVG) % AVG];
            return n > 0 ? sum / n : 0.0;
        };
        d.batteryVoltage10 = avg(histV, 10);
        d.batteryVoltage60 = avg(histV, 60);
        d.batteryVoltage300 = avg(histV, 300);
        d.batteryCurrent10 = avg(histA, 10);
        d.batteryCurrent60 = avg(histA, 60);
        d.batteryCurrent300 = avg(histA, 300);
        d.batteryPower10 = d.batteryVoltage10 * d.batteryCurrent10;
        d.batteryPower60 = d.batteryVoltage60 * d.batteryCurrent60;
        d.batteryPower300 = d.batteryVoltage300 * d.batteryCurrent300;
    }

    // 18650 cell of the board for the header icon (0 = no cell fitted)
    if (systemInfo.boardBattery > 2.5) {
        double level = (systemInfo.boardBattery - 3.3) / (4.15 - 3.3) * 100.0;
        d.batteryLevelLiPo = level < 1 ? 1 : (level > 100 ? 100 : level);
    } else {
        d.batteryLevelLiPo = 0;
    }
    d.BatteryChargeStatus = 0;

    // clock: the system clock when it is set (internet time NTP, or the board RTC that keeps the
    // last network time, see BoardRtc), else navigation.datetime from Signal K, running on between
    // its time stamps. The system clock comes first because a server without GPS fix or RTC may
    // send a wrong date.
    bool ntp = ::time(nullptr) > 1700000000;
    double utc = ntp ? (double)::time(nullptr) : store.utcNow(now);
    if (utc > 0) {
        time_t t = (time_t)utc;
        gmtime_r(&t, &d.rtcTime);
        d.rtcValid = true;
        // header date/time: always this clock with NTP; without NTP the Signal K value (set by
        // store.apply) or, when it timed out, its running clock. Never the fixed demo time.
        if (ntp || !date->valid || !time->valid) {
            double days = floor(utc / 86400.0);
            date->value = days;
            time->value = utc - days * 86400.0;
            date->valid = time->valid = true;
        }
    } else {
        d.rtcValid = false;
    }
}

// --- drawing ------------------------------------------------------------------
// demo satellites for the page SkyView (setting "useSimuData"): a sky that turns slowly,
// SNR rises with the elevation; real satellites from Signal K replace them
static void fillDemoSatellites(std::vector<GwSatInfo> &sats, unsigned long now) {
    struct DemoSat { uint8_t prn; int16_t az, el; };
    static const DemoSat sky[] = {{2, 40, 72}, {5, 300, 55}, {7, 125, 38}, {9, 210, 64}, {13, 80, 18},
                                  {15, 165, 9}, {18, 255, 27}, {20, 345, 41}, {24, 15, 12}, {28, 190, 48},
                                  {30, 100, 58}};
    double t = now / 60000.0; // minutes
    sats.clear();
    for (size_t i = 0; i < sizeof(sky) / sizeof(sky[0]); i++) {
        GwSatInfo s;
        s.PRN = sky[i].prn;
        s.Azimut = (uint32_t)lround(fmod(sky[i].az + t * 0.5 + 360.0, 360.0));
        double el = sky[i].el + 6.0 * sin(t / 20.0 + i);
        s.Elevation = (uint32_t)lround(constrain(el, 3.0, 88.0));
        double snr = 14.0 + 0.4 * el + 3.0 * sin(t * 3.0 + i * 1.7);
        s.SNR = (uint32_t)lround(constrain(snr, 5.0, 52.0));
        s.validTill = now + 10000;
        sats.push_back(s);
    }
}

void PageManager::loop() {
    unsigned long now = millis();
    if (menuActive && now - menuTouched > 10000) {
        menuActive = false;
        forceDraw = true;
    }
    if (pages.empty()) return;
    Page *currentPage = pages[pageNumber].page;
    unsigned long pagetime = 1000;
    if (lastPage == pageNumber && !keypressed && !systemPage) pagetime = currentPage->refreshtime;
    if (!forceDraw && now - lastDraw < pagetime) return;
    lastDraw = now;
    forceDraw = false;
    keypressed = false;

    // refresh data
    store.apply(now, (unsigned long)cfg.valueTimeout * 1000UL);
    if (demoSats && (store.boatData.satList.sats.empty() || isDemoSky)) {
        // stays the demo sky until Signal K delivers its own list (that replaces it in apply())
        bool real = !store.boatData.satList.sats.empty() && store.boatData.satList.sats[0].validTill != demoTill;
        if (!real) {
            fillDemoSatellites(store.boatData.satList.sats, now);
            demoTill = store.boatData.satList.sats[0].validTill;
            isDemoSky = true;
        } else {
            isDemoSky = false;
        }
    }
    status.skRx = store.rxMessages;
    commonData.status = status;
    trueWind->handleWinds(config.getBool(config.calcTrueWnds, false));
    hstry->handleHstryBufs(config.getBool(config.useSimuData, false), commonData);
    updateSensors(now);
    valueHistory.sample(now);
    Anchor::loop(now);
    String jump = Anchor::takeJumpRequest();   // new anchor alarm: show its page
    if (jump.length()) {
        startHold = false;
        // the local watch is also shown by AnchorMap: that one when there is no AnchorWatch page
        for (int pass = 0; pass < 2; pass++) {
            String want = pass == 0 ? jump : (jump == "AnchorWatch" ? String("AnchorMap") : String());
            int found = -1;
            for (size_t i = 0; i < pages.size() && want.length(); i++) {
                if (pages[i].parameters.pageName == want) {
                    found = i;
                    break;
                }
            }
            if (found >= 0) {
                showSystemPage(false);
                gotoPage(found);
                break;
            }
        }
    }
    // maximum wind since the last reset (key MAX on the wind pages); WindUtils::setMaxWs()
    // is not used, its maximum cannot be reset. Here, after Anchor::loop(): its demo sets AWS
    for (int i = 0; i < 2; i++) {
        GwApi::BoatValue *v = i == 0 ? aws : tws, *m = i == 0 ? maxAws : maxTws;
        if (v->valid && (!m->valid || v->value > m->value)) {
            m->value = v->value;
            m->valid = true;
        }
    }
    commonData.data.actpage = pageNumber + 1;
    commonData.data.maxpage = pages.size();
    if (time->valid && date->valid && lat->valid && lon->valid) {
        float tz = config.getString(config.timeZone).toFloat();
        commonData.sundata = calcSunsetSunrise(time->value, date->value, lat->value, lon->value, tz);
    }
    if (startHold) return; // the start screen stays until a key is pressed
    draw();
}

void PageManager::draw() {
    getdisplay().fillScreen(commonData.bgcolor);
    getdisplay().setTextColor(commonData.fgcolor);
    for (int i = 0; i < 6; i++) commonData.keydata[i].selected = false;

    if (systemPage) {
        displayHeader(commonData, date, time, hdop);
        if (systemPageNew) {
            sysPage->setupKeys();
            sysPage->displayNew(sysParams);
            systemPageNew = false;
        }
        displayFooter(commonData);
        sysPage->displayPage(sysParams);
        displayNextPage();
        return;
    }

    PageStruct &ps = pages[pageNumber];
    bool header = ps.description && ps.description->header;
    // header and key labels hidden after "keyHide" seconds without a key, until the next one
    unsigned long hide = (unsigned long)cfg.setting("keyHide").toInt() * 1000UL;
    commonData.barsHidden = header && hide > 0 && millis() - lastKeyTime >= hide;
    commonData.quiet = commonData.barsHidden && millis() - lastKeyTime >= 2 * hide;
    if (header && !commonData.barsHidden) displayHeader(commonData, date, time, hdop);
    activatePage();
    addPageKeys();
    if (menuActive && menuKey >= 0) commonData.keydata[menuKey].selected = true;
    if (header && !commonData.barsHidden) displayFooter(commonData);
    int ret = ps.page->displayPage(ps.parameters);
    // dead zone on the wind pages, drawn over the unchanged OBP60 page
    if (isWindPage()) NoGoZone::draw(ps.parameters.pageName, cfg.setting("noGoAngle").toFloat(), commonData.fgcolor);
    if (ps.parameters.pageName == "Fluid") fluidTitle(ps.parameters.pageNumber);
    if (ret & PAGE_UPDATE) displayNextPage();
}

// Fluid page: the OBP60 page writes "Fluid" top left; the tank content (setting of the page,
// same index as its symbol) goes in its place, without changing the OBP60 code
void PageManager::fluidTitle(int pageNumber) {
    // display font: Latin-1 0xA0..0xFF at 0x80..0xDF, "\xB6" = Ö
    static const char *names[] = {"Diesel", "Wasser", "Grauwasser", "Lebendwasser", "\xB6l", "Schwarzwasser", "Benzin"};
    int type = config.getInt(String("page") + String(pageNumber) + "fluid", 0);
    if (type < 0 || type > 6) return;
    getdisplay().setFont(&Ubuntu_Bold12pt8b);
    int16_t x1, y1;
    uint16_t w, h;
    getdisplay().getTextBounds("Fluid", 20, 60, &x1, &y1, &w, &h);
    getdisplay().fillRect(x1 - 1, y1 - 1, w + 2, h + 2, commonData.bgcolor);
    getdisplay().setTextColor(commonData.fgcolor);
    getdisplay().setCursor(20, 60);
    getdisplay().print(names[type]);
}

// --- navigation ---------------------------------------------------------------
// page change: clean up the old page, set up keys and state of the new one
void PageManager::activatePage() {
    if (lastPage == pageNumber || pages.empty()) return;
    if (lastPage >= 0 && lastPage < (int)pages.size()) {
        pages[lastPage].page->leavePage(pages[lastPage].parameters);
    }
    fram.write(FRAM_PAGE_NO, pageNumber); // remember the page for the next start
    pages[pageNumber].page->setupKeys();
    pages[pageNumber].page->displayNew(pages[pageNumber].parameters);
    lastPage = pageNumber;
}

bool PageManager::selectable(int key) const {
    if (key < 0 || key > 5) return false;
    const String &label = commonData.keydata[key].label;
    return label.length() > 0 && label != "#LEFT" && label != "#RIGHT";
}

int PageManager::nextSelectable(int from) const {
    for (int i = 1; i <= 6; i++) {
        int key = (from + i + 6) % 6;
        if (selectable(key)) return key;
    }
    return -1;
}

void PageManager::gotoPage(int index) {
    if (pages.empty()) return;
    int n = pages.size();
    pageNumber = ((index % n) + n) % n;
    menuActive = false;
    systemPage = false;
    forceDraw = true;
    activatePage();
}

void PageManager::showSystemPage(bool on) {
    if (on == systemPage) return;
    systemPage = on;
    systemPageNew = on;
    menuActive = false;
    if (!on && !pages.empty()) pages[pageNumber].page->setupKeys(); // keys of the normal page again
    forceDraw = true;
}

// key codes as in the OBP60: 1..6 = soft keys, 9 = next page, 10 = previous page
void PageManager::handleKeyCode(int code) {
    if (pages.empty()) return;
    if (code == MAX_KEY + 1 && isWindPage()) {
        resetMaxWind();
        return;
    }
    int rest = pages[pageNumber].page->handleKey(code);
    if (rest == 9 || rest == 4) gotoPage(pageNumber + 1);
    if (rest == 10 || rest == 3) gotoPage(pageNumber - 1);
    addPageKeys(); // the page may have set up its keys again
}

// --- maximum wind on the wind pages ---------------------------------------------
// One maximum for all wind pages (apparent wind, the value every wind sensor gives),
// shown on the free key 6 of these pages; pressing that key sets it back.
bool PageManager::isWindPage() const {
    if (systemPage || pages.empty()) return false;
    const String &name = pages[pageNumber].parameters.pageName;
    return name == "Wind" || name == "WindPlot" || name == "WindRose" || name == "WindRoseFlex";
}

void PageManager::addPageKeys() {
    if (!isWindPage()) return;
    String label = "MAX --"; // key width: 7 characters already touch the separator
    // the shown text is in the wind unit of the settings (FormattedData::value stays in m/s)
    if (maxAws->valid) label = "MAX " + String((int)lround(formatValue(maxAws, commonData, true).svalue.toFloat()));
    commonData.keydata[MAX_KEY].label = label;
}

void PageManager::resetMaxWind() {
    maxAws->valid = false;
    maxAws->value = 0;
    maxTws->valid = false;
    maxTws->value = 0;
    forceDraw = true;
}

String PageManager::sendSoftkey(int key) {
    if (startHold) {
        startHold = false;
        forceDraw = true;
        return "start screen closed";
    }
    lastKeyTime = millis();
    if (key < 1 || key > 6 || systemPage) return "ignored";
    handleKeyCode(key);
    forceDraw = true;
    keypressed = true;
    return "ok";
}

// Two buttons, one job each:
//   KEY  short: next page (one direction, wraps around)
//   KEY  long : system page on/off
//   BOOT short: select the next menu item (soft key in the footer); after the
//               last one the selection is cleared
//   BOOT long : press the selected menu item
// The selection is cleared after 10 s without a button press.
void PageManager::button(ButtonEvent ev) {
    lastKeyTime = millis();
    if (startHold && !Anchor::sounding()) {
        // any key takes the start screen away and does nothing else
        startHold = false;
        forceDraw = true;
        keypressed = true;
        if (keyBeep) buzzer(TONE_KEY, KEY_TONE_MS);
        return;
    }
    if (Anchor::sounding()) {
        // first press while the anchor alarm sounds only silences it
        Anchor::acknowledge();
        forceDraw = true;
        keypressed = true;
        return;
    }
    forceDraw = true;
    keypressed = true;
    // open menu of the page SelectValue: the buttons move in its list, KEY does not change the page
    #ifdef HW_OBP40
    // the wheel moves in the list, Exit goes one level back
    int listKey = ev == BTN_PREV ? SelectValue::KEY_UP : ev == BTN_BOOT_LONG ? SelectValue::KEY_OK
                  : ev == BTN_BACK ? SelectValue::KEY_BACK : SelectValue::KEY_DOWN;
#else
    int listKey = ev == BTN_BOOT_SHORT ? SelectValue::KEY_DOWN : ev == BTN_BOOT_LONG ? SelectValue::KEY_OK : SelectValue::KEY_BACK;
#endif
    if (SelectValue::menuOpen() && !systemPage && ev != BTN_KEY_LONG) {
        if (keyBeep) buzzer(ev == BTN_BOOT_LONG ? TONE_PRESS : TONE_KEY, KEY_TONE_MS);
        menuActive = false;
        handleKeyCode(listKey);
        return;
    }
    if (keyBeep) {
        if (ev == BTN_BOOT_LONG && !(menuActive && selectable(menuKey)) && !systemPage) {
            buzzer(TONE_ERROR, 90);   // nothing selected to press
        } else {
            buzzer(ev == BTN_BOOT_LONG ? TONE_PRESS : TONE_KEY, KEY_TONE_MS);
        }
    }
    if (systemPage) {
        showSystemPage(false);
        return;
    }
    switch (ev) {
    case BTN_KEY_SHORT:
        menuActive = false;
        handleKeyCode(9);
        break;
    case BTN_PREV:
        menuActive = false;
        handleKeyCode(10);
        break;
    case BTN_BACK:
        menuActive = false;   // clear the selection
        break;
    case BTN_KEY_LONG:
        showSystemPage(true);
        break;
    case BTN_BOOT_SHORT: {
        int next = -1;
        for (int key = menuActive ? menuKey + 1 : 0; key < 6; key++) {
            if (selectable(key)) {
                next = key;
                break;
            }
        }
        menuActive = next >= 0;
        menuKey = next;
        menuTouched = millis();
        break;
    }
    case BTN_BOOT_LONG:
        if (menuActive && selectable(menuKey)) {
            int page = pageNumber;
            menuTouched = millis();
            handleKeyCode(menuKey + 1);
            if (page != pageNumber) {
                menuActive = false;
            } else if (!selectable(menuKey)) {
                // the page changed its keys: select the first one again
                menuKey = nextSelectable(-1);
                menuActive = menuKey >= 0;
            }
        }
        break;
    }
}

// --- web interface ------------------------------------------------------------
void PageManager::fillState(JsonDocument &doc) {
    doc["page"] = pageNumber;
    doc["startScreen"] = startHold;
    doc["system"] = systemPage;
    doc["pages"] = pages.size();
    doc["softkey"] = menuActive ? menuKey + 1 : 0;
    JsonArray keys = doc["keys"].to<JsonArray>();
    for (int i = 0; i < 6; i++) keys.add(commonData.keydata[i].label);
    JsonArray arr = doc["values"].to<JsonArray>();
    for (int i = 0; i < boatValues.numValues; i++) {
        GwApi::BoatValue *bv = boatValues.allBoatValues[i];
        if (bv->getName().length() == 0) continue;
        JsonObject o = arr.add<JsonObject>();
        o["name"] = bv->getName();
        o["valid"] = bv->valid;
        if (bv->valid) {
            FormattedData f = formatValue(bv, commonData, true);
            String sv = f.svalue;
            sv.replace("!", "");
            sv.replace("\x90", "\xC2\xB0"); // degree sign of the display font -> UTF-8
            sv.trim();
            o["text"] = sv;
            o["unit"] = f.unit;
        }
    }
}

bool PageManager::position(double &la, double &lo) const {
    if (!lat || !lon || !lat->valid || !lon->valid) return false;
    la = lat->value;
    lo = lon->value;
    return la != 0 || lo != 0;
}
