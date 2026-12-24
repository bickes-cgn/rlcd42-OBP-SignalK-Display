// Weather forecast for the page "Forecast" (same style as the tides page).
//
// Source: Open-Meteo forecast API (free, no key, best model for the place): hourly wind,
// gusts, direction, pressure, temperature, precipitation and weather code, from yesterday
// to 3 days ahead (4 forecast days). Places: setting "weatherPlaces" ("Name;latitude;longitude" per line, "|"
// when stored) and "Boot (GPS)" when Signal K delivers a position. Needs internet over the
// boat WiFi; loaded every hour and kept on LittleFS (/weather.json).
#pragma once
#include <Arduino.h>
#include <vector>

namespace Weather {

struct Hour {
    double t = 0;                 // UTC seconds
    float temp = NAN, rain = NAN, pressure = NAN, wind = NAN, dir = NAN, gust = NAN; // °C, mm, hPa, kn, °
    int code = -1;                // WMO weather code
};

struct Place {
    String name;
    double lat = 0, lon = 0;
    bool vessel = false;
    String status;                // empty when the data are fine
    double loaded = 0;            // UTC of the last load
    std::vector<Hour> hours;      // sorted by time
};

// places: content of "weatherPlaces"; boatPosition: current GPS position (false if unknown)
void begin(const String &places, bool (*boatPosition)(double &lat, double &lon), double (*utcNow)());
bool running();
int count();
bool get(int index, Place &out);
double now();

// value at time t, linear between the hours; NAN outside the data
float at(const Place &p, double t, float Hour::*field);
const Hour *hourAt(const Place &p, double t);   // the hour that contains t

String compass(float dir);        // "SW"
float beaufortLimit(int bft); // lower limit of a wind force in knots (1..12)
int beaufort(float kn);
String weatherText(int code);     // short German text, display encoding

} // namespace Weather
