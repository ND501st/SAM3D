#include <cmath>
#include "simcore/air_war/unit_moves.hpp"
#include "simcore/ground_war/session_units.hpp"
#include "simcore/nav/driving.hpp"
#include "test_framework.hpp"

using namespace simcore;

SC_TEST("driving: stop before reversing, correct steering sign and centring, bounded speed, brake holds") {
    nav::RoadDriver car;
    double e = 0., n = 0., hd = 0.;
    auto press = [&](int ticks, double throttle, double steer, bool brake = false) {
        for (int i = 0; i < ticks; ++i) {
            const double before = car.speed_mps;
            car.Advance(e, n, hd, .05, {throttle, steer, brake}, {});
            SC_EXPECT(std::abs(car.speed_mps - before) <= .250001);
            SC_EXPECT(before * car.speed_mps >= 0.);
        }
    };
    press(20, 0., 1.);
    SC_EXPECT(e == 0. && n == 0. && hd == 0. && car.steer_rad > 0.);
    press(40, 1., 1.);
    SC_EXPECT(e > 0. && n > 0. && hd > 0. && hd < 45.);
    while (car.speed_mps > 0.) press(1, -1., 1.);
    const double stop = hd;
    press(4, -1., 1.);
    SC_EXPECT(car.speed_mps == 0. && hd == stop);
    press(16, -1., 1.);
    SC_EXPECT(car.speed_mps < 0. && hd < stop);
    press(150, -1., 0.);
    SC_EXPECT_NEAR(car.speed_mps, -19.4 * .30, 1e-6);
    SC_EXPECT(car.steer_rad == 0.);
    press(30, 1., 0., true);
    const double halt = n;
    press(20, 1., 1., true);
    SC_EXPECT(n == halt && car.speed_mps == 0.);
}

SC_TEST("driving: fixed inputs repeated at 30, 60 and 144 render frames per second") {
    auto run = [](int fps) {
        double hd = 352., e = 0., n = 0.;
        nav::RoadDriver car;
        int step = 0;
        for (int frame = 1; frame <= fps * 12; ++frame) {
            while (step < frame * 20 / fps) {
                car.Advance(e, n, hd, .05, {step < 130 ? 1. : -1., step < 75 ? .45 : -.22, false}, {});
                ++step;
            }
        }
        return Vec3{e, n, hd};
    };
    SC_EXPECT_NEAR((run(30) - run(60)).Length(), 0., 1e-12);
    SC_EXPECT_NEAR((run(144) - run(60)).Length(), 0., 1e-12);
}

SC_TEST("driving: timetable follows the bend and parks exactly at the scheduled time") {
    airwar::UnitMove m;
    m.from = {0., 0., 0.};
    m.to = {100., 100., 0.};
    m.depart_h = 1.;
    m.arrive_h = 3.;
    m.AddPoint(m.from);
    m.AddPoint({0., 100., 0.});
    m.AddPoint({0., 100., 0.});
    m.AddPoint(m.to);
    double hd = 27.;
    SC_EXPECT(m.AtHour(.5, hd).Length() == 0. && hd == 27.);
    SC_EXPECT_NEAR(m.AtHour(1.5, hd).y, 50., 1e-6);
    SC_EXPECT_NEAR(hd, 0., 1e-6);
    SC_EXPECT_NEAR(m.AtHour(2., hd).y, 100., 1e-6);
    SC_EXPECT_NEAR(hd, 45., 1e-6);
    SC_EXPECT_NEAR(m.AtHour(2.5, hd).x, 50., 1e-6);
    SC_EXPECT_NEAR(hd, 90., 1e-6);
    SC_EXPECT(m.AtHour(1.01, hd).y < .1);
    SC_EXPECT(m.AtHour(2.99, hd).x > 99.9);
    SC_EXPECT_NEAR((m.AtHour(3.5, hd) - m.to).Length(), 0., 1e-6);
}

SC_TEST("driving: direct by army, regiment or column, preserve formation, opposition and queue on a second turn") {
    using namespace groundwar;
    GroundWarData data;
    auto& tree = data.ours.oob;
    for (const auto& id : {"army", "reg-a", "reg-b"}) {
        command::OobUnit u;
        u.id = id;
        if (u.id != "army") u.parent = "army";
        tree.units.push_back(u);
    }
    nav::SessionNav world;
    SessionUnits groups;
    groups.Start(data);
    std::vector<U2Unit> units;
    for (int i = 0; i < 4; ++i) {
        U2Unit u;
        u.id = std::to_string(i);
        u.regiment = i == 2 ? "reg-b" : "reg-a";
        u.side = i == 3 ? Side::Enemy : Side::Ours;
        u.place = Vec3{100. * i, 0., 0.};
        u.along = {1., 0., 0.};
        u.vehicles = 4;
        u.model = "truck";
        units.push_back(u);
    }
    groups.Apply(units, world, 0.);
    auto& movers = world.GetMovers();
    auto* lead = movers.Find("0");
    SC_EXPECT(lead && movers.Find("3"));
    if (!lead) return;
    const double spacing = lead->spacing_m;
    double angle = 0.;
    const auto initial = nav::QueuedPoint(*lead, lead->arc_m - 2. * spacing, angle);
    SC_EXPECT(groups.Direct("army", Side::Ours, tree, {100., 500., 0.}, world, 1.) == 3);
    SC_EXPECT(movers.Find("3")->state == nav::MoverState::Arrived);
    SC_EXPECT_NEAR(movers.Find("2")->route.path.back().east_m - lead->route.path.back().east_m, 200., 1e-6);
    SC_EXPECT_NEAR(nav::QueuedPoint(*lead, -2. * spacing, angle).east_m, initial.east_m, 1e-6);
    lead->arc_m = .5 * spacing;
    const auto was = nav::QueuedPoint(*lead, nav::DisplayArc(*lead) - 2. * spacing, angle);
    SC_EXPECT(groups.Direct("reg-a", Side::Ours, tree, {800., 50., 0.}, world, 2.) == 2);
    const auto now = nav::QueuedPoint(*lead, -2. * spacing, angle);
    SC_EXPECT_NEAR(std::hypot(was.east_m - now.east_m, was.north_m - now.north_m), 0., 1e-6);
    SC_EXPECT(groups.Direct("0", Side::Ours, tree, {1000., 40., 0.}, world, 3.) == 1);
    SC_EXPECT_NEAR(lead->route.path.back().east_m, 1000., 1e-6);
    SC_EXPECT(movers.Find("1")->depart_s == 2. && movers.Find("2")->depart_s == 1.);
    SC_EXPECT(groups.Direct("unknown", Side::Ours, tree, {}, world, 4.) == 0);
}

SC_TEST("driving: the rear axle has zero lateral travel in a steady turn in either direction") {
    for (double v : {-3., 3.}) {
        nav::RoadDriver car;
        nav::DriveLimits lim;
        double e = 0., n = 0., hd = 0.;
        car.speed_mps = v;
        car.steer_rad = .25;
        car.Advance(e, n, hd, .05, {v / 3., .45, false}, lim);
        const double angle = hd * .017453292519943295;
        const double de = e - lim.rear_offset_m * std::sin(angle);
        const double dn = n + lim.rear_offset_m * (1. - std::cos(angle));
        SC_EXPECT_NEAR(de * std::cos(.5 * angle) - dn * std::sin(.5 * angle), 0., 1e-7);
        SC_EXPECT(dn * v > 0.);
    }
}
