// simcore/solar.hpp — where the sun stands: elevation and azimuth for a place, a day of the year and a time (UTC).
//
// The low-precision formulas of the Astronomical Almanac (solar declination and the equation of time from the mean
// anomaly and ecliptic longitude; J. Meeus, Astronomical Algorithms, 2nd ed., 1998, ch. 25 accuracy: about 0.01 deg in
// declination, well under a minute in time between 1950 and 2050). Refraction is ignored: the sun on the horizon is
// at 0 deg. For the game's light and for daylight: the TV needs the sun above about -6 deg (civil twilight).
#pragma once

#include <cmath>
#include <cstddef>
#include <string>

#include "simcore/vec3.hpp"

namespace simcore {

struct SunPosition {
    double elevation_rad = 0.0;
    double azimuth_rad = 0.0;  // true, clockwise from north
    double declination_rad = 0.0;
    double equation_of_time_min = 0.0;
};

// `day_of_year` 1-366, `utc_hours` 0-24, latitude and longitude in degrees (east positive).
inline SunPosition SunAt(double lat_deg, double lon_deg, int day_of_year, double utc_hours) {
    // Days from J2000.0, the day taken in 2001 (a common year: day 288 is 15 October; the sun's place repeats year on
    // year to a few hundredths of a degree).
    const double n = 366.0 + (day_of_year - 1) + (utc_hours - 12.0) / 24.0;
    const double mean_long = DegToRad(std::fmod(280.460 + 0.9856474 * n, 360.0));
    const double g = DegToRad(std::fmod(357.528 + 0.9856003 * n, 360.0));  // mean anomaly
    const double lambda = mean_long + DegToRad(1.915) * std::sin(g) + DegToRad(0.020) * std::sin(2.0 * g);
    const double eps = DegToRad(23.439 - 0.0000004 * n);
    SunPosition s;
    s.declination_rad = std::asin(std::sin(eps) * std::sin(lambda));
    const double ra = std::atan2(std::cos(eps) * std::sin(lambda), std::cos(lambda));
    double eot = mean_long - ra;  // radians; wrap to +-pi
    eot = std::atan2(std::sin(eot), std::cos(eot));
    s.equation_of_time_min = RadToDeg(eot) * 4.0;
    const double solar_time_h = utc_hours + lon_deg / 15.0 + s.equation_of_time_min / 60.0;
    const double hour_angle = DegToRad(15.0 * (solar_time_h - 12.0));
    const double lat = DegToRad(lat_deg);
    const double sin_el = std::sin(lat) * std::sin(s.declination_rad) + std::cos(lat) * std::cos(s.declination_rad) * std::cos(hour_angle);
    s.elevation_rad = std::asin(Clamp(sin_el, -1.0, 1.0));
    // Azimuth from north: atan2 of the east and north parts of the sun's direction.
    const double east = -std::cos(s.declination_rad) * std::sin(hour_angle);
    const double north = std::sin(s.declination_rad) * std::cos(lat) - std::cos(s.declination_rad) * std::sin(lat) * std::cos(hour_angle);
    s.azimuth_rad = std::atan2(east, north);
    if (s.azimuth_rad < 0.0) s.azimuth_rad += kTwoPi;
    return s;
}

// ---------------------------------------------------------------------------------------------- dates (roadmap R7)

inline bool IsLeapYear(int year) { return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0; }

// The day of the year 1-366 of a Gregorian date; 0 for a date that does not exist (30 February, month 13).
inline int DayOfYear(int year, int month, int day) {
    static const int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12 || day < 1) return 0;
    const int in_month = kDays[month - 1] + (month == 2 && IsLeapYear(year) ? 1 : 0);
    if (day > in_month) return 0;
    int doy = day;
    for (int m = 1; m < month; ++m) doy += kDays[m - 1] + (m == 2 && IsLeapYear(year) ? 1 : 0);
    return doy;
}

// The month and day of a year's day 1-366 (the inverse of DayOfYear); false out of the year.
inline bool DateOfDay(int year, int doy, int& month, int& day) {
    const int days = IsLeapYear(year) ? 366 : 365;
    if (doy < 1 || doy > days) return false;
    for (int m = 1; m <= 12; ++m) {
        const int before = DayOfYear(year, m, 1) - 1;
        const int last = m == 12 ? days : DayOfYear(year, m + 1, 1) - 1;
        if (doy <= last) {
            month = m;
            day = doy - before;
            return true;
        }
    }
    return false;
}

// "1985-10-15" -> year 1985, day of the year 288. False for any other form or a date that does not exist.
inline bool ParseIsoDate(const std::string& s, int& year, int& doy) {
    if (s.size() != 10 || s[4] != '-' || s[7] != '-') return false;
    int digits[8] = {};
    const std::size_t at[8] = {0, 1, 2, 3, 5, 6, 8, 9};
    for (std::size_t i = 0; i < 8; ++i) {
        const char c = s[at[i]];
        if (c < '0' || c > '9') return false;
        digits[i] = c - '0';
    }
    const int y = digits[0] * 1000 + digits[1] * 100 + digits[2] * 10 + digits[3];
    const int d = DayOfYear(y, digits[4] * 10 + digits[5], digits[6] * 10 + digits[7]);
    if (d == 0) return false;
    year = y;
    doy = d;
    return true;
}

