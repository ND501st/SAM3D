#include "simcore/storm.hpp"
#include "simcore/weather_data.hpp"
#include "simcore/nav/movers.hpp"
#include "test_framework.hpp"

namespace {
using namespace simcore;
WeatherPreset Day(const char* id) {
    WeatherPreset p;
    std::string error;
    SC_EXPECT(FindWeatherPreset(SIMCORE_DATA_DIR, id, p, &error));
    return p;
}
SurfaceWeather AtHour(const WeatherPreset& p, double h) {
    SkyClock clock;
    clock.start_local_h = h;
    return SurfaceAt(p, clock, 0.);
}

SC_TEST("surface weather: saturation, cold dawn and evaporating dew") {
    SC_EXPECT_NEAR(surface_detail::SaturationKpa(20.), 2.338, .001);
    const auto p = Day("clear");
    const auto dawn = AtHour(p, 5.);
    const auto noon = AtHour(p, 14.);
    SC_EXPECT(dawn.temperature_c < noon.temperature_c && dawn.humidity_pct > noon.humidity_pct);
    SC_EXPECT(dawn.dew_mmh > 0. && dawn.pavement_mm > noon.pavement_mm);
    SC_EXPECT(noon.evaporation_mmh > dawn.evaporation_mmh && noon.visibility_km > dawn.visibility_km);
    SC_EXPECT_NEAR(noon.visibility_km, p.visibility_km, .01);
    SC_EXPECT_NEAR(AtHour(WeatherPreset{}, 5.).RoadPace(), 1., 1e-9);
}

SC_TEST("surface weather: a shower leaves a film and the soil drains more slowly") {
    const auto p = Day("thunderstorm");
    const auto clear = AtHour(p, 13.), storm = AtHour(p, 16.), after = AtHour(p, 17.5);
    SC_EXPECT_NEAR(storm.rain_mmh, 19., 1e-9);
    SC_EXPECT(storm.cover > clear.cover && storm.wind_factor > clear.wind_factor);
    SC_EXPECT_NEAR(after.rain_mmh, 0., 1e-9);
    SC_EXPECT(after.PavementWet() > 0. && after.SoilWet() > after.PavementWet());
    SC_EXPECT(storm.TrackPace() < storm.RoadPace() && storm.RoadPace() < clear.RoadPace());
    SC_EXPECT(storm.WalkingPace() < clear.WalkingPace() && storm.visibility_km < clear.visibility_km);
    SkyClock clock;
    clock.day_of_year = 287;
    clock.start_local_h = 22.;
    const auto other = SurfaceAt(p, clock, 19.5 * 3600.);
    SC_EXPECT_NEAR(other.soil_mm, after.soil_mm, 1e-10);
    SC_EXPECT_NEAR(other.pavement_mm, after.pavement_mm, 1e-10);
    SC_EXPECT_NEAR(SurfaceAt(p, clock, 7200. - .01).fog, SurfaceAt(p, clock, 7200.).fog, 1e-4);
}

SC_TEST("surface weather: all presets are bounded, partial storm data rejected") {
    std::vector<WeatherPreset> presets;
    std::string error;
    SC_EXPECT(LoadWeatherPresets(SIMCORE_DATA_DIR, presets, &error));
    for (const auto& p : presets) for (int t = 0; t < 96; ++t) {
        const auto w = AtHour(p, t * .25);
        SC_EXPECT(w.humidity_pct > 0. && w.humidity_pct <= 100. && w.dewpoint_c <= w.temperature_c);
        SC_EXPECT(w.SoilWet() >= 0. && w.SoilWet() <= 1. && w.PavementWet() >= 0. && w.PavementWet() <= 1.);
        SC_EXPECT(w.visibility_km > 0. && w.cover >= 0. && w.cover <= 1.);
    }
    SC_EXPECT(!LoadWeatherPresetsJson(R"({"presets":[{"id":"a","name":"bad","source":"sam3d","confidence":"estimate",
        "surface":{"temperature_c":8,"dewpoint_c":6,"visibility_km":12},"cycle":{"range_c":5,"peak_mmh":2}}]})", presets, &error));
    SC_EXPECT(error.find("storm_hour") != std::string::npos);
}

