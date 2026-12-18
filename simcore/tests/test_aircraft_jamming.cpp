// Campaign and live EM use the same aircraft equipment and interference envelopes.
#include <cmath>
#include <cstdio>
#include <string>

#include "simcore/air_war/aircraft_jamming.hpp"
#include "simcore/em/world.hpp"
#include "test_framework.hpp"

using namespace simcore;
using namespace simcore::airwar;

namespace {
AirWarData War(const std::string& faction) {
    AirWarData d;
    std::string error;
    const bool ok = LoadAirWarData(SIMCORE_DATA_DIR, "air_war/theatre_pannonia.json",
                                   "air_war/faction_" + faction + ".json", d, &error);
    if (!ok) std::printf("%s\n", error.c_str());
    SC_EXPECT(ok);
    return d;
}

Flight Level(const std::string& aircraft, FlightRole role, double north, double agl) {
    Flight f;
    f.aircraft = aircraft;
    f.role = role;
    f.count = 1;
    f.route = {{{0, north, 0}, agl, 1.0, "entry"}, {{0, north, 0}, agl, 2.0, "exit"}};
    return f;
}
}  // namespace

SC_TEST("aircraft jamming: every faction, assignment, boundary and strength") {
    int support = 0, pods = 0;
    for (const auto* faction : {"nato", "warsaw_pact", "neutral", "rebels"}) {
        AirWarData d = War(faction);
        for (const AircraftType& type : d.faction.aircraft) {
            if (!type.self_jammer_em.empty()) {
                ++pods;
                SC_EXPECT(type.self_jammer_em == "generic_selfscreen_noise_ku");
                CampaignLook own(d, {0, 18000, 1000}, true);
                own.Add(type.self_jammer_em, {0, 18000, 1000}, 1, 0);
                SC_EXPECT(own.Result(type.rcs_m2).loss > 0.0);
                CampaignLook other(d, {0, 18000, 1000}, false);
                other.Add(type.self_jammer_em, {0, 18000, 1000}, 1, 0);
                SC_EXPECT(other.Result(type.rcs_m2).jn == 0.0);
            }
            if (type.standoff_jammer_em.empty()) continue;
            ++support;
            const int idx = d.air_ew.Jammer(type.standoff_jammer_em);
            SC_EXPECT(idx >= 0);
            if (idx < 0) continue;
            const auto& jd = d.air_ew.jammers[static_cast<std::size_t>(idx)];
            const double limit = type.id == "ef111a" ? 160000.0 : 100000.0;
            SC_EXPECT(type.id == "ef111a" || type.id == "yak28pp");
            SC_EXPECT(jd.max_effect_range_m == limit);
            SC_EXPECT(jd.NoiseWeight(limit - 1.0) > 0.0);
            SC_EXPECT(jd.NoiseWeight(limit) == 0.0 && jd.NoiseWeight(limit + 1.0) == 0.0);
            SC_EXPECT_NEAR(jd.NoiseWeight(limit * 0.9), 0.5, 1e-12);
            const auto power = [&](double north) {
                CampaignLook look(d, {0, 20000, 1005}, false);
                look.Add(type.standoff_jammer_em, {0, north, 5.0 + north / 20.0}, 1, 0);
                return look.Result(2.0).jn;
            };
            SC_EXPECT_NEAR(power(30000.0) / power(60000.0), 4.0, 1e-8);
            SC_EXPECT(power(231000.0) == 0.0);
        }
    }
    SC_EXPECT(support == 2 && pods == 7);
}

SC_TEST("aircraft jamming: actual time, slant range, horizon, survivors and attribution") {
    AirWarData d = War("nato");
    const auto* a = d.faction.Aircraft("a10a");
    SC_EXPECT(a != nullptr);
    if (!a) return;
    Package p;
    p.flights = {Level(a->id, FlightRole::Strike, 20000, 1000),
                 Level("ef111a", FlightRole::Jammer, 231000, 6000)};
    const auto sample = [&](double h) { return PassInterference(d, p, 0, *a, {}, h); };
    SC_EXPECT(sample(1.5).loss == 0.0);
    p.flights.push_back(Level("ef111a", FlightRole::Jammer, 60000, 3000));
    Flight& j = p.flights.back();
    j.route[0].t_h = 1.25;
    j.route[1].t_h = 1.75;
    j.route[1].pos.y = 100000.0;
    j.route[1].agl_m = 5000.0;
    const auto mid = sample(1.5);
    SC_EXPECT(mid.flight == 2 && mid.loss > 0.0 && mid.loss < 1.0);
    SC_EXPECT_NEAR(mid.range_m, std::hypot(80000.0, 3995.0), 1e-6);
    SC_EXPECT(sample(1.24).jn == 0 && sample(1.75).jn == 0);
    j.lost = 1;
    SC_EXPECT(sample(1.5).jn == 0);
    j.lost = 0;
    j.aborted = true;
    SC_EXPECT(sample(1.5).jn == 0);
    j = Level("ef111a", FlightRole::Jammer, 159990, 6000);
    SC_EXPECT(sample(1.5).jn == 0);
    j = Level("ef111a", FlightRole::Jammer, 80000, 30);
    SC_EXPECT(sample(1.5).jn == 0);
    j = Level("f16a", FlightRole::Jammer, 20000, 1000);
    SC_EXPECT(sample(1.5).jn == 0);
    d.legacy_package_jamming = true;
    SC_EXPECT(sample(1.5).loss == 1.0);
}

