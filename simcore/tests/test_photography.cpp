#include "simcore/air_war/campaign.hpp"
#include "simcore/air_war/photography.hpp"
#include "test_framework.hpp"

using namespace simcore;
using namespace simcore::airwar;

namespace {
AirWarData PhotoWar(const std::string& faction) {
    AirWarData d;
    std::string error;
    SC_EXPECT(LoadAirWarData(SIMCORE_DATA_DIR, "air_war/theatre_pannonia.json",
                             "air_war/faction_" + faction + ".json", d, &error));
    return d;
}
}

SC_TEST("photography: the optical pass is side looking and constrained by the frame and light") {
    AirWarData d = PhotoWar("nato");
    const auto& rf = *d.faction.Aircraft("rf4c");
    const auto fit = CameraFor(d, rf);
    const Vec3 entry{30000,-6000,9500}, station{30000,0,9500};
    SC_EXPECT(PhotoScore(fit, true, {}, {}, entry, station, false, airwar::Weather::Clear) > 0.9);
    SC_EXPECT(PhotoScore(fit, false, {}, {}, entry, station, false, airwar::Weather::Clear) < 0);
    SC_EXPECT(PhotoScore(fit, true, {}, {}, entry, station, true, airwar::Weather::Clear) < 0);
    SC_EXPECT(PhotoScore(fit, true, {}, {}, entry, station, false, airwar::Weather::Poor) < 0);
    SC_EXPECT(PhotoScore(fit, true, {}, {6000,0,0}, entry, station, false, airwar::Weather::Clear) < 0);
    SC_EXPECT(PhotoScore(fit, true, {}, {}, {36000,0,9500}, station, false, airwar::Weather::Clear) < 0);
    SC_EXPECT(PhotoScore(fit, true, {}, {}, {39000,-6000,9500}, {39000,0,9500}, false, airwar::Weather::Clear) < 0);
    SC_EXPECT(PhotoScore(fit, true, {}, {}, {30000,-6000,1000}, {30000,0,1000}, false, airwar::Weather::Clear) < 0);
    SC_EXPECT(RadarPhoto(d, rf, DayPart::Night, airwar::Weather::Poor));
    SC_EXPECT(!RadarPhoto(d, rf, DayPart::Day, airwar::Weather::Clear));
    d.theatre.year = 1980;
    SC_EXPECT(CameraFor(d, rf).oblique_m == 0 && !RadarPhoto(d, rf, DayPart::Night, airwar::Weather::Clear));
}

SC_TEST("photography: all four factions, conventional and specialist fits") {
    int cameras = 0, infrared = 0, oblique = 0;
    for (const auto* faction : {"nato","warsaw_pact","neutral","rebels"}) {
        AirWarData d = PhotoWar(faction);
        for (const auto& a : d.faction.aircraft) {
            const double clear = GroundSearchChance(d, a, FlightRole::Strike, DayPart::Day, airwar::Weather::Clear);
            SC_EXPECT(GroundSearchChance(d, a, FlightRole::Strike, DayPart::Day, airwar::Weather::Cloudy) < clear);
            SC_EXPECT(GroundSearchChance(d, a, FlightRole::Strike, DayPart::Night, airwar::Weather::Poor) < clear);
            if (a.recce_quality <= 0) continue;
            ++cameras;
            const auto fit = CameraFor(d, a);
            if (fit.oblique_m > 0) ++oblique;
            if (RecceInfrared(d, a)) ++infrared;
            const double dark = ImageLight(d, a, false, false, DayPart::Night, airwar::Weather::Clear);
            SC_EXPECT(dark < 1.0 && dark > 0.0);
            SC_EXPECT(ImageLight(d, a, false, false, DayPart::Night, airwar::Weather::Poor) < dark);
            SC_EXPECT(fit.local_m > 0 && fit.local_m <= 12000);
        }
    }
    SC_EXPECT(cameras == 9 && infrared == 2 && oblique == 2);
}

