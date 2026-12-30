#include "AppConfig.h"
#include <ArduinoJson.h>

struct DefaultValue { const char *name; const char *path; const char *format; double scale; };

// Default mapping of the OBP60 value names to Signal K paths. Signal K uses SI
// units throughout (rad, m/s, m, K, Pa), which is exactly what the OBP60
// formatter expects, so most values need no conversion at all.
static const DefaultValue defaultValues[] = {
    {"SOG", "navigation.speedOverGround", "formatKnots", 1},
    {"COG", "navigation.courseOverGroundTrue", "formatCourse", 1},
    {"STW", "navigation.speedThroughWater", "formatKnots", 1},
    {"HDT", "navigation.headingTrue", "formatCourse", 1},
    {"HDM", "navigation.headingMagnetic", "formatCourse", 1},
    {"VAR", "navigation.magneticVariation", "formatWind", 1},
    {"DEV", "navigation.magneticDeviation", "formatWind", 1},
    {"ROT", "navigation.rateOfTurn", "formatRot", 1},
    {"AWA", "environment.wind.angleApparent", "formatWind", 1},
    {"AWS", "environment.wind.speedApparent", "formatKnots", 1},
    {"TWA", "environment.wind.angleTrueWater|environment.wind.angleTrueGround", "formatWind", 1},
    {"TWS", "environment.wind.speedTrue|environment.wind.speedOverGround", "formatKnots", 1},
    {"TWD", "environment.wind.directionTrue", "formatCourse", 1},
    {"DBT", "environment.depth.belowTransducer", "formatDepth", 1},
    {"DBS", "environment.depth.belowSurface", "formatDepth", 1},
    {"DBK", "environment.depth.belowKeel", "formatDepth", 1},
    {"WTemp", "environment.water.temperature", "kelvinToC", 1},
    {"Log", "navigation.log", "mtr2nm", 1},
    {"TripLog", "navigation.trip.log", "mtr2nm", 1},
    {"LAT", "navigation.position#latitude", "formatLatitude", 1},
    {"LON", "navigation.position#longitude", "formatLongitude", 1},
    {"ALT", "navigation.gnss.antennaAltitude", "formatFixed0", 1},
    {"HDOP", "navigation.gnss.horizontalDilution", "formatDop", 1},
    {"PDOP", "navigation.gnss.positionDilution", "formatDop", 1},
    {"SatInfo", "navigation.gnss.satellites", "formatFixed0", 1},
    {"GPST", "navigation.datetime#time", "formatTime", 1},
    {"GPSD", "navigation.datetime#date", "formatDate", 1},
    {"RPOS", "steering.rudderAngle", "formatWind", 1},
    {"DTW", "navigation.course.calcValues.distance|navigation.courseGreatCircle.nextPoint.distance|navigation.courseRhumbline.nextPoint.distance", "mtr2nm", 1},
    {"BTW", "navigation.course.calcValues.bearingTrue|navigation.courseGreatCircle.nextPoint.bearingTrue|navigation.courseRhumbline.nextPoint.bearingTrue", "formatCourse", 1},
    {"XTE", "navigation.course.calcValues.crossTrackError|navigation.courseGreatCircle.crossTrackError|navigation.courseRhumbline.crossTrackError", "formatXte", 1},
    {"WPLat", "navigation.course.nextPoint#position.latitude|navigation.courseGreatCircle.nextPoint.position#latitude", "formatLatitude", 1},
    {"WPLon", "navigation.course.nextPoint#position.longitude|navigation.courseGreatCircle.nextPoint.position#longitude", "formatLongitude", 1},
    {"SET", "environment.current#setTrue", "formatCourse", 1},
    {"DFT", "environment.current#drift", "formatKnots", 1},
    // Values in the style of the NMEA0183 XDR values of the OBP60. The "xdr" prefix is not
    // shown on the pages; it makes the value eligible for the history charts.
    {"xdrRoll", "navigation.attitude#roll", "formatXdr:A:D", 1},
    {"xdrPitch", "navigation.attitude#pitch", "formatXdr:A:D", 1},
    {"xdrAirTemp", "environment.outside.temperature", "formatXdr:C:K", 1},
    {"xdrBaro", "environment.outside.pressure", "formatXdr:P:P", 1},
    {"xdrHumid", "environment.outside.relativeHumidity|environment.outside.humidity", "formatXdr:H:P", 100},
    {"xdrCabTemp", "environment.inside.temperature", "formatXdr:C:K", 1},
    {"xdrRPM", "propulsion.main.revolutions", "formatXdr:T:R", 60},
    {"xdrEngTemp", "propulsion.main.temperature|propulsion.main.coolantTemperature", "formatXdr:C:K", 1},
    {"xdrBatV", "electrical.batteries.house.voltage", "formatXdr:U:V", 1},
    {"xdrBatA", "electrical.batteries.house.current", "formatXdr:I:A", 1},
    {"xdrBatSOC", "electrical.batteries.house.capacity.stateOfCharge", "formatXdr:V:P", 100},
    {"xdrSolV", "electrical.solar.1.panelVoltage|electrical.solar.1.voltage", "formatXdr:U:V", 1}, // panel side of the charger
    // anchor of the Signal K plugin "Anchor Alarm" (page AnchorSignalK)
    {"AnchorLat", "navigation.anchor.position#latitude", "formatLatitude", 1},
    {"AnchorLon", "navigation.anchor.position#longitude", "formatLongitude", 1},
    {"AnchorRadius", "navigation.anchor.maxRadius", "formatDepth", 1},
    {"AnchorDist", "navigation.anchor.currentRadius", "formatDepth", 1},
    {"xdrFuel", "tanks.fuel.0.currentLevel", "formatXdr:V:P", 100},
    {"xdrWater", "tanks.freshWater.0.currentLevel", "formatXdr:V:P", 100},
};

