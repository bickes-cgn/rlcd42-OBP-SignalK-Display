// Other vessels (AIS) from the Signal K server, for the page "Map": a task reads
// /signalk/v1/api/vessels every 10 s while the map is shown, else every 20 s (for the tracks).
#pragma once
#include <Arduino.h>

namespace Ais {

struct Ship {
    double lat, lon;
    float cog;        // rad, NAN = unknown
    float sog;        // m/s
    float length;     // m, 0 = unknown
    float beam;       // m, 0 = unknown
    float draft;      // m, 0 = unknown
    int mid;          // first three digits of the MMSI = flag state, 0 = unknown
    uint32_t id;      // MMSI, 0 = unknown (no track then)
    char name[21];
    char dest[21];    // destination as entered on board, "" = unknown
};
static const int MAX_SHIPS = 60;
static const float MOVING_MS = 0.5f; // about 1 kn: slower vessels count as moored or at anchor

void begin(String (*server)(), String (*token)());
void want();                          // the page is shown: read more often
int ships(Ship *out, int max);        // copies the current list, returns the number

// names of the vessels that were moving last (since the start), newest first; returns the number
int recent(char (*names)[21], int max);

// way of a moving vessel during the last 30 minutes (as far as seen since the start), oldest first
struct Point { float lat, lon; };
static const int TRACK_POINTS = 90;   // one every 20 s and 30 m or more
int track(uint32_t id, Point *out, int max);

} // namespace Ais
