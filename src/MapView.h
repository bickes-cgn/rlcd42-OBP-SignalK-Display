// Map for the page "Map" from a Maps Converter server (Open Boat Projects,
// https://github.com/norbert-walter/maps-converter): the server stitches map tiles
// (OpenStreetMap, OpenSeaMap sea marks and others), dithers them and returns a 1-bit image.
//
// Request: GET <server>/get_image_json?oformat=4&itype=4&... (north up, no symbol);
// answer: JSON with "picture_base64" = packed rows, MSB first, 1 = black.
// The image is larger than the screen (margin of MARGIN pixels on every side), so the page can
// keep the boat in the middle by shifting the image; a new image is loaded when the boat has
// moved more than RELOAD pixels from its centre, the zoom changes, or the settings change.
// The scale is the one of the map tiles (Web Mercator, 256 pixels per tile), checked against the
// public server (2026-12-19).
#pragma once
#include <Arduino.h>

namespace MapView {

static const int W = 480, H = 360, BPR = W / 8; // image size from the server
static const int MARGIN = 40;                   // (W - 400) / 2, (H - 300) / 2 is 30
static const int RELOAD = 25;                   // pixels the boat may move before a new image is loaded

// server: e.g. "http://norbert-walter.dnshome.de" or "http://192.168.1.10:8080"
// type: map type of the server (1 = OpenStreetMap + OpenSeaMap ...), dither: 1..4
void begin(const String &server, int type, int dither);
bool running();

// the page asks for a map around lat/lon at zoom; the task loads only while this is asked for
void want(double lat, double lon, int zoom);

// draws the map so that lat/lon lies in the middle of the area x0/y0/w/h (w <= 400, h <= 300);
// false if no image for this zoom is there yet
bool draw(int16_t x0, int16_t y0, int16_t w, int16_t h, double lat, double lon, int zoom, uint16_t color);

String status();                 // "" when fine, else "loading map", "no WiFi", "HTTP 500" ...
String attribution(int type);    // copyright line of the map type

// pixel offset of lat/lon from the image centre clat/clon at zoom (x right, y down)
void offset(double clat, double clon, double lat, double lon, int zoom, double &dx, double &dy);
double metersPerPixel(double lat, int zoom);

} // namespace MapView