SC_TEST("photography: radar imagery can be sent at night, no credit for a future overflight") {
    AirWarData d = PhotoWar("nato");
    const auto& rf = *d.faction.Aircraft("rf4c");
    Flight f;
    f.release_index = 1;
    f.route = {{{24000,-6000,0},6500,0,"ip"},{{24000,0,0},6500,0.1,"target"},{{},6500,0.2,"exit"}};
    SC_EXPECT(RoutePhotoScore(CameraFor(d,rf), f, {}, false, airwar::Weather::Clear, false) < 0);
    SC_EXPECT(RoutePhotoScore(CameraFor(d,rf), f, {}, false, airwar::Weather::Clear, true) == 1);
    f.oblique_photo = f.radar_photo = f.image_link = true;
    SC_EXPECT(RoutePhotoScore(MissionCamera(d,rf,true), f, {}, true, airwar::Weather::Poor, false) > 0.9);
    SC_EXPECT(ImageLight(d,rf,true,true,DayPart::Night,airwar::Weather::Poor) > 0.5);
    SC_EXPECT(ImageLight(d,rf,true,false,DayPart::Night,airwar::Weather::Poor) == 0);
    d.legacy_recce = true;
    SC_EXPECT(CameraFor(d,rf).oblique_m == 0 && !RecceInfrared(d,rf));
}

SC_TEST("photography: a radar image can arrive before its carrier is lost on the way home") {
    const auto d = PhotoWar("nato");
    AirCampaign base;
    SC_EXPECT(base.Init(d, 1));
    const auto idx = static_cast<std::size_t>(base.PlayerIndex());
    const auto at = base.Truth()[idx].pos;
    const auto& id = d.theatre.objects[idx].id;
    const auto sam = [&](const char* name) { return base.Truth()[static_cast<std::size_t>(d.theatre.IndexOf(name))].pos; };
    const auto first = sam("kecel_s125"), second = sam("varosd_s75");
    BatteryPosture posture;
    AirStaff staff;
    Rng officers(9);
    staff.Build(d, officers, 0.0);
    int sent = 0, lost_after = 0;
    for (int seed = 1; seed <= 120; ++seed) {
        auto truth = base.Truth();
        Package p;
        p.id = 1;
        p.kind = MissionKind::Recce;
        p.part = DayPart::Night;
        p.target_object = id;
        Flight f;
        f.aircraft = "rf4c";
        f.role = FlightRole::Recce;
        f.profile = Profile::High;
        f.count = 1;
        f.aim_pos = at;
        f.radar_photo = f.oblique_photo = f.image_link = true;
        f.route = {{at + Vec3{24000,-6000,0},6500,0,"ip"}, {at + Vec3{24000,0,0},6500,0.1,"target"},
                   {first,6500,0.2,"egress"}, {second,6500,0.3,"egress"}, {second + Vec3{0,40000,0},6500,0.4,"exit"}};
        f.release_index = 1;
        p.flights = {f};
        Rng rng(static_cast<std::uint64_t>(seed));
        ResolveContext rc;
        rc.data = &d;
        rc.truth = &truth;
        rc.posture = &posture;
        rc.staff = &staff;
        rc.rng = &rng;
        rc.weather = airwar::Weather::Poor;
        const auto result = Resolver().Resolve(p, rc);
        SC_EXPECT(result.recce_seen.empty());
        if (std::find(result.image_reports.begin(), result.image_reports.end(), id) != result.image_reports.end()) {
            ++sent;
            if (!result.losses.empty()) ++lost_after;
        }
    }
    std::printf("    %d radar reports, %d survived loss of the carrier\n", sent, lost_after);
    SC_EXPECT(sent > 0 && sent < 120 && lost_after > 0);
}

SC_TEST("photography: Foxbat collection depends on variant, active flight and slant distance") {
    Flight f;
    f.aircraft = "mig25rb";
    f.count = 1;
    f.role = FlightRole::Recce;
    f.route = {{{-100000,0,0},15000,1,"entry",600},{{100000,0,0},15000,2,"exit",600}};
    SC_EXPECT(RecceIntercept(f,1.5,{},90000));
    SC_EXPECT(!RecceIntercept(f,1.5,{},14000));
    SC_EXPECT(!RecceIntercept(f,1.0,{},90000));
    SC_EXPECT(!RecceIntercept(f,2.1,{100000,0,0},90000));
    f.lost = 1;
    SC_EXPECT(!RecceIntercept(f,1.5,{},90000));
    f.lost = 0;
    f.aircraft = "mig25bm";
    SC_EXPECT(!RecceIntercept(f,1.5,{},90000));
}
