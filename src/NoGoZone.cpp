#include "NoGoZone.h"
#include <math.h>
#include "OBP60Extensions.h"

namespace NoGoZone {

static const int16_t TOP = 27; // below the header line

// hatched ring segment around cx/cy between the radii rIn..rOut for the screen angles
// (degrees, 0 = up, clockwise) from a0 to a1 and from -a1 to -a0 (both sides of the bow);
// the edges at a1 / -a1 get a solid line
static void band(int16_t cx, int16_t cy, int16_t rIn, int16_t rOut, float a0, float a1, uint16_t fg) {
    if (a1 <= a0) return;
    for (int16_t y = max<int16_t>(TOP, cy - rOut); y <= cy + rOut && y < 300; y++) {
        for (int16_t x = max(0, cx - rOut); x <= min(399, cx + rOut); x++) {
            if ((x + y) % 4 != 0) continue; // diagonal hatching
            float dx = x - cx, dy = cy - y;
            float r = sqrtf(dx * dx + dy * dy);
            if (r < rIn || r > rOut) continue;
            float a = fabsf(atan2f(dx, dy)) * RAD_TO_DEG; // 0..180, same on both sides
            if (a >= a0 && a <= a1) getdisplay().drawPixel(x, y, fg);
        }
    }
    for (int side = -1; side <= 1; side += 2) {
        float a = side * a1 * DEG_TO_RAD;
        for (int w = -1; w <= 1; w++) {
            float s = sinf(a), c = cosf(a);
            int16_t x0 = cx + s * rIn + c * w, y0 = cy - c * rIn + s * w;
            int16_t x1 = cx + s * rOut + c * w, y1 = cy - c * rOut + s * w;
            if (y0 >= TOP && y1 >= TOP) getdisplay().drawLine(x0, y0, x1, y1, fg);
        }
    }
}

void draw(const String &page, float angle, uint16_t fg) {
    if (!(angle > 0)) return;
    angle = fminf(angle, 90.0f);
    if (page == "WindRose" || page == "WindRoseFlex") {
        band(200, 150, 101, 116, 0, angle, fg); // white ring between the two black circles
    } else if (page == "Wind") {
        char mode = hasFRAM ? (char)fram.read(FRAM_WIND_MODE) : 'N';
        if (mode == 'X') { // round instrument of variable size: outside the black ring
            int lp = hasFRAM ? fram.read(FRAM_WIND_SIZE) : 80;
            if (lp < 10 || lp > 80) lp = 80;
            band(200, 145, lp + 8, lp + 18, 0, angle, fg);
        } else if (mode == 'L') { // lens: wind 15..55 degrees on the screen angles 15..135
            float a = fminf(fmaxf(angle, 15.0f), 55.0f);
            band(200, 155, 134, 148, 15, 3 * a - 30, fg);
        } else { // normal: half circles of the scale
            band(200, 155, 134, 148, 0, angle, fg);
        }
    }
}

} // namespace NoGoZone
