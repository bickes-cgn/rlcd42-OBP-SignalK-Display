// Dead zone ("no-go zone") on the wind pages: the sector around the bow that cannot be sailed
// without tacking, drawn as a hatched band on the scale of the instrument. Drawn by the page
// manager after the OBP60 page (Wind, WindRose, WindRoseFlex), so their code stays unchanged.
// The angle (setting "noGoAngle") is the smallest angle between bow and the shown wind (AWA or
// TWA) that can still be sailed close-hauled; 0 = off.
#pragma once
#include <Arduino.h>

namespace NoGoZone {

// page: OBP60 page name; angle in degrees (0 = off)
void draw(const String &page, float angle, uint16_t fg);

} // namespace NoGoZone
