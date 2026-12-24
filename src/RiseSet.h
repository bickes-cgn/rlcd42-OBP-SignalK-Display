// Rise and set of sun and moon for a position, calculated on the device (no internet needed).
// Low precision series (Montenbruck/Pfleger "Astronomy on the Personal Computer", MiniSun and
// MiniMoon); compared with the US Naval Observatory for 16 days and 4 places: within 1 minute.
#pragma once

namespace RiseSet {
// next rise/set after utc (UTC seconds), 0 = none within 30 hours (high latitudes)
double next(double utc, double lat, double lon, bool moon, bool rise);
}
