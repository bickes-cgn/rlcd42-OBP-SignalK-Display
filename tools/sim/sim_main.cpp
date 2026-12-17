// Desktop simulator: renders all pages with Signal K test data to PNM images.
// usage: sim <outdir> [config.json]
#include <Arduino.h>
#include <fstream>
#include <sstream>
#include <string>
#include "PageManager.h"

static unsigned long fakeMillis = 0;
unsigned long millis() { return fakeMillis; }
unsigned long micros() { return fakeMillis * 1000UL; }
void delay(unsigned long ms) { fakeMillis += ms; }
void yield() {}

static void savePbm(const std::string &file, const uint8_t *frame, int w, int h) {
    std::ofstream out(file, std::ios::binary);
    out << "P4\n" << w << " " << h << "\n";
    // PBM: 1 = black, our frame: 1 = white
    for (int i = 0; i < w * h / 8; i++) out.put((char)~frame[i]);
}

static std::string readFile(const char *name) {
    std::ifstream in(name);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

static String delta(double t) {
    // a boat sailing close hauled in the German Bight
    char buf[4000];
    int sec = (int)t % 60;
    double w = sin(t / 20.0);
    snprintf(buf, sizeof(buf),
        "{\"context\":\"vessels.urn:mrn:imo:mmsi:211000000\",\"updates\":[{\"timestamp\":\"2026-07-14T10:16:%02d.000Z\",\"values\":["
        "{\"path\":\"navigation.speedOverGround\",\"value\":%.3f},"
        "{\"path\":\"navigation.courseOverGroundTrue\",\"value\":%.4f},"
        "{\"path\":\"navigation.speedThroughWater\",\"value\":%.3f},"
        "{\"path\":\"navigation.headingTrue\",\"value\":%.4f},"
        "{\"path\":\"navigation.headingMagnetic\",\"value\":%.4f},"
        "{\"path\":\"navigation.magneticVariation\",\"value\":0.0611},"
        "{\"path\":\"navigation.rateOfTurn\",\"value\":0.012},"
        "{\"path\":\"environment.wind.angleApparent\",\"value\":%.4f},"
        "{\"path\":\"environment.wind.speedApparent\",\"value\":%.3f},"
        "{\"path\":\"environment.depth.belowTransducer\",\"value\":%.2f},"
        "{\"path\":\"environment.depth.belowSurface\",\"value\":%.2f},"
        "{\"path\":\"environment.water.temperature\",\"value\":291.65},"
        "{\"path\":\"navigation.log\",\"value\":8523400},"
        "{\"path\":\"navigation.position\",\"value\":{\"longitude\":7.9031,\"latitude\":53.7123}},"
        "{\"path\":\"navigation.gnss.horizontalDilution\",\"value\":0.9},"
        "{\"path\":\"navigation.gnss.satellites\",\"value\":11},"
        "{\"path\":\"navigation.datetime\",\"value\":\"2026-07-14T10:16:%02d.000Z\"},"
        "{\"path\":\"steering.rudderAngle\",\"value\":%.4f},"
        "{\"path\":\"navigation.course.calcValues.distance\",\"value\":7630},"
        "{\"path\":\"navigation.course.calcValues.bearingTrue\",\"value\":1.32},"
        "{\"path\":\"navigation.course.calcValues.crossTrackError\",\"value\":%.1f},"
        "{\"path\":\"environment.current\",\"value\":{\"setTrue\":2.1,\"drift\":0.62}},"
        "{\"path\":\"navigation.attitude\",\"value\":{\"roll\":%.4f,\"pitch\":0.035,\"yaw\":0}},"
        "{\"path\":\"environment.outside.temperature\",\"value\":294.35},"
        "{\"path\":\"environment.outside.pressure\",\"value\":%.0f},"
        "{\"path\":\"environment.outside.relativeHumidity\",\"value\":0.63},"
        "{\"path\":\"propulsion.main.revolutions\",\"value\":36.7},"
        "{\"path\":\"electrical.batteries.house.voltage\",\"value\":%.2f},"
        "{\"path\":\"electrical.batteries.house.current\",\"value\":-4.3},"
        "{\"path\":\"electrical.solar.1.voltage\",\"value\":18.4},"
        "{\"path\":\"electrical.solar.1.current\",\"value\":3.1},"
        "{\"path\":\"electrical.alternators.1.voltage\",\"value\":14.2},"
        "{\"path\":\"electrical.alternators.1.current\",\"value\":22.0},"
        "{\"path\":\"tanks.fuel.0.currentLevel\",\"value\":0.62},"
        "{\"path\":\"tanks.freshWater.0.currentLevel\",\"value\":0.41},"
        "{\"path\":\"navigation.gnss.satellitesInView\",\"value\":{\"count\":4,\"satellites\":["
        "{\"id\":5,\"elevation\":0.9,\"azimuth\":1.1,\"SNR\":38},{\"id\":12,\"elevation\":0.4,\"azimuth\":3.9,\"SNR\":31},"
        "{\"id\":21,\"elevation\":1.2,\"azimuth\":5.2,\"SNR\":44},{\"id\":30,\"elevation\":0.2,\"azimuth\":2.4,\"SNR\":22}]}}"
        "]}]}",
        sec, 3.1 + 0.3 * w, 1.25 + 0.05 * w, 2.95 + 0.3 * w, 1.21 + 0.05 * w, 1.15 + 0.05 * w,
        0.61 + 0.08 * w, 7.4 + 1.5 * w, 6.4 + 2 * w, 6.9 + 2 * w, sec, 0.07 * w, 35.0 * w, 0.21 + 0.05 * w,
        101450 + 40 * w, 13.12 + 0.05 * w);
    return String(buf);
}

int main(int argc, char **argv) {
    std::string outdir = argc > 1 ? argv[1] : "out";
    AppConfig cfg;
    if (argc > 2) {
        String err;
        if (!cfg.fromJson(String(readFile(argv[2]).c_str()), err)) {
            printf("config error: %s\n", err.c_str());
            return 1;
        }
    }
    // config must survive a save/load cycle
    {
        AppConfig copy;
        String err;
        if (!copy.fromJson(cfg.toJson(), err) || copy.toJson() != cfg.toJson()) {
            printf("config round trip failed: %s\n", err.c_str());
            return 1;
        }
    }
    PageManager pm(cfg);
    std::string current;
    getdisplay().setFlush([&](const uint8_t *frame, uint16_t w, uint16_t h) { savePbm(current, frame, w, h); });
    pm.status.systemName = cfg.hostname;
    pm.status.wifiClientOn = true;
    pm.status.wifiClientConnected = true;
    pm.status.wifiClientSSID = "Alauna";
    pm.status.wifiClientIp = "10.10.10.57";
    pm.status.wifiApPass = cfg.apPass;
    pm.status.skConnected = true;
    pm.status.skServer = "10.10.10.1:3000";
    systemInfo.skState = "connected";
    systemInfo.boardTemp = 21.4;
    systemInfo.boardHum = 55;
    systemInfo.rssi = -58;
    systemInfo.freeHeap = 250000;
    pm.begin();
    printf("subscribe: %s\n", pm.store.subscribeMessage(cfg.skPeriod).c_str());

    current = outdir + "/warmup.pbm";
    // let every page collect history: 10 minutes of data, each page visited
    double t = 0;
    int warmup = getenv("SIM_SECONDS") ? atoi(getenv("SIM_SECONDS")) : 600;
    for (int round = 0; round < warmup; round++) {
        String d = delta(t);
        if (!pm.store.handleMessage(d.c_str(), d.length())) { printf("delta not parsed\n"); return 1; }
        fakeMillis += 1000;
        t += 1;
        if (round % 5 == 0) pm.gotoPage(pm.pageIndex() + 1);
        pm.loop();
    }
    for (int i = 0; i < pm.pageCount(); i++) {
        pm.gotoPage(i);
        for (int k = 0; k < 2; k++) {
            String d = delta(t);
            pm.store.handleMessage(d.c_str(), d.length());
            fakeMillis += 1000;
            t += 1;
            char name[200];
            snprintf(name, sizeof(name), "%s/page%02d_%s.pbm", outdir.c_str(), i + 1, cfg.pages[i].type.c_str());
            current = name;
            pm.loop();
        }
    }
    // navigation with the two buttons
    auto shot = [&](const char *name) {
        current = outdir + "/" + name + ".pbm";
        fakeMillis += 100;
        pm.loop();
        current = outdir + "/scratch.pbm"; // later draws must not overwrite the shot
    };
    // new scheme: KEY = pages (one direction), BOOT = menu items, BOOT long = press
    auto items = [&]() {   // number of menu items of the current page
        int n = 0;
        pm.button(BTN_BOOT_SHORT);
        while (pm.softkeyMode() && n < 7) { n++; pm.button(BTN_BOOT_SHORT); }
        return n;
    };
    int withKeys = -1;
    for (int i = 0; i < pm.pageCount() && withKeys < 0; i++) {
        pm.gotoPage(i);
        fakeMillis += 100;
        pm.loop();
        if (items() >= 2) withKeys = i;
    }
    printf("first page with 2+ menu items: %d (%s)\n", withKeys + 1, withKeys >= 0 ? cfg.pages[withKeys].type.c_str() : "-");
    pm.button(BTN_BOOT_SHORT);
    shot("nav1_menu_first");
    pm.button(BTN_BOOT_SHORT);
    shot("nav2_menu_second");
    int keyBefore = pm.softkeyMode();
    pm.button(BTN_BOOT_LONG);
    shot("nav3_menu_pressed");
    printf("after BOOT long: page %d, menu still selected: %d\n", pm.pageIndex() + 1, pm.softkeyMode());
    for (int i = 0; i < 7 && pm.softkeyMode(); i++) pm.button(BTN_BOOT_SHORT);
    printf("selection cleared after the last item: %d\n", !pm.softkeyMode());
    int before = pm.pageIndex();
    pm.button(BTN_BOOT_LONG);
    printf("BOOT long without selection keeps page: %d\n", pm.pageIndex() == before);
    pm.button(BTN_KEY_SHORT);
    printf("KEY short: page %d -> %d\n", before + 1, pm.pageIndex() + 1);
    pm.gotoPage(pm.pageCount() - 1);
    pm.button(BTN_KEY_SHORT);
    printf("KEY short on the last page wraps to page %d\n", pm.pageIndex() + 1);
    pm.button(BTN_BOOT_SHORT);
    fakeMillis += 11000;
    pm.loop();
    printf("selection gone after 10 s: %d\n", !pm.softkeyMode());
    (void)keyBefore;
    pm.button(BTN_KEY_LONG);
    shot("nav4_system");
    pm.button(BTN_KEY_SHORT);
    shot("nav5_back_from_system");
    // values lost: everything must fall back to "---"
    fakeMillis += 60000;
    pm.gotoPage(0);
    current = outdir + "/nav6_timeout.pbm";
    pm.loop();
    {
        JsonDocument doc;
        pm.fillState(doc);
        String out;
        serializeJson(doc, out);
        printf("state: %s\n", out.substring(0, 300).c_str());
    }
    printf("meta: %s\n", pm.metaJson().substring(0, 200).c_str());
    return 0;
}
