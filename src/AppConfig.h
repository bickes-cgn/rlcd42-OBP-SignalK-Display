// Configuration model of the firmware. It is stored as one JSON document
// (/config.json on LittleFS) and edited through the web interface.
#pragma once
#include "Board.h"
#include <Arduino.h>
#include <vector>
#include <map>

#define FW_VERSION "0.18.0" // see CHANGELOG.md; every version gets the git tag vX.Y.Z
#define MAX_PAGES 30      // pages the device will show
#define MAX_PAGE_VALUES 6 // user selectable values of one page

// One displayable value: short name -> Signal K path
struct ValueCfg {
    String name;     // short name shown on the pages, e.g. "SOG"
    String path;     // Signal K path. "a|b" = alternatives, "path#member" = member of an object value
                     // ("navigation.position#latitude"), "#date"/"#time" split an ISO timestamp
    String format;   // OBP60 formatter name, e.g. "formatKnots" (decides unit handling)
    double scale = 1.0; // factor applied to the Signal K value (e.g. 100 for ratio -> percent)
};

struct PageCfg {
    String type;                         // page type, e.g. "OneValue"
    std::vector<String> values;          // value names for the free slots of the page
    std::map<String, String> options;    // page specific options, e.g. "fluid" for the Fluid page
};

class AppConfig {
public:
    // network
    String wifiSsid;
    String wifiPass;
    String apPass = "rlcd4242";
    String hostname = DEFAULT_HOSTNAME;
    // Signal K server
    String skHost;          // empty: find the server with mDNS
    int skPort = 3000;
    String skToken;         // only needed if the server does not allow read access without login
    int skPeriod = 1000;    // update period requested from the server [ms]
    int valueTimeout = 10;  // seconds without update until a value is shown as "---"

    std::map<String, String> settings;  // display and unit settings (OBP60 names)
    std::map<String, String> sensors;   // values of the power/environment pages -> Signal K path
    std::vector<ValueCfg> values;
    std::vector<PageCfg> pages;

    AppConfig() { setDefaults(); }
    void setDefaults();
    bool fromJson(const String &json, String &error);
    String toJson(bool pretty = false) const;
    const ValueCfg *findValue(const String &name) const;
    String setting(const String &key) const {
        auto it = settings.find(key);
        return it == settings.end() ? String() : it->second;
    }
};
