// Drawing shared by the pages AnchorWatch, AnchorSignalK and AnchorMap:
// plot (north up, anchor in the centre) on the left, values on the right.
#pragma once
#include "Pagedata.h"
#include "Anchor.h"

namespace AnchorDraw {
// circle plot with alarm radius, track, line anchor - boat and boat symbol
void plot(CommonData &cd, const Anchor::Watch &w, GwApi::BoatValue *hdt);
// value column; note = extra line at the bottom (may be empty)
// helpers, also for the page AnchorMap
void anchorSymbol(int16_t x, int16_t y, uint16_t fg);
String degMin(double v, char pos, char neg); // 53°40.189'N
void label(int16_t x, int16_t y, const String &text, bool right, uint16_t fg, uint16_t bg); // text on a box
void panel(CommonData &cd, const char *title, const Anchor::Watch &w, GwApi::BoatValue *dbt,
           GwApi::BoatValue *aws, const String &note);
}
