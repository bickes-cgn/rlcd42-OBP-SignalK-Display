// Anchor watch. Runs in the background (called from PageManager::loop), so the
// alarm also sounds while another page is shown; on a new alarm the display
// jumps to the anchor page.
//
// Two independent sources, each with its own page:
//  - local:  the device itself watches. Anchor dropped and radius set on the page
//            AnchorWatch or in the web interface; anchor point and radius survive a restart.
//  - Signal K: the "Anchor Alarm" plugin of the server (signalk-anchoralarm-plugin)
//            sets the anchor; page AnchorSignalK shows navigation.anchor.* and
//            sounds when currentRadius > maxRadius.
// Alarm on the speaker: two tones every 2 s. Any button acknowledges (silent for
// 3 minutes; the alarm stays on the display as long as it lasts).
// Demo (setting useSimuData, only while the server delivers no position): a boat
// swinging around an anchor in the Kiel fjord, with one hour of track.
#pragma once
#include <Arduino.h>
#include "GwApi.h"

namespace Anchor {

enum State : uint8_t { OFF, WATCH, ALARM, NO_GPS };
const char *stateName(State s);       // English, for the display

struct Fix { double lat = 0, lon = 0; bool valid = false; };

// state of one source (local or Signal K)
struct Watch {
    bool used = false;      // the page of this source is configured
    bool set = false;       // anchor down
    double lat = 0, lon = 0; // anchor position
    double radius = 40;     // alarm radius [m]
    double dist = NAN;      // current distance boat - anchor [m]
    double bearing = NAN;   // bearing anchor -> boat [rad, true]
    double maxDist = 0;     // largest distance since the anchor was dropped [m]
    State state = OFF;
    unsigned long since = 0; // millis when the state was entered
};

struct Inputs {
    GwApi::BoatValue *lat = nullptr, *lon = nullptr, *hdt = nullptr, *dbt = nullptr, *aws = nullptr;
    // Signal K anchor plugin
    GwApi::BoatValue *skLat = nullptr, *skLon = nullptr, *skRadius = nullptr, *skDist = nullptr;
};

void begin(const Inputs &in, bool useLocal, bool useSignalK, bool demo);
void loop(unsigned long now);          // about once per second

// boat position used by the pages (demo position in demo mode)
Fix boat();

// local anchor
Watch &local();
void drop();                           // anchor at the current boat position
void raise();
void stepRadius(int dir);              // +1 / -1 in sensible steps
void setRadius(double m);

// Signal K anchor
Watch &signalk();

// alarm sound
bool sounding();                       // alarm active and not acknowledged
void acknowledge();
// page type to show because an alarm just started ("" = none); cleared by reading
String takeJumpRequest();

// track of the boat: points of the last two hours (every 10 s)
static const int TRACK_POINTS = 720;
int trackCount();
Fix trackPoint(int i);                 // 0 = oldest

// geodesy on a small area (good to well below 1 m over some hundred metres)
double distance(double lat1, double lon1, double lat2, double lon2);   // m
double bearing(double lat1, double lon1, double lat2, double lon2);    // rad, 0 = north
} // namespace Anchor