SC_TEST("aircraft jamming: power scales, sources sum, stronger echoes burn through") {
    AirWarData d = War("nato");
    const auto* a = d.faction.Aircraft("a10a");
    SC_EXPECT(a != nullptr);
    if (!a) return;
    Package p;
    p.flights = {Level(a->id, FlightRole::Strike, 20000, 1005),
                 Level("ef111a", FlightRole::Jammer, 80000, 4005)};
    const auto sample = [&]() { return PassInterference(d, p, 0, *a, {}, 1.5); };
    auto& tx = d.air_ew.jammers.at(static_cast<std::size_t>(d.air_ew.Jammer("nato_alq99_band8"))).emitter;
    const auto full = sample();
    SC_EXPECT(full.jn > 0.0 && full.loss > 0.0);
    tx.peak_power_w *= 0.5;
    const auto half = sample();
    SC_EXPECT_NEAR(half.jn * 2.0, full.jn, 1e-7);
    SC_EXPECT(half.loss < full.loss);
    p.flights.push_back(p.flights[1]);
    SC_EXPECT_NEAR(sample().loss, full.loss, 1e-12);
    p.flights[0] = Level(a->id, FlightRole::Strike, 2000, 105);
    const auto close = sample();
    SC_EXPECT_NEAR(close.jn, full.jn, 1e-7);
    SC_EXPECT(close.loss < 0.01 && close.loss < full.loss);
    tx.peak_power_w = 0.0;
    SC_EXPECT(sample().loss == 0.0);
    std::printf("    Simulated search Pd reduction: 20 km %.5f, 2 km %.5f\n", full.loss, close.loss);
}

SC_TEST("aircraft jamming: live receiver excludes distant Raven even with another source in its beam") {
    const AirWarData d = War("nato");
    em::EmWorld w(GeoPoint::FromDegrees(49.5, 17.0, 0.0), nullptr, 12);
    SC_EXPECT(w.SetLibrary(d.air_ew));
    const int site = w.AddGroundPlatform("site", em::Side::Red, 0, 0, 5.0);
    auto source = [&](double north) {
        em::Platform p;
        p.kind = em::PlatformKind::FixedWing;
        p.side = em::Side::Blue;
        p.position = {0, north, 6000.0 - north * north / (2.0 * wgs84::kMeanRadius)};
        const int id = w.AddJammer(w.AddPlatform(p), "nato_alq99_band8", true);
        auto* j = w.Scene().FindJammer(id);
        j->aim_at_point = true;
        j->aim_point = w.Scene().FindPlatform(site)->position;
        return id;
    };
    const int distant = source(240000.0), local = source(60000.0);
    w.Step(0.1);
    auto& scene = w.Scene();
    const auto& rx = *scene.FindPlatform(site);
    const auto& rd = scene.lib.radars.at(static_cast<std::size_t>(scene.lib.Radar("generic_search_c")));
    const auto noise = [&](int id) {
        return em::OneNoiseJammerToNoise(scene, *scene.FindJammer(id), rx, rd.emitter.antenna,
                                          0, 0.1, 6e9, rd.RxBandwidthHz(), rd.noise_figure_db, 0, nullptr);
    };
    SC_EXPECT(noise(distant) == 0.0 && noise(local) > 0.0);
    scene.FindJammer(local)->on = false;
    SC_EXPECT(em::NoiseJammingToNoise(scene, rx, rd.emitter.antenna, 0, 0.1, 6e9,
                                      rd.RxBandwidthHz(), rd.noise_figure_db) == 0.0);
}
