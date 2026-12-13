// not needed with Signal K as data source (kept so that the OBP60 page source stays unchanged)
#pragma once
#include <cmath>
inline double RadToDeg(double v) { return v * 180.0 / M_PI; }
inline double DegToRad(double v) { return v / 180.0 * M_PI; }
