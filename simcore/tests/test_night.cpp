// The night (roadmap R8): the stars' clock and the moon's place against published ephemerides (simcore/solar.hpp,
// simcore/light.hpp), and the crew's hand torches (simcore/crew_torch.hpp): when a crewman lights his, what it lights,
// and what an enemy pilot may see of it (air_war/perception_feed.hpp).
//
// The published values are J. Meeus, Astronomical Algorithms, 2nd ed. (Willmann-Bell, 1998): example 12.a (the mean
// sidereal time at Greenwich on 1987 April 10 at 0h UT is 13h 10m 46.3668s), example 12.b (at 19h 21m 00s UT the same
// day, 8h 34m 57.0896s) and example 47.a (the moon on 1992 April 12 at 0h TD: apparent right ascension 134.688470 deg,
// declination 13.768368 deg, ecliptic longitude 133.162655 deg, latitude -3.229126 deg, equatorial horizontal parallax
// 0.991990 deg).
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "simcore/air_war/perception_feed.hpp"
#include "simcore/crew_torch.hpp"
#include "simcore/light.hpp"
#include "simcore/solar.hpp"
#include "test_framework.hpp"

using namespace simcore;

namespace {

double HmsToDeg(int h, int m, double s) { return 15.0 * (h + m / 60.0 + s / 3600.0); }

double AngleDiffDeg(double a, double b) {
    double d = std::fmod(a - b, 360.0);
    if (d > 180.0) d -= 360.0;
    if (d < -180.0) d += 360.0;
    return std::fabs(d);
}

}  // namespace

SC_TEST("night (R8): the sidereal time against Meeus's examples 12.a and 12.b") {
    // 1987 April 10 is day 100 of a common year.
    SC_EXPECT(DayOfYear(1987, 4, 10) == 100);
    const double jd0 = JulianDay(1987, 100, 0.0);
    SC_EXPECT_NEAR(jd0, 2446895.5, 1e-9);
    SC_EXPECT_NEAR(GreenwichSiderealDeg(jd0), HmsToDeg(13, 10, 46.3668), 1e-5);
    const double jd1 = JulianDay(1987, 100, 19.0 + 21.0 / 60.0);
    SC_EXPECT_NEAR(GreenwichSiderealDeg(jd1), HmsToDeg(8, 34, 57.0896), 1e-5);
    // The local time is the Greenwich time plus the longitude, wrapped.
    SC_EXPECT_NEAR(LocalSiderealDeg(jd1, 19.7), HmsToDeg(8, 34, 57.0896) + 19.7, 1e-5);
    SC_EXPECT(LocalSiderealDeg(jd1, -170.0) >= 0.0);
}

SC_TEST("night (R8): the moon's place against Meeus's example 47.a, to the low-precision formulas' few tenths") {
    SC_EXPECT(DayOfYear(1992, 4, 12) == 103);
    const MoonEquatorial q = MoonEquatorialAt(JulianDay(1992, 103, 0.0));
    std::printf("    1992 Apr 12 0h: RA %.3f deg (134.688), dec %.3f (13.768), lon %.3f (133.163), lat %.3f (-3.229), parallax %.4f (0.9920)\n",
                RadToDeg(q.ra_rad), RadToDeg(q.dec_rad), q.ecl_lon_deg, q.ecl_lat_deg, q.parallax_deg);
    SC_EXPECT(AngleDiffDeg(q.ecl_lon_deg, 133.162655) < 0.3);
    SC_EXPECT(std::fabs(q.ecl_lat_deg - -3.229126) < 0.2);
    SC_EXPECT(AngleDiffDeg(RadToDeg(q.ra_rad), 134.688470) < 0.35);
    SC_EXPECT(std::fabs(RadToDeg(q.dec_rad) - 13.768368) < 0.25);
    SC_EXPECT(std::fabs(q.parallax_deg - 0.991990) < 0.005);
}

