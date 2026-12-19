#include "Anchor.h"
#include <math.h>
#include "OBP60Extensions.h"
#ifdef ARDUINO_ARCH_ESP32
#include <Preferences.h>
#endif

namespace Anchor {

static const double EARTH_R = 6371000.0;
static const unsigned long ALARM_DELAY = 5000;    // outside (inside) this long before the alarm starts (ends)
static const unsigned long GPS_LOST = 30000;      // no position this long: alarm "NO GPS"
static const unsigned long TRACK_STEP = 10000;

static Inputs in;
static Watch loc, sk;
static Fix boatFix;
static unsigned long lastFix = 0;      // millis of the last valid position
static bool demoAllowed = false, demoActive = false;
static unsigned long demoT0 = 0;

// alarm sound
static bool muted = false;
static unsigned long lastBeep = 0;
static String jumpTo;

// track
static Fix *track = nullptr;
static int trackPos = 0, trackCnt = 0;
static unsigned long lastTrack = 0;

// hysteresis of the distance alarm per source
struct Debounce { unsigned long outsideSince = 0, insideSince = 0; };
static Debounce dLoc, dSk;

#ifdef ARDUINO_ARCH_ESP32
static Preferences prefs;
#endif

const char *stateName(State s) {
    switch (s) {
    case WATCH: return "WATCH";
    case ALARM: return "ALARM";
    case NO_GPS: return "NO GPS";
    default: return "OFF";
    }
}

double distance(double lat1, double lon1, double lat2, double lon2) {
    double mlat = (lat1 + lat2) / 2 * DEG_TO_RAD;
    double dy = (lat2 - lat1) * DEG_TO_RAD * EARTH_R;
    double dx = (lon2 - lon1) * DEG_TO_RAD * EARTH_R * cos(mlat);
    return sqrt(dx * dx + dy * dy);
}

double bearing(double lat1, double lon1, double lat2, double lon2) {
    double mlat = (lat1 + lat2) / 2 * DEG_TO_RAD;
    double dy = (lat2 - lat1);
    double dx = (lon2 - lon1) * cos(mlat);
    double b = atan2(dx, dy);
    return b < 0 ? b + 2 * M_PI : b;
}

// point at distance d [m] and bearing b [rad] from lat/lon
static Fix offset(double lat, double lon, double d, double b) {
    Fix f;
    f.lat = lat + d * cos(b) / EARTH_R * RAD_TO_DEG;
    f.lon = lon + d * sin(b) / (EARTH_R * cos(lat * DEG_TO_RAD)) * RAD_TO_DEG;
    f.valid = true;
    return f;
}

// --- persistence of the local anchor --------------------------------------------
static void save() {
    if (demoActive) return; // demo anchors are not stored
#ifdef ARDUINO_ARCH_ESP32
    prefs.putBool("set", loc.set);
    prefs.putDouble("lat", loc.lat);
    prefs.putDouble("lon", loc.lon);
    prefs.putDouble("radius", loc.radius);
#endif
}

static void load() {
#ifdef ARDUINO_ARCH_ESP32
    prefs.begin("anchor", false);
    // after a start the anchor is always up (wish of the user, 2026-12-19): the watch begins
    // only with DROP; the stored position is not taken over, the radius is
    loc.set = false;
    loc.lat = prefs.getDouble("lat", 0);
    loc.lon = prefs.getDouble("lon", 0);
    loc.radius = prefs.getDouble("radius", 40);
#endif
    if (loc.radius < 5 || loc.radius > 500) loc.radius = 40;
}

// --- demo -------------------------------------------------------------------------
// Juist, in the fairway about 100 m south of the harbour entrance (Wadden side)
static const double DEMO_LAT = 53.6697, DEMO_LON = 6.9974;

struct DemoState { Fix boat; double heading, depth, aws; };

static DemoState demoAt(double t) {
    // wind from the south-west, veering slowly; the boat lies downwind of the anchor
    double windFrom = (240 + 35 * sin(t / 900.0) + 8 * sin(t / 170.0)) * DEG_TO_RAD;
    double dist = 27 + 3 * sin(t / 300.0) + 1.2 * sin(t / 47.0);
    DemoState d;
    d.boat = offset(DEMO_LAT, DEMO_LON, dist, windFrom + M_PI);
    d.heading = fmod(windFrom + 10 * DEG_TO_RAD * sin(t / 60.0) + 2 * M_PI, 2 * M_PI);
    d.depth = 5.8 + 0.25 * sin(t / 1300.0);
    d.aws = 7 + 2 * sin(t / 400.0) + 0.8 * sin(t / 23.0);
    return d;
}

bool demoPosition(unsigned long now, Fix &boat, double &heading) {
    if (!demoAllowed) return false;
    DemoState d = demoAt((double)(unsigned long)(now - (demoActive ? demoT0 : 0)) / 1000.0);
    boat = d.boat;
    boat.valid = true;
    heading = d.heading;
    return true;
}

static void clearTrack() {
    trackPos = 0;
    trackCnt = 0;
}

static void pushTrack(const Fix &f) {
    if (track == nullptr) return;
    track[trackPos] = f;
    trackPos = (trackPos + 1) % TRACK_POINTS;
    if (trackCnt < TRACK_POINTS) trackCnt++;
}

static void demoStart(unsigned long now) {
    demoActive = true;
    demoT0 = now;
    clearTrack();
    // one hour of history
    for (int k = 360; k > 0; k--) pushTrack(demoAt(-(double)k * TRACK_STEP / 1000.0).boat);
    lastTrack = now;
    loc.set = false; // the demo also starts with the anchor up: DROP starts the watch
    loc.lat = DEMO_LAT;
    loc.lon = DEMO_LON;
    loc.maxDist = 0;
    for (int k = 360; k > 0; k--) {
        Fix f = demoAt(-(double)k * TRACK_STEP / 1000.0).boat;
        double d = distance(DEMO_LAT, DEMO_LON, f.lat, f.lon);
        if (d > loc.maxDist) loc.maxDist = d;
    }
}

static void demoStop() {
    demoActive = false;
    clearTrack();
    load(); // back to the stored real anchor
    loc.maxDist = 0;
}

// --- public -------------------------------------------------------------------------
void begin(const Inputs &inputs, bool useLocal, bool useSignalK, bool demo) {
    in = inputs;
    loc.used = useLocal;
    sk.used = useSignalK;
    demoAllowed = demo;
    if (!useLocal && !useSignalK) return;
    track = new Fix[TRACK_POINTS];
    load();
}

Watch &local() { return loc; }
Watch &signalk() { return sk; }
Fix boat() { return boatFix; }
int trackCount() { return trackCnt; }

Fix trackPoint(int i) {
    if (i < 0 || i >= trackCnt) return Fix();
    return track[(trackPos - trackCnt + i + TRACK_POINTS) % TRACK_POINTS];
}

void drop() {
    if (!boatFix.valid) return;
    loc.set = true;
    loc.lat = boatFix.lat;
    loc.lon = boatFix.lon;
    loc.maxDist = 0;
    loc.state = WATCH;
    loc.since = millis();
    dLoc = Debounce();
    save();
}

void raise() {
    loc.set = false;
    loc.state = OFF;
    loc.maxDist = 0;
    save();
}

void setRadius(double m) {
    if (m < 5) m = 5;
    if (m > 500) m = 500;
    loc.radius = m;
    save();
}

void stepRadius(int dir) {
    // 5 m steps up to 50 m, 10 m up to 100 m, then 25 m
    double r = loc.radius;
    if (dir > 0) r += r < 50 ? 5 : (r < 100 ? 10 : 25);
    else r -= r <= 50 ? 5 : (r <= 100 ? 10 : 25);
    double step = r <= 50 ? 5 : (r <= 100 ? 10 : 25);
    setRadius(round(r / step) * step);
}

bool sounding() {
    bool alarm = (loc.used && (loc.state == ALARM || loc.state == NO_GPS)) ||
                 (sk.used && (sk.state == ALARM || sk.state == NO_GPS));
    return alarm && !muted;
}

// silent until the alarm is over; a new alarm (evaluate) clears 'muted' again
void acknowledge() {
    muted = true;
}

// --- commands to the Signal K plugin ------------------------------------------------
static bool (*skSend)(const String &, const String &) = nullptr;
static String (*skStat)() = nullptr;
static double skNextRadius = 40;       // radius for DROP while no anchor is set
static unsigned long skCmdTime = 0;
// demo: the plugin's anchor is simulated here
static bool demoSkSet = false; // demo of the plugin: anchor up until DROP
static double demoSkLat = 0, demoSkLon = 0, demoSkRadius = 45;

void setSkSender(bool (*send)(const String &path, const String &body), String (*status)()) {
    skSend = send;
    skStat = status;
}

static void skCommand(const char *cmd, const String &body) {
    skCmdTime = millis();
    if (demoActive || skSend == nullptr) return; // the demo anchor is not on the server
    skSend(String("/plugins/anchoralarm/") + cmd, body);
}

double skRadius() {
    return (sk.set && !isnan(sk.radius)) ? sk.radius : skNextRadius;
}

static String radiusJson(double r) {
    return String("{\"radius\":") + String((int)lround(r)) + "}";
}

void skDrop() {
    double r = skRadius();
    // the plugin puts the anchor at the bow; setRadius finishes the anchoring right away
    skCommand("dropAnchor", radiusJson(r));
    skCommand("setRadius", radiusJson(r));
    if (demoActive) {
        demoSkSet = true;
        demoSkLat = boatFix.lat;
        demoSkLon = boatFix.lon;
        demoSkRadius = r;
    }
}

void skRaise() {
    skCommand("raiseAnchor", "{}");
    if (demoActive) demoSkSet = false;
}

void skStepRadius(int dir) {
    double r = skRadius();
    if (dir > 0) r += r < 50 ? 5 : (r < 100 ? 10 : 25);
    else r -= r <= 50 ? 5 : (r <= 100 ? 10 : 25);
    double step = r <= 50 ? 5 : (r <= 100 ? 10 : 25);
    r = round(r / step) * step;
    if (r < 5) r = 5;
    if (r > 500) r = 500;
    if (sk.set) {
        skCommand("setRadius", radiusJson(r));
        if (demoActive) demoSkRadius = r;
    } else {
        skNextRadius = r;
    }
}

String skStatus() {
    if (skCmdTime == 0 || millis() - skCmdTime > 15000) return "";
    if (demoActive) return "demo only";
    return skStat ? skStat() : String("");
}

String takeJumpRequest() {
    String r = jumpTo;
    jumpTo = "";
    return r;
}

// distance state with hysteresis; returns the new state
static State evaluate(Watch &w, Debounce &db, bool haveDist, unsigned long now, const char *page) {
    State next = w.state;
    if (!w.set) {
        next = OFF;
    } else if (!haveDist) {
        if (now - lastFix > GPS_LOST) next = NO_GPS;
        else if (w.state == OFF) next = WATCH;
    } else {
        bool outside = !isnan(w.radius) && w.dist > w.radius;
        if (outside) {
            db.insideSince = 0;
            if (db.outsideSince == 0) db.outsideSince = now;
            if (now - db.outsideSince >= ALARM_DELAY) next = ALARM;
            else if (w.state == OFF || w.state == NO_GPS) next = WATCH;
        } else {
            db.outsideSince = 0;
            if (w.state == ALARM) {
                if (db.insideSince == 0) db.insideSince = now;
                if (now - db.insideSince >= ALARM_DELAY) next = WATCH;
            } else {
                next = WATCH;
            }
        }
    }
    if (next != w.state) {
        bool wasAlarm = w.state == ALARM || w.state == NO_GPS;
        bool isAlarm = next == ALARM || next == NO_GPS;
        if (isAlarm && !wasAlarm && w.used) {
            jumpTo = page;
            muted = false;
        }
        w.state = next;
        w.since = now;
    }
    return next;
}

void loop(unsigned long now) {
    if (!loc.used && !sk.used) return;

    // --- boat position (real or demo)
    bool real = in.lat && in.lon && in.lat->valid && in.lon->valid;
    if (demoAllowed && !real && !demoActive) demoStart(now);
    if (demoActive && real) demoStop();
    if (demoActive) {
        DemoState d = demoAt((double)(unsigned long)(now - demoT0) / 1000.0);
        // feed the demo into the boat values, so pages and web interface show it
        in.lat->value = d.boat.lat; in.lat->valid = true;
        in.lon->value = d.boat.lon; in.lon->valid = true;
        if (in.hdt && !in.hdt->valid) { in.hdt->value = d.heading; in.hdt->valid = true; }
        if (in.dbt && !in.dbt->valid) { in.dbt->value = d.depth; in.dbt->valid = true; }
        if (in.aws && !in.aws->valid) { in.aws->value = d.aws; in.aws->valid = true; }
        if (sk.used && in.skLat && !in.skLat->valid && demoSkSet) {
            if (demoSkLat == 0) { demoSkLat = DEMO_LAT; demoSkLon = DEMO_LON; }
            in.skLat->value = demoSkLat; in.skLat->valid = true;
            in.skLon->value = demoSkLon; in.skLon->valid = true;
            in.skRadius->value = demoSkRadius; in.skRadius->valid = true;
            in.skDist->value = distance(demoSkLat, demoSkLon, d.boat.lat, d.boat.lon); in.skDist->valid = true;
        }
    }
    boatFix.valid = in.lat && in.lon && in.lat->valid && in.lon->valid;
    if (boatFix.valid) {
        boatFix.lat = in.lat->value;
        boatFix.lon = in.lon->value;
        lastFix = now;
    }
    if (lastFix == 0) lastFix = now; // grace time after start

    if (boatFix.valid && now - lastTrack >= TRACK_STEP) {
        lastTrack = now;
        pushTrack(boatFix);
    }

    // --- local anchor
    if (loc.used) {
        bool have = loc.set && boatFix.valid;
        if (have) {
            loc.dist = distance(loc.lat, loc.lon, boatFix.lat, boatFix.lon);
            loc.bearing = bearing(loc.lat, loc.lon, boatFix.lat, boatFix.lon);
            if (loc.dist > loc.maxDist) loc.maxDist = loc.dist;
        } else {
            loc.dist = NAN;
            loc.bearing = NAN;
        }
        evaluate(loc, dLoc, have, now, "AnchorWatch");
    }

    // --- Signal K anchor plugin
    if (sk.used) {
        bool wasSet = sk.set;
        sk.set = in.skLat && in.skLon && in.skLat->valid && in.skLon->valid;
        if (sk.set) {
            if (!wasSet || distance(sk.lat, sk.lon, in.skLat->value, in.skLon->value) > 1) sk.maxDist = 0;
            sk.lat = in.skLat->value;
            sk.lon = in.skLon->value;
        }
        sk.radius = (in.skRadius && in.skRadius->valid) ? in.skRadius->value : NAN;
        bool have = false;
        if (sk.set && in.skDist && in.skDist->valid) {
            sk.dist = in.skDist->value;
            have = true;
        } else if (sk.set && boatFix.valid) {
            sk.dist = distance(sk.lat, sk.lon, boatFix.lat, boatFix.lon);
            have = true;
        } else {
            sk.dist = NAN;
        }
        sk.bearing = (sk.set && boatFix.valid) ? bearing(sk.lat, sk.lon, boatFix.lat, boatFix.lon) : NAN;
        if (have && sk.dist > sk.maxDist) sk.maxDist = sk.dist;
        evaluate(sk, dSk, have, now, "AnchorSignalK");
    }

    // --- sound
    bool alarm = (loc.used && (loc.state == ALARM || loc.state == NO_GPS)) ||
                 (sk.used && (sk.state == ALARM || sk.state == NO_GPS));
    if (!alarm) muted = false;
    if (alarm && !muted && now - lastBeep >= 2000) {
        lastBeep = now;
        buzzer(2600, 300);
        buzzer(1900, 300);
    }
}

} // namespace Anchor
