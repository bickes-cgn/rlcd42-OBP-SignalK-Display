// Compatibility layer: replaces the esp32-nmea2000 gateway API (GwApi) that the
// OBP60 pages were written against. Only the parts the pages really use exist
// here; boat values are filled from Signal K instead of NMEA2000/NMEA0183.
#pragma once
#include <Arduino.h>
#include <functional>
#include <vector>
#include <map>
#include <time.h>
#include <cstdarg>
#include <cstdio>
#include <cmath>
#include <string>
#include <memory>
#include <limits>
#include <algorithm>

#ifndef M_TWOPI
#define M_TWOPI 6.28318530717958647692
#endif

// ---------------------------------------------------------------- logging --
class GwLog {
public:
    static const int LOG = 1;
    static const int ERROR = 0;
    static const int DEBUG = 3;
    static const int TRACE = 2;
    int logLevel = LOG;
    String prefix;
    void logDebug(int level, const char *fmt, ...);
};
#define LOG_DEBUG(level, ...) do { if (logger) logger->logDebug(level, __VA_ARGS__); } while (0)

// ---------------------------------------------------------- configuration --
class GwConfigInterface {
    String value;
public:
    GwConfigInterface() {}
    GwConfigInterface(const String &v) : value(v) {}
    String asString() const { return value; }
    const char *asCString() const { return value.c_str(); }
    bool asBoolean() const { return value == "true" || value == "1" || value == "on"; }
    int asInt() const { return value.toInt(); }
    float asFloat() const { return value.toFloat(); }
};

// The gateway generates one String member per config key (the member holds the
// key name). The pages address settings through these members, so they are
// declared here by hand. Values live in a simple key/value map that is loaded
// from the "settings" object of /config.json.
class GwConfigHandler {
    std::map<String, String> values;
    mutable std::map<String, GwConfigInterface> items;
public:
#define CFGKEY(k) const String k = #k;
    CFGKEY(systemName) CFGKEY(apPassword) CFGKEY(timeZone) CFGKEY(lengthFormat) CFGKEY(distanceFormat)
    CFGKEY(speedFormat) CFGKEY(windspeedFormat) CFGKEY(tempFormat) CFGKEY(dateFormat) CFGKEY(valueprecision)
    CFGKEY(useSimuData) CFGKEY(holdvalues) CFGKEY(smallDecimals) CFGKEY(flashLED) CFGKEY(backlight)
    CFGKEY(batteryVoltage) CFGKEY(batteryType) CFGKEY(batteryCapacity) CFGKEY(solarPower) CFGKEY(genPower)
    CFGKEY(usePowSensor1) CFGKEY(usePowSensor2) CFGKEY(usePowSensor3) CFGKEY(useEnvSensor) CFGKEY(useRotSensor)
    CFGKEY(useGPS) CFGKEY(useRTC) CFGKEY(useSDCard) CFGKEY(homeLAT) CFGKEY(homeLON) CFGKEY(buzzerPower)
    CFGKEY(buzzerMode) CFGKEY(buzzerTime) CFGKEY(timeSource) CFGKEY(statusLine) CFGKEY(hdopAccuracy)
    CFGKEY(rollOffset) CFGKEY(rollLimit) CFGKEY(pitchOffset) CFGKEY(rotFunction) CFGKEY(powerMode)
    CFGKEY(cpuSpeed) CFGKEY(leeK) CFGKEY(leeKStd) CFGKEY(almSuspTime) CFGKEY(showvalues) CFGKEY(ownheading)
    CFGKEY(orientation) CFGKEY(grid) CFGKEY(zoomlevel) CFGKEY(maptype) CFGKEY(mapsource) CFGKEY(ipAddress)
    CFGKEY(localPort) CFGKEY(trackStep) CFGKEY(refreshDistance) CFGKEY(imageFormat) CFGKEY(display)
    CFGKEY(displaycolor) CFGKEY(calcTrueWnds) CFGKEY(smoothCharts) CFGKEY(blBrightness) CFGKEY(blColor)
    CFGKEY(mod1Out1) CFGKEY(mod1Out2) CFGKEY(mod1Out3) CFGKEY(mod1Out4) CFGKEY(mod1Out5)
#undef CFGKEY

    void setValue(const String &name, const String &v) { values[name] = v; items.erase(name); }
    bool hasValue(const String &name) const { return values.find(name) != values.end(); }
    const std::map<String, String> &all() const { return values; }
    String getString(const String &name, const String &dflt = "") const {
        auto it = values.find(name);
        return it == values.end() ? dflt : it->second;
    }
    const char *getCString(const String &name, const char *dflt = "") const {
        auto it = values.find(name);
        return it == values.end() ? dflt : it->second.c_str();
    }
    bool getBool(const String &name, bool dflt = false) const {
        auto it = values.find(name);
        if (it == values.end()) return dflt;
        return it->second == "true" || it->second == "1" || it->second == "on";
    }
    int getInt(const String &name, int dflt = 0) const {
        auto it = values.find(name);
        return it == values.end() ? dflt : it->second.toInt();
    }
    GwConfigInterface *getConfigItem(const String &name, bool dummy = false) const {
        (void)dummy;
        auto it = items.find(name);
        if (it == items.end()) it = items.emplace(name, GwConfigInterface(getString(name))).first;
        return &it->second;
    }
};

// ------------------------------------------------------------ satellites --
class GwSatInfo {
public:
    unsigned char PRN = 0;
    uint32_t Elevation = 0; // degrees
    uint32_t Azimut = 0;    // degrees
    uint32_t SNR = 0;       // dB
    unsigned long validTill = 0;
};
class GwSatInfoList {
public:
    std::vector<GwSatInfo> sats;
    int getNumSats() const { return sats.size(); }
    GwSatInfo *getAt(int idx) {
        if (idx >= 0 && idx < (int)sats.size()) return &sats.at(idx);
        return NULL;
    }
};
class GwBoatData {
public:
    GwSatInfoList satList;
    GwSatInfoList *SatInfo = &satList;
};

// -------------------------------------------------------------------- api --
class GwApi {
public:
    class BoatValue {
        const String name;
        String format;
        bool formatSet = false;
    public:
        double value = 0;
        bool valid = false;
        int source = -1;
        bool changed = false;
        BoatValue() {}
        BoatValue(const String &n) : name(n) {}
        void setFormat(const String &format) {
            if (formatSet) return;
            this->format = format;
            formatSet = true;
        }
        const String &getName() const { return name; }
        const String &getFormat() const { return format; }
    };
    class Status {
    public:
        bool wifiApOn = false;
        bool wifiClientOn = false;
        bool wifiClientConnected = false;
        String wifiApIp;
        String systemName;
        String wifiApPass;
        String wifiClientIp;
        String wifiClientSSID;
        // Signal K link (replaces the bus counters of the gateway)
        bool skConnected = false;
        String skServer;
        unsigned long skRx = 0;
    };
    virtual GwConfigHandler *getConfig() = 0;
    virtual GwLog *getLogger() = 0;
    virtual void getBoatDataValues(int numValues, BoatValue **list) = 0;
    virtual void getStatus(Status &status) = 0;
    virtual GwBoatData *getBoatData() = 0;
    virtual ~GwApi() {}
};

// --------------------------------------------- bits of the NMEA0183 library --
typedef struct tm tmElements_t;
class tNMEA0183Msg {
public:
    static time_t daysToTime_t(unsigned long val) { return (time_t)val * 24 * 3600; }
    static void breakTime(time_t tv, tmElements_t &parts) { gmtime_r(&tv, &parts); }
};