SC_TEST("night (R8): the horizon-to-equator rotation: the zenith, the north point and the moon's own horizon place") {
    const double lat = 46.9, lst = 123.4;
    const HorizonToEquatorial m = HorizonToEquatorialAt(lat, lst);
    // A rotation: rows of unit length, square to each other.
    SC_EXPECT_NEAR(m.row_x.Length(), 1.0, 1e-12);
    SC_EXPECT_NEAR(m.row_y.Length(), 1.0, 1e-12);
    SC_EXPECT_NEAR(m.row_z.Length(), 1.0, 1e-12);
    SC_EXPECT_NEAR(Dot(m.row_x, m.row_y), 0.0, 1e-12);
    SC_EXPECT_NEAR(Dot(m.row_x, m.row_z), 0.0, 1e-12);
    // The zenith's right ascension is the local sidereal time, its declination the latitude.
    const Vec3 zen = m.ToEquatorial({0.0, 0.0, 1.0});
    SC_EXPECT_NEAR(RadToDeg(std::asin(zen.z)), lat, 1e-9);
    SC_EXPECT(AngleDiffDeg(RadToDeg(std::atan2(zen.y, zen.x)), lst) < 1e-9);
    // The north point of the horizon lies under the pole: declination 90 - latitude, twelve hours from the zenith.
    const Vec3 north = m.ToEquatorial({1.0, 0.0, 0.0});
    SC_EXPECT_NEAR(RadToDeg(std::asin(north.z)), 90.0 - lat, 1e-9);
    SC_EXPECT(AngleDiffDeg(RadToDeg(std::atan2(north.y, north.x)), lst + 180.0) < 1e-9);
    // The pole stands due north at the latitude's height; the way back is the transpose.
    const Vec3 pole = m.ToHorizon({0.0, 0.0, 1.0});
    SC_EXPECT_NEAR(pole.x, std::cos(DegToRad(lat)), 1e-12);
    SC_EXPECT_NEAR(pole.y, 0.0, 1e-12);
    SC_EXPECT_NEAR(pole.z, std::sin(DegToRad(lat)), 1e-12);
    // The moon's equatorial place turned to the horizon agrees with MoonAt's (geocentric: the parallax put back).
    const int doy = DayOfYear(1985, 10, 29);  // the night after the eclipse of 28 October 1985: a full moon over Kesmark
    const double utc = 22.0;
    const double jd = JulianDay(1985, doy, utc);
    const MoonEquatorial q = MoonEquatorialAt(jd);
    const Vec3 eq{std::cos(q.dec_rad) * std::cos(q.ra_rad), std::cos(q.dec_rad) * std::sin(q.ra_rad), std::sin(q.dec_rad)};
    const Vec3 h = HorizonToEquatorialAt(lat, LocalSiderealDeg(jd, 19.7)).ToHorizon(eq);
    const MoonPosition p = MoonAt(lat, 19.7, 1985, doy, utc);
    const double geo_el = std::asin(h.z);
    const double topo_el = geo_el - DegToRad(q.parallax_deg) * std::cos(geo_el);
    std::printf("    29 Oct 1985 23:00 local: the moon %.1f deg up, %.0f deg azimuth, %.3f lit\n", RadToDeg(p.elevation_rad),
                RadToDeg(p.azimuth_rad), p.illuminated);
    SC_EXPECT_NEAR(topo_el, p.elevation_rad, 1e-9);
    SC_EXPECT(AngleDiffDeg(RadToDeg(std::atan2(h.y, h.x)), RadToDeg(p.azimuth_rad)) < 1e-6);
    SC_EXPECT(p.illuminated > 0.97);
    SC_EXPECT(p.elevation_rad > DegToRad(20.0));
}

SC_TEST("night (R8): the sky clock's sidereal time follows the session's seconds, a sidereal day a little short of 24 h") {
    SkyClock c;
    c.day_of_year = 288;
    c.year = 1985;
    c.start_local_h = 22.0;
    c.utc_offset_h = 1.0;
    const double l0 = c.LocalSiderealDegAtSession(0.0);
    SC_EXPECT_NEAR(l0, LocalSiderealDeg(JulianDay(1985, 288, 21.0), c.lon_deg), 1e-9);
    // An hour of clock time turns the stars 15.041 deg; past midnight the date rolls on and the turn is the same.
    const double l1 = c.LocalSiderealDegAtSession(3600.0);
    const double l3 = c.LocalSiderealDegAtSession(3.0 * 3600.0);
    SC_EXPECT_NEAR(AngleDiffDeg(l1, l0), 15.0410686, 1e-4);
    SC_EXPECT_NEAR(AngleDiffDeg(l3, l0), 3.0 * 15.0410686, 1e-4);
    SC_EXPECT(c.YearAt(3.0 * 3600.0) == 1985);
    SkyClock eve = c;
    eve.day_of_year = 365;
    SC_EXPECT(eve.YearAt(3.0 * 3600.0) == 1986);
    SC_EXPECT_NEAR(eve.JulianDayAtSession(3.0 * 3600.0), JulianDay(1986, 1, 0.0), 1e-9);
}

