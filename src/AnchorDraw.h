// Drawing shared by the pages AnchorWatch and AnchorSignalK:
// plot (north up, anchor in the centre) on the left, values on the right.
#pragma once
#include "Pagedata.h"
#include "Anchor.h"

namespace AnchorDraw {
// circle plot with alarm radius, track, line anchor - boat and boat symbol
void plot(CommonData &cd, const Anchor::Watch &w, GwApi::BoatValue *hdt);
// value column; note = extra line at the bottom (may be empty)
void panel(CommonData &cd, const char *title, const Anchor::Watch &w, GwApi::BoatValue *dbt,
           GwApi::BoatValue *aws, const String &note);
}
