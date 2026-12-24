#include "RiseSet.h"
#include <math.h>

namespace RiseSet {

static const double TWO_PI_ = 6.283185307179586;
static const double ARCS = 206264.80624709636; // arc seconds per radian
static double frac(double x) { return x - floor(x); }

// altitude in degrees above the point where the upper limb touches the horizon (with refraction,
// for the moon also with its parallax)
static double altitude(double utc, double lat, double lon, bool moon) {
    double d = (utc - 946728000.0) / 86400.0, T = d / 36525.0; // since J2000
    double ls = TWO_PI_ * frac(0.993133 + 99.997361 * T);      // mean anomaly of the sun
    double L, B = 0, h0 = -0.8333;
    if (!moon) {
        L = TWO_PI_ * frac(0.7859453 + ls / TWO_PI_ + (6893 * sin(ls) + 72 * sin(2 * ls) + 6191.2 * T) / 1296e3);
    } else {
        double L0 = frac(0.606433 + 1336.855225 * T);
        double l = TWO_PI_ * frac(0.374897 + 1325.552410 * T);
        double D = TWO_PI_ * frac(0.827361 + 1236.853086 * T);
        double F = TWO_PI_ * frac(0.259086 + 1342.227825 * T);
        double dL = 22640 * sin(l) - 4586 * sin(l - 2 * D) + 2370 * sin(2 * D) + 769 * sin(2 * l) - 668 * sin(ls)
                  - 412 * sin(2 * F) - 212 * sin(2 * l - 2 * D) - 206 * sin(l + ls - 2 * D) + 192 * sin(l + 2 * D)
                  - 165 * sin(ls - 2 * D) - 125 * sin(D) - 110 * sin(l + ls) + 148 * sin(l - ls) - 55 * sin(2 * F - 2 * D);
        double S = F + (dL + 412 * sin(2 * F) + 541 * sin(ls)) / ARCS, h = F - 2 * D;
        double N = -526 * sin(h) + 44 * sin(l + h) - 31 * sin(h - l) - 23 * sin(ls + h) + 11 * sin(h - ls)
                 - 25 * sin(F - 2 * l) + 21 * sin(F - l);
        double parallax = 0.9508 + 0.0518 * cos(l) + 0.0095 * cos(2 * D - l) + 0.0078 * cos(2 * D) + 0.0028 * cos(2 * l);
        L = TWO_PI_ * frac(L0 + dL / 1296e3);
        B = (18520 * sin(S) + N) / ARCS;
        h0 = 0.7275 * parallax - 0.5667;
    }
    const double rad = TWO_PI_ / 360.0;
    double e = 23.4393 * rad;
    double x = cos(B) * cos(L);
    double y = cos(e) * cos(B) * sin(L) - sin(e) * sin(B);
    double z = sin(e) * cos(B) * sin(L) + cos(e) * sin(B);
    double H = (fmod(280.46061837 + 360.98564736629 * d, 360.0) + lon) * rad;
    return asin(sin(lat * rad) * z + cos(lat * rad) * (x * cos(H) + y * sin(H))) / rad - h0;
}

double next(double utc, double lat, double lon, bool moon, bool rise) {
    const double STEP = 900;
    bool up = altitude(utc, lat, lon, moon) >= 0;
    for (double t = utc; t < utc + 30 * 3600.0; t += STEP) {
        bool upNext = altitude(t + STEP, lat, lon, moon) >= 0;
        if (upNext != up && upNext == rise) {
            double a = t, b = t + STEP;
            while (b - a > 5) {
                double m = (a + b) / 2;
                if ((altitude(m, lat, lon, moon) >= 0) == up) a = m;
                else b = m;
            }
            return b;
        }
        up = upNext;
    }
    return 0;
}

} // namespace RiseSet