struct DefaultSetting { const char *key; const char *value; };
static const DefaultSetting defaultSettings[] = {
    {"timeZone", "1"},           // hours to add to UTC
    {"lengthFormat", "m"},       // m | ft
    {"distanceFormat", "nm"},    // m | km | nm
    {"speedFormat", "kn"},       // m/s | km/h | kn
    {"windspeedFormat", "kn"},   // m/s | km/h | kn | bft
    {"tempFormat", "C"},         // K | C | F
    {"dateFormat", "DE"},        // DE | GB | US | ISO
    {"valueprecision", "2"},     // 1 | 2
    {"smallDecimals", "true"},
    {"holdvalues", "false"},
    {"useSimuData", "false"},
    {"statusLine", "true"},
    {"displaycolor", "Normal"},  // Normal | Inverse
    {"calcTrueWnds", "true"},    // calculate true wind from apparent wind if the server does not send it
    {"smoothCharts", "false"},
    {"hdopAccuracy", "20"},
    {"homeLAT", "0.00000"},
    {"homeLON", "0.00000"},
    {"batteryVoltage", "12V"},   // 12V | 24V
    {"batteryType", "LiFePo4"},  // Pb | Gel | AGM | LiFePo4
    {"batteryCapacity", "100"},  // Ah
    {"solarPower", "100"},       // W
    {"genPower", "500"},         // W
    {"batCurrentInvert", "true"}, // Signal K: discharge is negative, the battery pages want the load positive
    {"rollLimit", "25"},
    {"rollOffset", "0"},
    {"pitchOffset", "0"},
    {"trackStep", "3.0"},
    {"leeKStd", "---"},
    {"leeK", "0.00"},
    // settings that only exist to tell the OBP60 pages that their data source is present
    {"timeSource", "GPS"},
    {"useGPS", "SignalK"},
    {"useRTC", "off"},
    {"useEnvSensor", "BME280"},
    {"usePowSensor1", "INA226"},
    {"usePowSensor2", "INA226"},
    {"usePowSensor3", "INA226"},
    {"useRotSensor", "AS5600"},
    {"rotFunction", "Keel"},
    {"backlight", "Off"},
    {"flashLED", "Off"},
    {"buzzerPower", "50"},       // speaker volume 0..100 %, 0 = off
    {"startWhite", "false"},     // white screen after the start, to clean the e-paper
    {"keyHide", "0"},            // seconds without a key until header and key labels are hidden, 0 = never
    {"keyBeep", "true"},         // short tone on every button press
    {"noGoAngle", "40"},         // wind pages: dead zone, smallest angle to the wind (degrees), 0 = off
    {"tidePlaces", "Helgoland;bsh:helgoland_binnenhafen|Borkum; bsh:borkum_fischerbalje|Knock; bsh:knock|Langeoog; bsh:langeoog|"
                   "Norderney; bsh:norderney_riffgat|Wangerooge Hafen; bsh:wangerooge_hafen|Vlissingen; rws:vlissingen"}, // page Tides, see Tides.h
    {"weatherPlaces", "Helgoland;54.18;7.89|Cuxhaven;53.87;8.72|Emden;53.35;7.19|Norderney;53.70;7.16"}, // page Forecast, see Weather.h
#ifdef HW_OBP40
    {"mapServer", "osm"},        // page Map: tiles straight from OpenStreetMap, see TileMap.h
#else
    {"mapServer", "http://norbert-walter.dnshome.de"}, // page Map: Maps Converter server, see MapView.h
#endif
    {"mapType", "1"},            // 1 OpenStreetMap + OpenSeaMap, 2..4 Google, 5 OpenTopoMap, 6 Esri, 9 FreeNauticalChart
    {"mapDither", "1"},          // 1 threshold, 2 Floyd-Steinberg, 3 ordered, 4 Atkinson
    {"powerMode", "Max Power"},
};