// ---------------------------------------------------------------------------------------------- the crew's torches

namespace {

const std::string kNightData = SIMCORE_DATA_DIR;

class NightFlat : public Terrain {
public:
    double HeightAt(double, double) const override { return 0.0; }
};

MoverView Body(const std::string& station, BodyPlace place, bool inside) {
    MoverView v;
    v.station = station;
    v.place = place;
    v.inside = inside;
    v.feet_enu = Vec3{10.0, 20.0, 0.0};
    v.heading_rad = 0.5 * kPi;  // facing east
    return v;
}

SunLight DarkNight() {
    SunLight l;
    l.sun_elevation_deg = -30.0;
    l.night_share = 1.0;
    l.daylight = false;
    l.dark = true;
    l.phase = LightPhase::Night;
    return l;
}

// A pilot flying north at `alt_m`, `back_m` south of a torch on the ground at the origin, for 20 s: does he see a light?
bool PilotSeesTorch(double seen_range_m, double back_m, double alt_m, bool night) {
    NightFlat flat;
    LocalFrame frame;
    airwar::EnvIn env;
    env.terrain = &flat;
    env.frame = &frame;
    env.visibility_m = 20000.0;
    if (night) {
        env.light = DarkNight();
    } else {
        env.light.sun_elevation_deg = 35.0;
        env.light.daylight = true;
    }
    airwar::PerceptionFeed feed(airwar::PerceptionData(), 7);
    airwar::ObserverIn ob;
    ob.id = "pilot";
    ob.key = airwar::ObjectKeyOf("pilot");
    ob.side = 1;
    ob.pos = Vec3{0.0, -back_m, alt_m};
    ob.vel = Vec3{0.0, 1.0, 0.0};  // all but holding still: the range stays the one asked
    ob.alt_m = alt_m;
    ob.agl_m = alt_m;
    for (double t = 0.0; t < 20.0; t += 0.5) {
        feed.Torch("osa/crew_chief", Vec3{0.0, 0.0, 0.9}, t, seen_range_m);
        if (feed.hub.Due(ob.key, t)) feed.hub.Tick(ob, env, t, {}, {}, nullptr);
    }
    return feed.hub.Holds(ob.key, airwar::SightKind::Light, 20.0, 1e9);
}

}  // namespace

SC_TEST("night (R8): the torch's data loads and its ranges follow Allard's law at the ICAO night threshold") {
    TorchDef d;
    std::string e;
    SC_EXPECT(LoadTorchDef(kNightData, "crew/torch.json", d, &e));
    if (!e.empty()) std::printf("    %s\n", e.c_str());
    SC_EXPECT(d.model == "КСФ-1");
    SC_EXPECT(d.discipline_filter == "blue");
    SC_EXPECT(d.Filter("white") != nullptr && d.Filter("blue") != nullptr && d.Filter("red") != nullptr && d.Filter("green") != nullptr);
    SC_EXPECT_NEAR(d.night_threshold_lux, 8e-7, 1e-12);
    // In a vacuum the range is the square root of the intensity over the threshold: 1 cd at 1e-6 lx, 1000 m.
    SC_EXPECT_NEAR(AllardRangeM(1.0, 1e-6, 0.0), 1000.0, 0.01);
    // The white torch's seen intensity was derived from the Soviet books' 2 km at night through 20 km visibility: by
    // hand 8e-7 x 2000^2 / exp(-3.912 x 0.1) = 4.73 cd, so it comes back to 2 km (to the rounding of 4.7).
    const double white = TorchSeenRangeM(d, *d.Filter("white"), 20000.0);
    const double blue = TorchSeenRangeM(d, *d.Filter("blue"), 20000.0);
    const double red = TorchSeenRangeM(d, *d.Filter("red"), 20000.0);
    std::printf("    seen at night through 20 km visibility: white %.0f m, red %.0f m, blue %.0f m\n", white, red, blue);
    SC_EXPECT(white > 1950.0 && white < 2050.0);
    // Blue passes 6 %: 0.282 cd, sqrt(0.282 / 8e-7) = 594 m in a vacuum, about 560 m through the air.
    SC_EXPECT(blue > 540.0 && blue < 580.0);
    SC_EXPECT(red > blue && red < white);
    // Haze shortens it.
    SC_EXPECT(TorchSeenRangeM(d, *d.Filter("white"), 3000.0) < 0.8 * white);
    // The spot a few steps ahead: lit far more than a full moon's 0.25 lux, blue or not.
    SC_EXPECT(TorchSpotLux(d, *d.Filter("blue"), 0.9) > 0.25);
}