// The local hour 0-24 at which the sun crosses `elevation_deg` rising (or setting) on a day at a place, the clock
// `utc_offset_h` ahead of UTC. Scans the local day in 120 s steps and bisects to a second; false when it does not cross
// (the polar day or night, or a sun that never reaches that elevation).
inline bool SunCrossing(double lat_deg, double lon_deg, int day_of_year, double utc_offset_h, double elevation_deg, bool rising,
                        double& local_h) {
    const double target = DegToRad(elevation_deg);
    const auto el = [&](double h) { return SunAt(lat_deg, lon_deg, day_of_year, h - utc_offset_h).elevation_rad - target; };
    const double step_h = 120.0 / 3600.0;
    double a = 0.0;
    double ea = el(a);
    for (int i = 1; i <= 720; ++i) {
        const double b = step_h * i;
        const double eb = el(b);
        const bool up = ea < 0.0 && eb >= 0.0;
        const bool down = ea >= 0.0 && eb < 0.0;
        if ((rising && up) || (!rising && down)) {
            double lo = a;
            double hi = b;
            while ((hi - lo) * 3600.0 > 1.0) {
                const double mid = 0.5 * (lo + hi);
                const bool above = el(mid) >= 0.0;
                if (above == rising) {
                    hi = mid;
                } else {
                    lo = mid;
                }
            }
            local_h = 0.5 * (lo + hi);
            return true;
        }
        a = b;
        ea = eb;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------- the moon (roadmap S8)

// The Julian day of a year's day 1-366 at a UTC hour (Meeus 1998, ch. 7, Gregorian calendar).
inline double JulianDay(int year, int day_of_year, double utc_hours) {
    const int y = year - 1;  // 1 January as month 13 of the year before
    const int a = y / 100;
    const int b = 2 - a + a / 4;
    const double jan1 = std::floor(365.25 * (y + 4716)) + std::floor(30.6001 * 14.0) + 1.0 + b - 1524.5;
    return jan1 + (day_of_year - 1) + utc_hours / 24.0;
}

struct MoonPosition {
    double elevation_rad = 0.0;    // topocentric: the parallax taken off (about a degree)
    double azimuth_rad = 0.0;      // true, clockwise from north
    double phase_angle_rad = 0.0;  // the sun-moon-earth angle: 0 full, pi new
    double illuminated = 0.0;      // the lit share of the disc, 0 new to 1 full
};

// The Greenwich mean sidereal time in degrees 0-360 at a Julian day (UT), Meeus 1998 eq. 12.4.
inline double GreenwichSiderealDeg(double jd) {
    const double d = jd - 2451545.0;
    const double t = d / 36525.0;
    double g = std::fmod(280.46061837 + 360.98564736629 * d + 0.000387933 * t * t - t * t * t / 38710000.0, 360.0);
    return g < 0.0 ? g + 360.0 : g;
}

// The local mean sidereal time in degrees 0-360: the right ascension on the meridian (longitude east positive).
inline double LocalSiderealDeg(double jd, double lon_deg) {
    double l = std::fmod(GreenwichSiderealDeg(jd) + lon_deg, 360.0);
    return l < 0.0 ? l + 360.0 : l;
}

// The moon's geocentric place at a Julian day (UT taken for TD: a minute's difference, a hundredth of a degree): the
// Astronomical Almanac's low-precision lunar formulas (ecliptic longitude to about 0.3 deg, latitude 0.2 deg, the
// horizontal parallax), equatorial with the obliquity of J2000 (the Almanac's 0.9175 and 0.3978).
struct MoonEquatorial {
    double ra_rad = 0.0;          // right ascension 0-2pi
    double dec_rad = 0.0;
    double ecl_lon_deg = 0.0;     // ecliptic longitude and latitude, of date
    double ecl_lat_deg = 0.0;
    double parallax_deg = 0.95;   // horizontal parallax
};

inline MoonEquatorial MoonEquatorialAt(double jd) {
    const double t = (jd - 2451545.0) / 36525.0;
    const auto sind = [](double deg) { return std::sin(DegToRad(deg)); };
    const auto cosd = [](double deg) { return std::cos(DegToRad(deg)); };
    const double lambda = 218.32 + 481267.881 * t + 6.29 * sind(135.0 + 477198.87 * t) - 1.27 * sind(259.3 - 413335.36 * t) +
                          0.66 * sind(235.7 + 890534.22 * t) + 0.21 * sind(269.9 + 954397.74 * t) - 0.19 * sind(357.5 + 35999.05 * t) -
                          0.11 * sind(186.5 + 966404.03 * t);
    const double beta = 5.13 * sind(93.3 + 483202.02 * t) + 0.28 * sind(228.2 + 960400.89 * t) - 0.28 * sind(318.3 + 6003.15 * t) -
                        0.17 * sind(217.6 - 407332.21 * t);
    MoonEquatorial q;
    q.parallax_deg = 0.9508 + 0.0518 * cosd(135.0 + 477198.87 * t) + 0.0095 * cosd(259.3 - 413335.36 * t) +
                     0.0078 * cosd(235.7 + 890534.22 * t) + 0.0028 * cosd(269.9 + 954397.74 * t);
    const double l = cosd(beta) * cosd(lambda);
    const double m = 0.9175 * cosd(beta) * sind(lambda) - 0.3978 * sind(beta);
    const double n = 0.3978 * cosd(beta) * sind(lambda) + 0.9175 * sind(beta);
    q.ra_rad = std::atan2(m, l);
    if (q.ra_rad < 0.0) q.ra_rad += kTwoPi;
    q.dec_rad = std::asin(Clamp(n, -1.0, 1.0));
    q.ecl_lon_deg = std::fmod(lambda, 360.0);
    if (q.ecl_lon_deg < 0.0) q.ecl_lon_deg += 360.0;
    q.ecl_lat_deg = beta;
    return q;
}

// The rotation from the horizon frame to the equatorial one (roadmap R8, the night sky): a direction given as its north,
// east and up parts at latitude `lat_deg` under the local sidereal time `lst_deg` becomes x towards right ascension 0
// on the equator, y towards right ascension 6 h, z towards the north celestial pole. Rows of the matrix, each taking
// (north, east, up). Its transpose takes a star's equatorial direction back to the horizon.
struct HorizonToEquatorial {
    Vec3 row_x, row_y, row_z;
    Vec3 ToEquatorial(const Vec3& neu) const { return {Dot(row_x, neu), Dot(row_y, neu), Dot(row_z, neu)}; }
    Vec3 ToHorizon(const Vec3& eq) const { return row_x * eq.x + row_y * eq.y + row_z * eq.z; }
};

inline HorizonToEquatorial HorizonToEquatorialAt(double lat_deg, double lst_deg) {
    const double sp = std::sin(DegToRad(lat_deg)), cp = std::cos(DegToRad(lat_deg));
    const double st = std::sin(DegToRad(lst_deg)), ct = std::cos(DegToRad(lst_deg));
    // The hour angle H = LST - RA: cos(dec) cos(H) = cp up - sp north, cos(dec) sin(H) = -east, sin(dec) = sp up + cp north.
    HorizonToEquatorial m;
    m.row_x = {-sp * ct, -st, cp * ct};
    m.row_y = {-sp * st, ct, cp * st};
    m.row_z = {cp, 0.0, sp};
    return m;
}

// Where the moon stands and how much of it is lit, for a place, a year's day and a UTC hour. The Astronomical Almanac's
// low-precision lunar formulas (MoonEquatorialAt), the sidereal time and the illuminated fraction of Meeus 1998 (ch. 12,
// 48), the phase angle taken as 180 deg less the elongation (good to a few tenths of a degree). Unlike the sun's (the
// year taken as 2001), the moon's place depends on the year: a raid's phase of the moon is its date's.
inline MoonPosition MoonAt(double lat_deg, double lon_deg, int year, int day_of_year, double utc_hours) {
    const double jd = JulianDay(year, day_of_year, utc_hours);
    const double d = jd - 2451545.0;
    const auto sind = [](double deg) { return std::sin(DegToRad(deg)); };
    const auto cosd = [](double deg) { return std::cos(DegToRad(deg)); };
    const MoonEquatorial q = MoonEquatorialAt(jd);
    const double ra = q.ra_rad;
    const double dec = q.dec_rad;
    // The local sidereal time (Meeus 12.4) and the hour angle.
    const double hour_angle = DegToRad(LocalSiderealDeg(jd, lon_deg)) - ra;
    const double lat = DegToRad(lat_deg);
    const double sin_el = std::sin(lat) * std::sin(dec) + std::cos(lat) * std::cos(dec) * std::cos(hour_angle);
    MoonPosition p;
    const double geo_el = std::asin(Clamp(sin_el, -1.0, 1.0));
    p.elevation_rad = geo_el - DegToRad(q.parallax_deg) * std::cos(geo_el);
    const double east = -std::cos(dec) * std::sin(hour_angle);
    const double north = std::sin(dec) * std::cos(lat) - std::cos(dec) * std::sin(lat) * std::cos(hour_angle);
    p.azimuth_rad = std::atan2(east, north);
    if (p.azimuth_rad < 0.0) p.azimuth_rad += kTwoPi;
    // The sun's ecliptic longitude that day (the Almanac's, this time in the real year) and the elongation.
    const double g = 357.528 + 0.9856003 * d;
    const double sun_lambda = 280.460 + 0.9856474 * d + 1.915 * sind(g) + 0.020 * sind(2.0 * g);
    const double cos_elong = Clamp(cosd(q.ecl_lat_deg) * cosd(q.ecl_lon_deg - sun_lambda), -1.0, 1.0);
    p.phase_angle_rad = kPi - std::acos(cos_elong);
    p.illuminated = 0.5 * (1.0 + std::cos(p.phase_angle_rad));
    return p;
}

}  // namespace simcore