SC_TEST("road weather: carry time across road and track, preserve stops, arrival and rail") {
    nav::Mover m;
    m.mobility = "truck";
    m.route.path = {{0.,0.},{100.,0.},{150.,0.}};
    m.route.stretches = {{"road",nav::Road::Main,"a",100.,10.},{"road",nav::Road::Track,"b",50.,10.}};
    m.route.time_s = 20.;
    m.depart_s = 2.;
    auto train = m;
    train.kind = "train";
    const nav::TravelPace pace{.8,.5,.9};
    nav::Movers::Advance(train, 24., 24., pace);
    SC_EXPECT_NEAR(train.arrived_s, 22., 1e-9);
    nav::Movers::Advance(m, 18.5, 18.5, pace);
    SC_EXPECT_NEAR(m.arc_m, 110., 1e-9);
    m.state = nav::MoverState::Halted;
    m.halt_until_s = 23.;
    nav::Movers::Advance(m, 22., 3.5, pace);
    SC_EXPECT_NEAR(m.arc_m, 110., 1e-9);
    nav::Movers::Advance(m, 42., 20., pace);
    SC_EXPECT_NEAR(m.arrived_s, 39., 1e-9);
    SC_EXPECT_NEAR(m.arc_m, 150., 1e-9);
}
SC_TEST("front: travels downwind, leaves wet roads and repeats at midnight") {
    auto p = Day("thunderstorm");
    p.surface_wind.from_deg = 270.;
    p.surface_wind.speed_mps = 4.;
    SkyClock clock;
    clock.start_local_h = 16.;
    const WeatherSite origin{}, east{36000.,0.}, west{-36000.,0.};
    const auto dry = SurfaceAt(p, clock, -7200., &east);
    SC_EXPECT_NEAR(SurfaceAt(p, clock, -3600., &west).rain_mmh, 19., .001);
    SC_EXPECT_NEAR(SurfaceAt(p, clock, 0., &origin).rain_mmh, 19., .001);
    SC_EXPECT_NEAR(SurfaceAt(p, clock, 3600., &east).rain_mmh, 19., .001);
    SC_EXPECT(SurfaceAt(p, clock, -3600., &east).rain_mmh == 0.);
    SC_EXPECT(SurfaceAt(p, clock, 5400., &origin).SoilWet() > dry.SoilWet());
    p.cycle.storm_hour = 23.95;
    const auto before = SurfaceAt(p, clock, 28799.99, &east);
    const auto after = SurfaceAt(p, clock, 28800., &east);
    SC_EXPECT_NEAR(before.rain_mmh, after.rain_mmh, .001);
    SC_EXPECT_NEAR(before.PavementWet(), after.PavementWet(), .001);
}

SC_TEST("front: shaded river hollow and exposed crest at dawn and noon") {
    const auto p = Day("fair_cumulus");
    const WeatherSite valley{0.,0.,60.,1.,.7}, crest{0.,0.,-60.,0.,0.};
    SkyClock clock;
    clock.start_local_h = 6.;
    const auto low = SurfaceAt(p, clock, 0., &valley);
    const auto high = SurfaceAt(p, clock, 0., &crest);
    SC_EXPECT(low.temperature_c < high.temperature_c && low.fog > high.fog);
    SC_EXPECT(low.visibility_km < high.visibility_km && low.wind_factor < high.wind_factor);
    SC_EXPECT_NEAR(SurfaceAt(p, clock, 21600., &valley).fog, 0., .001);
}

SC_TEST("front: thinning background rain cannot remove all atmospheric extinction") {
    auto p = Day("poor");
    p.rain_mmh = 15.;
    p.visibility_km = 30.;
    const WeatherSite site{1200., -1500.};
    for (int i = 0; i < 96; ++i) {
        const double km = SurfaceAt(p, SkyClock{}, 900. * i, &site).visibility_km;
        SC_EXPECT(km > 0. && km <= 30. / .55 + 1.e-9);
    }
}