SC_TEST("night (R8): an NPC lights his torch out of the vehicle in the dark, blue; the player's is his own switch") {
    TorchDef d;
    SC_EXPECT(LoadTorchDef(kNightData, "crew/torch.json", d));
    CrewTorches torches(d);
    torches.SetPlayerStation("operator");
    std::vector<MoverView> bodies = {Body("crew_chief", BodyPlace::Ground, false), Body("driver", BodyPlace::Seated, true),
                                     Body("gunner", BodyPlace::Hatch, false), Body("operator", BodyPlace::Ground, false)};
    torches.Update(bodies, DarkNight());
    SC_EXPECT(torches.Of("crew_chief")->on);
    SC_EXPECT(torches.Of("crew_chief")->filter == "blue");
    SC_EXPECT(!torches.Of("driver")->on);
    SC_EXPECT(!torches.Of("gunner")->on);       // in a hatch: the vehicle's lamps at hand
    SC_EXPECT(!torches.Of("operator")->on);     // the player's: not switched on yet
    SC_EXPECT(torches.LitCount() == 1);
    // The hand at his right side, in front of him: facing east, a little east and south of his feet, at the hip.
    const TorchState* chief = torches.Of("crew_chief");
    SC_EXPECT_NEAR(chief->hand_enu.x, 10.25, 1e-9);
    SC_EXPECT_NEAR(chief->hand_enu.y, 19.8, 1e-9);
    SC_EXPECT_NEAR(chief->hand_enu.z, 0.9, 1e-9);
    // The player switches his on; it lights out here, and goes out as he climbs back in.
    SC_EXPECT(torches.TogglePlayer());
    torches.Update(bodies, DarkNight());
    SC_EXPECT(torches.Of("operator")->on && torches.Of("operator")->player);
    SC_EXPECT(torches.CyclePlayerFilter() == "red");  // white, blue, red, green: from blue the next
    torches.Update(bodies, DarkNight());
    SC_EXPECT(torches.Of("operator")->filter == "red");
    bodies[3] = Body("operator", BodyPlace::Seated, true);
    torches.Update(bodies, DarkNight());
    SC_EXPECT(!torches.Of("operator")->on);
    // By day no NPC lights one.
    SunLight day;
    torches.Update(bodies, day);
    SC_EXPECT(!torches.Of("crew_chief")->on);
}

SC_TEST("night (R8): a pilot sees a white torch at 1.5 km by night, a blue one only inside 600 m, and neither by day") {
    TorchDef d;
    SC_EXPECT(LoadTorchDef(kNightData, "crew/torch.json", d));
    const double white = TorchSeenRangeM(d, *d.Filter("white"), 20000.0);
    const double blue = TorchSeenRangeM(d, *d.Filter("blue"), 20000.0);
    SC_EXPECT(PilotSeesTorch(white, 1500.0, 300.0, true));
    SC_EXPECT(!PilotSeesTorch(blue, 1500.0, 300.0, true));
    SC_EXPECT(PilotSeesTorch(blue, 350.0, 250.0, true));
    SC_EXPECT(!PilotSeesTorch(white, 1500.0, 300.0, false));
    SC_EXPECT(!PilotSeesTorch(0.0, 350.0, 250.0, true));  // out: nothing recorded
}