static const DefaultSetting defaultSensors[] = {
    {"batteryVoltage", "electrical.batteries.house.voltage"},
    {"batteryCurrent", "electrical.batteries.house.current"},
    {"solarVoltage", "electrical.solar.1.voltage"},
    {"solarCurrent", "electrical.solar.1.current"},
    {"generatorVoltage", "electrical.alternators.1.voltage"},
    {"generatorCurrent", "electrical.alternators.1.current"},
    {"airTemperature", "environment.outside.temperature"},
    {"airPressure", "environment.outside.pressure"},
    {"airHumidity", "environment.outside.relativeHumidity|environment.outside.humidity"},
    {"rotationAngle", ""},   // keel position page: no standard Signal K path
};

void AppConfig::setDefaults() {
    values.clear();
    for (const auto &d : defaultValues) {
        ValueCfg v;
        v.name = d.name; v.path = d.path; v.format = d.format; v.scale = d.scale;
        values.push_back(v);
    }
    settings.clear();
    for (const auto &d : defaultSettings) settings[d.key] = d.value;
    sensors.clear();
    for (const auto &d : defaultSensors) sensors[d.key] = d.value;
    pages.clear();
    auto add = [this](const char *type, std::initializer_list<const char *> vals) {
        PageCfg p;
        p.type = type;
        for (auto v : vals) p.values.push_back(v);
        pages.push_back(p);
    };
    add("FourValues", {"SOG", "COG", "DBT", "AWS"});
    add("OneValue", {"SOG"});
    add("TwoValues", {"SOG", "DBT"});
    add("WindRoseFlex", {"AWA", "AWS", "COG", "SOG"});
    add("Wind", {});
    add("Compass", {});
    add("Clock", {});
    add("Voltage", {});
}

const ValueCfg *AppConfig::findValue(const String &name) const {
    for (const auto &v : values) {
        if (v.name == name) return &v;
    }
    return nullptr;
}