SC_TEST("front: distant strikes use rain at the source and delayed thunder") {
    const auto p = Day("thunderstorm");
    const WeatherSite road{9336.77,-6456.55};
    int active = 0, dry = 0;
    SkyClock clock;
    clock.start_local_h = 0.;
    for (int slot = 2100; slot < 2800; ++slot) {
        const auto strike = storm::Nearest(p, slot, road);
        if (!strike.active) continue;
        ++active;
        const WeatherSite site{strike.east_m, strike.north_m};
        SC_EXPECT(SurfaceAt(p, clock, slot * 24., &site).rain_mmh >= 3.999);
        if (SurfaceAt(p, clock, slot * 24., &road).rain_mmh < .1) ++dry;
        SC_EXPECT_NEAR(strike.delay_s * 343., std::hypot(300., strike.distance_m), 1e-6);
        SC_EXPECT(strike.seed == storm::Nearest(p, slot, road).seed);
        SC_EXPECT(!storm::Nearest(Day("fair_cumulus"), slot, road).active);
    }
    SC_EXPECT(active > 5 && dry > 0);
    SC_EXPECT(storm::Flash(-.01) == 0. && storm::Flash(0.) == 1. && storm::Flash(.5) == 0.);
    std::vector<std::int16_t> samples(storm::sample_count);
    storm::Thunder(613u, 1800., samples.data());
    SC_EXPECT(*std::max_element(samples.begin(), samples.end()) > 3000);
    SC_EXPECT(samples.front() == 0 && std::abs(samples.back()) < 10);
}
SC_TEST("rain lattice: east/north UV orientation, different water stores and stable recentering") {
    const auto p = Day("thunderstorm");
    SkyClock clock;
    clock.start_local_h = 15.5;  // the leading edge crosses this window
    const auto flat = [](double e, double n, double& h) {
        h = 100. + e * .01 + n * .02;
        return WeatherSite{e,n};
    };
    storm::WeatherGrid a(1499.,-1499.,false), b(1501.,-1501.,false), lean(1501.,-1501.,true);
    for (auto* window : {&a,&b,&lean}) window->Fill(p,clock,0.,flat);
    const auto sample = a.At(10500.,-4500.);
    const WeatherSite location{10500.,-4500.};
    const auto reference = SurfaceAt(p,clock,0.,&location);
    SC_EXPECT_NEAR(sample.soil,reference.SoilWet(),1e-10);
    SC_EXPECT_NEAR(sample.road,reference.PavementWet(),1e-10);
    SC_EXPECT_NEAR(sample.rain_mmh,lean.At(10500.,-4500.).rain_mmh,1e-10);
    SC_EXPECT_NEAR(a.At(1234.,-472.).height_m,102.9,1e-9);
    double min_road = 1., max_road = 0., greatest_gap = 0.;
    for (const auto& c : a.cells) {
        SC_EXPECT(c.ceiling_m > c.height_m);
        min_road = std::min(min_road,c.road);
        max_road = std::max(max_road,c.road);
        greatest_gap = std::max(greatest_gap,std::abs(c.road - c.soil));
    }
    SC_EXPECT(max_road-min_road > .5 && greatest_gap > .2);
    for (int i = -80; i <= 80; ++i) {
        const auto l = a.At(i*112.,-i*96.), r = b.At(i*112.,-i*96.);
        SC_EXPECT_NEAR(l.road,r.road,1e-10);
        SC_EXPECT_NEAR(l.soil,r.soil,1e-10);
        SC_EXPECT_NEAR(l.rain_mmh,r.rain_mmh,1e-10);
    }
}

SC_TEST("rain lattice: clamp edges and replace the previous storm after a seek") {
    SkyClock clock;
    clock.start_local_h = 15.5;
    storm::WeatherGrid grid(-1500., 1500., true);
    SC_EXPECT_NEAR(grid.east_m,-3000.,1e-10);
    SC_EXPECT_NEAR(grid.north_m,3000.,1e-10);
    const auto terrain = [](double e, double n, double& h) {
        h = 100. + e * .001 + n * .002;
        return WeatherSite{e,n};
    };
    grid.Fill(Day("thunderstorm"),clock,0.,terrain);
    SC_EXPECT_NEAR(grid.At(1.e6,-1.e6).height_m,88.,1e-9);
    SC_EXPECT_NEAR(grid.At(-1.e6,1.e6).height_m,118.,1e-9);
    double rain = 0.;
    for (const auto& cell : grid.cells) rain += cell.rain_mmh;
    SC_EXPECT(rain > 1.);
    grid.Fill(Day("fair_cumulus"),clock,-5400.,terrain);
    SC_EXPECT(grid.cells.size() == 441);
    for (const auto& cell : grid.cells) {
        SC_EXPECT_NEAR(cell.rain_mmh,0.,1e-10);
        SC_EXPECT_NEAR(cell.road,0.,1e-10);
    }
}
}  // namespace
