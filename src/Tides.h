// Tides for the page "Tides": high and low waters of the next days for several places.
//
// Two sources:
//  - own places (setting "tidePlaces": "Name;latitude;longitude" per line): the Open-Meteo
//    marine API (sea_level_height_msl, hourly, model data relative to mean sea level, free,
//    no key). Needs internet over the boat WiFi; loaded every 6 hours for 8 days ahead and
//    kept on LittleFS, so the page keeps working without internet.
//  - "Boot (Signal K)": the Signal K plugin "signalk-tides" (resource
//    /signalk/v2/api/resources/tides, 7 days of extremes for the vessel position, heights
//    relative to the chart datum of its station). Shown when the server delivers it.
//
// The curve between the extremes is a cosine (the usual shape of a tide).
#pragma once
#include <Arduino.h>
#include <vector>

namespace Tides {

struct Extreme {
    double t = 0;      // UTC, seconds since 1970
    float level = 0;   // metres
    bool high = false;
};

struct Place {
    String name;
    double lat = 0, lon = 0;
    bool vessel = false;        // from the Signal K plugin
    String source;              // "Open-Meteo" / station name of the plugin
    String datum;               // "MSL", "LAT", ...
    String status;              // empty when the data are fine, else the reason
    double loaded = 0;          // UTC of the last successful load
    std::vector<Extreme> ext;   // sorted by time
};

// places: content of the setting "tidePlaces"; server/token: Signal K server for the plugin
void begin(const String &places, String (*server)(), const String &token, double (*utcNow)());
bool running();

int count();                      // places with a name (own places, then the vessel if present)
bool get(int index, Place &out);  // copy, thread safe
double now();                     // UTC seconds, 0 while the clock is unknown

// level at time t from the extremes (cosine between neighbours); false outside the data
bool levelAt(const Place &p, double t, float &level);

// parse "Name;lat;lon" lines (also "|" separated); used by begin() and the web interface
std::vector<Place> parsePlaces(const String &text);

} // namespace Tides
