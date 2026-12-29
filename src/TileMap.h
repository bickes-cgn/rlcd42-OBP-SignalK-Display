// Map tiles straight from OpenStreetMap and OpenSeaMap (map server setting "osm"), without a
// Maps Converter server in between. Follows the tile usage policy of OpenStreetMap: the device
// says who it is, keeps tiles in the flash (refreshed after 30 days), loads only what is shown and
// stops asking for a while when the server refuses. The page must show the copyright line.
#pragma once
#include <Arduino.h>

namespace TileMap {

void begin(int dither);  // 1 threshold (water as a light pattern), 2/4 Floyd-Steinberg, 3 ordered
// draws the area of w x h pixels around lat/lon into bits (rows of w/8 bytes, MSB first,
// 1 = black); returns nullptr, or why it could not be done. Called from the map task only.
const char *compose(double lat, double lon, int zoom, uint8_t *bits, int w, int h);

} // namespace TileMap
