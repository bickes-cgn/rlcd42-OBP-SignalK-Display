// All values of the Signal K server for the page "SelectValue": the list of paths for the menu
// on the display and the live value of one chosen path.
//
// Independent of the subscription in SkClient (that only knows the paths of the configuration):
// reads the REST interface, /signalk/v1/api/vessels/self for the list and .../self/<path> once
// a second for the value. Works only while the page asks for it (want() / wantList()).
// With "useSimuData" and no server a small demo vessel takes its place.
#pragma once
#include <Arduino.h>
#include <vector>

namespace SkBrowser {

enum Type : uint8_t { EMPTY, NUMBER, BOOL, TEXT }; // EMPTY: the path exists, but has no value now

struct Value {
    char path[96] = "";   // "a.b.c" or "a.b.c#member" for values that are objects (position ...)
    char unit[12] = "";   // unit of the server (SI), "" = none
    char text[28] = "";   // for TEXT (UTF-8)
    double number = 0;
    Type type = EMPTY;
};

// server: "host:port" or "" while unknown; demo: demo values as long as there is no server
void begin(String (*server)(), const String &token, bool demo);

void wantList();                 // load the list again (the old one stays until it is there)
int count();                     // number of values in the list, sorted by path
bool entry(int i, Value &v);     // value at the time the list was loaded
uint32_t listVersion();          // changes with every new list
String listStatus();             // "" = fine, else what is going on (German, display text)

void want(const String &path);   // keep this value up to date (call at every drawing)
// false: nothing received (yet) or connection lost, see status
bool current(Value &v, unsigned long &unchangedMs, bool &isDemo, String &status);

} // namespace SkBrowser