bool AppConfig::fromJson(const String &json, String &error) {
    JsonDocument doc;
    DeserializationError rc = deserializeJson(doc, json.c_str(), json.length());
    if (rc) {
        error = String("JSON: ") + rc.c_str();
        return false;
    }
    if (!doc.is<JsonObject>()) {
        error = "JSON: object expected";
        return false;
    }
    setDefaults();
    JsonObject wifi = doc["wifi"];
    if (!wifi.isNull()) {
        wifiSsid = wifi["ssid"] | "";
        wifiPass = wifi["pass"] | "";
        apPass = wifi["apPass"] | "rlcd4242";
        hostname = wifi["hostname"] | DEFAULT_HOSTNAME;
    }
    if (apPass.length() < 8) apPass = "rlcd4242"; // WPA2 needs 8 characters
    if (hostname.length() == 0) hostname = DEFAULT_HOSTNAME;
    JsonObject sk = doc["signalk"];
    if (!sk.isNull()) {
        skHost = sk["host"] | "";
        skPort = sk["port"] | 3000;
        skToken = sk["token"] | "";
        skPeriod = sk["period"] | 1000;
        valueTimeout = sk["timeout"] | 10;
    }
    if (skPeriod < 200) skPeriod = 200;
    if (valueTimeout < 2) valueTimeout = 2;
    for (JsonPair kv : doc["settings"].as<JsonObject>()) {
        settings[kv.key().c_str()] = kv.value().as<String>();
    }
    for (JsonPair kv : doc["sensors"].as<JsonObject>()) {
        sensors[kv.key().c_str()] = kv.value().as<String>();
    }
    for (JsonObject jv : doc["values"].as<JsonArray>()) {
        ValueCfg v;
        v.name = jv["name"] | "";
        v.path = jv["path"] | "";
        v.format = jv["format"] | "formatXdr:G:";
        v.scale = jv["scale"] | 1.0;
        v.name.trim();
        v.path.trim();
        if (v.name.length() == 0) continue;
        bool found = false;
        for (auto &old : values) {
            if (old.name == v.name) { old = v; found = true; break; }
        }
        if (!found) values.push_back(v);
    }
    if (doc["pages"].is<JsonArray>()) {
        pages.clear();
        for (JsonObject jp : doc["pages"].as<JsonArray>()) {
            if ((int)pages.size() >= MAX_PAGES) break;
            PageCfg p;
            p.type = jp["type"] | "";
            if (p.type.length() == 0) continue;
            for (JsonVariant jv : jp["values"].as<JsonArray>()) {
                if ((int)p.values.size() < MAX_PAGE_VALUES) p.values.push_back(jv.as<String>());
            }
            for (JsonPair kv : jp["options"].as<JsonObject>()) {
                p.options[kv.key().c_str()] = kv.value().as<String>();
            }
            pages.push_back(p);
        }
    }
    if (pages.empty()) {
        PageCfg p;
        p.type = "OneValue";
        p.values.push_back("SOG");
        pages.push_back(p);
    }
    return true;
}

String AppConfig::toJson(bool pretty) const {
    JsonDocument doc;
    JsonObject wifi = doc["wifi"].to<JsonObject>();
    wifi["ssid"] = wifiSsid;
    wifi["pass"] = wifiPass;
    wifi["apPass"] = apPass;
    wifi["hostname"] = hostname;
    JsonObject sk = doc["signalk"].to<JsonObject>();
    sk["host"] = skHost;
    sk["port"] = skPort;
    sk["token"] = skToken;
    sk["period"] = skPeriod;
    sk["timeout"] = valueTimeout;
    JsonObject js = doc["settings"].to<JsonObject>();
    for (const auto &kv : settings) js[kv.first] = kv.second;
    JsonObject jn = doc["sensors"].to<JsonObject>();
    for (const auto &kv : sensors) jn[kv.first] = kv.second;
    JsonArray jv = doc["values"].to<JsonArray>();
    for (const auto &v : values) {
        JsonObject o = jv.add<JsonObject>();
        o["name"] = v.name;
        o["path"] = v.path;
        o["format"] = v.format;
        o["scale"] = v.scale;
    }
    JsonArray jp = doc["pages"].to<JsonArray>();
    for (const auto &p : pages) {
        JsonObject o = jp.add<JsonObject>();
        o["type"] = p.type;
        JsonArray a = o["values"].to<JsonArray>();
        for (const auto &v : p.values) a.add(v);
        if (!p.options.empty()) {
            JsonObject opt = o["options"].to<JsonObject>();
            for (const auto &kv : p.options) opt[kv.first] = kv.second;
        }
    }
    String out;
    if (pretty) serializeJsonPretty(doc, out);
    else serializeJson(doc, out);
    return out;
}
