// The player's two outcomes, measured (roadmap 14.6, first form): simcore/campaign/outcomes.hpp.
#include <cstdio>
#include <string>
#include <vector>

#include "simcore/air_war.hpp"
#include "simcore/campaign/mission_session.hpp"
#include "simcore/campaign/outcomes.hpp"
#include "test_framework.hpp"

using namespace simcore;

namespace {

const std::string kData = SIMCORE_DATA_DIR;

airwar::Flight MakeFlight(airwar::FlightRole role, int count) {
    airwar::Flight f;
    f.role = role;
    f.count = count;
    return f;
}

}  // namespace

SC_TEST("outcomes (14.6): a package's ledger: what it brought, what the battery downed, the releases it prevented") {
    // A strike on the bridge with suppression and a jammer: four flights, three of them to release in the session.
    airwar::Package p;
    p.id = 7;
    p.name = "201 80";
    p.kind = airwar::MissionKind::Strike;
    p.target_label = "road bridge near Kesmark";
    p.target_object = "kesmark_road_bridge";
    p.flights = {MakeFlight(airwar::FlightRole::Strike, 4), MakeFlight(airwar::FlightRole::Strike, 2), MakeFlight(airwar::FlightRole::Sead, 2),
                 MakeFlight(airwar::FlightRole::Jammer, 1), MakeFlight(airwar::FlightRole::Dead, 2)};
    p.rationale = {"SEAD: 2 aircraft for 1 radar threat(s) believed on the route"};
    airwar::PackageOutcome o;
    o.package_id = 7;
    o.arms_fired = 3;
    // Flight 1 lost both to the battery before its release; flight 4 lost one to a neighbour and broke away; flight 0
    // released on the bridge.
    o.losses = {{1, "osa_21", Vec3(), false, false}, {1, "osa_21", Vec3(), false, false}, {4, "zu23_bridges", Vec3(), false, false}};
    o.released_flights = {0};
    o.aborted_flights = {4};
    o.damage = {{"kesmark_road_bridge", 0.25}};
    const campaign::PackageLedger l = campaign::LedgerOf(p, o, {0, 1, 4}, "osa_21");
    SC_EXPECT(l.id == 7 && l.kind == "strike" && !l.against_battery);
    SC_EXPECT(l.aircraft == 11 && l.sead == 2 && l.jammers == 1 && l.decoys == 0);
    SC_EXPECT(l.arms_fired == 3 && l.downed_by_battery == 2 && l.downed_by_others == 1);
    SC_EXPECT(l.release_flights == 3 && l.released == 1 && l.prevented_downed == 1 && l.prevented_broke_away == 1 && l.Prevented() == 2);
    SC_EXPECT(l.why.size() == 1);
    // A DEAD package on the battery itself is against it.
    airwar::Package dead = p;
    dead.kind = airwar::MissionKind::Dead;
    dead.target_object = "osa_21";
    SC_EXPECT(campaign::LedgerOf(dead, o, {}, "osa_21").against_battery);

    // The covered bridge: two hours ready over it, the second at half working after the hit.
    campaign::OutcomeLedger led;
    led.Cover("kesmark_bridges", "kesmark_road_bridge", "Kesmark bridges", 1.0);
    led.Cover("kesmark_bridges", "kesmark_road_bridge", "again", 0.5);  // once per place
    led.Covered("kesmark_bridges", 3600.0, 1.0);
    led.Played(p, o, {0, 1, 4}, "osa_21");
    led.Covered("kesmark_bridges", 3600.0, 0.5);
    const campaign::CoveredAsset* a = led.Find("kesmark_bridges");
    SC_EXPECT(a != nullptr && led.Assets().size() == 1);
    if (a == nullptr) return;
    SC_EXPECT_NEAR(a->covered_h, 2.0, 1e-9);
    SC_EXPECT_NEAR(a->working_h, 1.5, 1e-9);
    SC_EXPECT(a->hits == 1 && a->releases_prevented == 2);
    SC_EXPECT_NEAR(a->damage, 0.25, 1e-9);
    SC_EXPECT_NEAR(a->function_now, 0.5, 1e-9);
    const std::string text = led.Text();
    SC_EXPECT(text.find("Assets kept") != std::string::npos && text.find("Freedom of action denied") != std::string::npos);
    SC_EXPECT(text.find("2 shot down by the battery") != std::string::npos && text.find("its reason: SEAD") != std::string::npos);
    SC_EXPECT(text.find(" destroys ") == std::string::npos);  // the mission bridge's word for a kill stays the log's
}

SC_TEST("outcomes (14.6): a rebuild under cover: the hours covered while the object was down, and its coming back in use while covered") {
    campaign::OutcomeLedger l;
    l.SetInUseAt(0.5);
    l.Cover("kesmark_bridges", "kesmark_road_bridge", "the Kesmark bridges", 0.0);
    l.Covered("kesmark_bridges", 3600.0, 0.1);
    l.Covered("kesmark_bridges", 1800.0, 0.4);
    l.Seen("kesmark_bridges", 0.4);
    l.Covered("kesmark_bridges", 1800.0, 0.6);  // back in use with the battery ready over it
    l.Covered("kesmark_bridges", 3600.0, 0.6);
    const campaign::CoveredAsset* a = l.Find("kesmark_bridges");
    SC_EXPECT(a != nullptr);
    if (a == nullptr) return;
    SC_EXPECT_NEAR(a->covered_h, 3.0, 1e-9);
    SC_EXPECT_NEAR(a->down_covered_h, 1.5, 1e-9);
    SC_EXPECT(a->rebuilds_covered == 1);
    // Struck again and back while the battery was not ready over it (Seen only): no rebuild under cover.
    l.Seen("kesmark_bridges", 0.0);
    l.Seen("kesmark_bridges", 0.9);
    l.Covered("kesmark_bridges", 600.0, 0.9);
    SC_EXPECT(a->rebuilds_covered == 1);
    const std::string text = l.Text();
    std::printf("%s", text.c_str());
    SC_EXPECT(text.find("covered 1.5 h while down, 1 rebuild finished under cover") != std::string::npos);
    // A place with no object of the war (a position) is never down.
    l.Cover("horka", "", "Horka", 1.0);
    l.Covered("horka", 3600.0, 0.0);
    SC_EXPECT(l.Find("horka")->down_covered_h == 0.0 && l.Find("horka")->rebuilds_covered == 0);
}

SC_TEST("outcomes (14.6): troops covered: the raids that came within reach of them, and those they were warned of") {
    campaign::OutcomeLedger l;
    l.Cover("company_area", "", "the motor rifle company", 1.0);
    l.TroopsRaid("company_area", true, 30.0);
    l.TroopsRaid("company_area", true, -10.0);  // the warning stood already: no time after
    l.TroopsRaid("company_area", false, 0.0);
    l.TroopsRaid("nowhere", true, 5.0);         // a place not covered counts nowhere
    const campaign::CoveredAsset* a = l.Find("company_area");
    SC_EXPECT(a != nullptr && a->raids_near == 3 && a->raids_warned == 2);
    const std::string text = l.Text();
    SC_EXPECT(text.find("3 raids within reach of the troops, 2 warned, 15 s on average after the first came within reach") != std::string::npos);
    campaign::OutcomeLedger quiet;
    quiet.Cover("company_area", "", "the motor rifle company", 1.0);
    SC_EXPECT(quiet.Text().find("within reach of the troops") == std::string::npos);
}

SC_TEST("outcomes (14.6): a march covered: the column ready at its end against the ready-by, and its vehicles struck on the way") {
    campaign::OutcomeLedger l;
    SC_EXPECT(l.Text().find("no object covered") != std::string::npos);
    l.Column("bty21_march", "Dombas crossroads", 7200.0);
    l.Column("bty21_march", "elsewhere", 1.0);  // once per task
    SC_EXPECT(l.Columns().size() == 1 && l.Columns()[0].to == "Dombas crossroads");
    SC_EXPECT(l.Text().find("the march to Dombas crossroads (bty21_march): not yet ready at its end; 0 of the column's vehicles struck") != std::string::npos);
    SC_EXPECT(l.Text().find("no object covered") == std::string::npos);
    l.ColumnStruck("bty21_march", 1);
    l.ColumnReady("bty21_march", 7200.0 + 600.0);
    l.ColumnReady("bty21_march", 9000.0);       // the first readiness counts
    l.ColumnStruck("bty21_march", 3);           // struck at the end: not on the way
    SC_EXPECT(l.Text().find("ready 10 min after the ready-by; 1 of the column's vehicles struck on the way") != std::string::npos);
    l.Column("bty21_march_2", "Kesmark", 7200.0);
    l.ColumnReady("bty21_march_2", 6900.0);
    SC_EXPECT(l.Text().find("the march to Kesmark (bty21_march_2): ready on time (5 min before the ready-by)") != std::string::npos);
}

SC_TEST("outcomes (14.6, 16.1): reconnaissance denied: a recce shot down with its photographs, by the battery or another, and what got home") {
    airwar::Package p;
    p.id = 12;
    p.name = "Snoop 30";
    p.kind = airwar::MissionKind::Recce;
    p.target_label = "the bridges";
    p.target_object = "kesmark_road_bridge";
    p.flights = {MakeFlight(airwar::FlightRole::Recce, 2), MakeFlight(airwar::FlightRole::Escort, 2)};
    airwar::PackageOutcome o;
    o.recce_seen = {"kesmark_road_bridge", "osa_21"};
    o.photos_lost_by = {"osa_21"};
    const campaign::PackageLedger l = campaign::LedgerOf(p, o, {}, "osa_21");
    SC_EXPECT(l.recce == 2 && l.photographed == 2 && l.battery_photographed);
    SC_EXPECT(l.recce_denied_by_battery == 1 && l.recce_denied_by_others == 0);
    campaign::OutcomeLedger ledger;
    ledger.Played(p, o, {}, "osa_21");
    const std::string text = ledger.Text();
    SC_EXPECT(text.find("reconnaissance: 2 objects photographed and brought home (the battery among them), 1 recce aircraft shot down with their photographs (1 by the battery)") !=
              std::string::npos);
    // Both lost, one to a neighbour: nothing home.
    airwar::PackageOutcome x;
    x.photos_lost_by = {"osa_21", "kecel_s125"};
    const campaign::PackageLedger lx = campaign::LedgerOf(p, x, {}, "osa_21");
    SC_EXPECT(lx.photographed == 0 && !lx.battery_photographed && lx.recce_denied_by_battery == 1 && lx.recce_denied_by_others == 1);
    // A strike with no recce says nothing of it.
    airwar::Package strike = p;
    strike.flights = {MakeFlight(airwar::FlightRole::Strike, 4)};
    campaign::OutcomeLedger quiet;
    quiet.Played(strike, airwar::PackageOutcome(), {}, "osa_21");
    SC_EXPECT(quiet.Text().find("reconnaissance") == std::string::npos);
}

SC_TEST("outcomes (14.6): the battery holds the enemy's phase open when without its entry the believed share falls below the threshold") {
    campaign::SuppressionCheck s;
    s.threshold = 0.5;
    s.known = true;
    s.with_battery = 0.55;
    s.without_battery = 0.45;
    SC_EXPECT(s.HoldsOpen());
    s.without_battery = 0.52;
    SC_EXPECT(!s.HoldsOpen());
    s.threshold = -1.0;
    SC_EXPECT(!s.HoldsOpen());
    // The share without an entry is the same sum without it: two SAM radars believed there, one working, one half.
    airwar::IntelPicture pic;
    airwar::IntelEntry a, b, guns;
    a.key = "osa_21";
    b.key = "s125_lake";
    b.function = 0.5;
    guns.key = "zu23_bridges";
    guns.threat_radar = false;  // guns: not a radar SAM site, not counted
    guns.function = 0.0;
    pic.entries = {a, b, guns};
    SC_EXPECT_NEAR(pic.BelievedIadsShare(), 0.75, 1e-12);
    SC_EXPECT_NEAR(pic.BelievedIadsShare("osa_21"), 0.5, 1e-12);
    SC_EXPECT_NEAR(pic.BelievedIadsShare("zu23_bridges"), 0.75, 1e-12);
    // In a running war.
    airwar::AirWarData d;
    std::string e;
    SC_EXPECT(airwar::LoadAirWarData(kData, "air_war/theatre_pannonia.json", "air_war/faction_nato.json", d, &e));
    airwar::AirCampaign c;
    SC_EXPECT(c.Init(d, 1));
    while (c.Now() < 48.0 && c.Advance(48.0)) c.SkipPlayerMission();
    const campaign::SuppressionCheck now = campaign::CheckSuppression(c, c.Now());
    SC_EXPECT(!now.phase.empty() && now.with_battery >= 0.0 && now.with_battery <= 1.0);
    SC_EXPECT(c.Intel().BelievedIadsShare("no such entry") == now.with_battery);
    SC_EXPECT(campaign::OwnObject(c) == "osa_21");
}

SC_TEST("outcomes (14.6, 13.6): each cycle planned again without the battery in the picture, on copies: the war untouched, the cost kept") {
    airwar::AirWarData d;
    std::string e;
    SC_EXPECT(airwar::LoadAirWarData(kData, "air_war/theatre_pannonia.json", "air_war/faction_nato.json", d, &e));
    airwar::AirWarData off = d;
    off.tuning.values["outcomes.replan"] = 0.0;
    SC_EXPECT(d.tuning.Get("outcomes.replan") == 1.0);
    airwar::AirCampaign c, c0;
    SC_EXPECT(c.Init(d, 3) && c0.Init(off, 3));
    for (airwar::AirCampaign* w : {&c, &c0}) {
        while (w->Now() < 96.0) {
            if (w->Advance(96.0)) w->SkipPlayerMission();
        }
    }
    // The war itself is the same, to its journal's last line: the second plan spent nothing of it.
    SC_EXPECT(c.Packages().size() == c0.Packages().size());
    SC_EXPECT(c.Journal().size() == c0.Journal().size());
    for (std::size_t i = 0; i < c.Packages().size() && i < c0.Packages().size(); ++i) {
        const airwar::Package& a = c.Packages()[i];
        const airwar::Package& b = c0.Packages()[i];
        SC_EXPECT(a.id == b.id && a.target_key == b.target_key && a.Aircraft() == b.Aircraft() && a.tot_h == b.tot_h);
        SC_EXPECT(!b.without_battery.known);
    }
    for (std::size_t i = 0; i < c.Journal().size() && i < c0.Journal().size(); ++i) SC_EXPECT(c.Journal()[i].text == c0.Journal()[i].text);
    // Off: nothing planned again.
    SC_EXPECT(c0.CostOfBattery().cycles == 0);
    // On: the battery is in the enemy's picture within four days, and from then each cycle is planned again.
    SC_EXPECT(c.Intel().Find("osa_21") != nullptr);
    const airwar::BatteryCost& cost = c.CostOfBattery();
    SC_EXPECT(cost.cycles > 0);
    int known = 0, against = 0, only = 0;
    for (const airwar::Package& p : c.Packages()) {
        if (!p.without_battery.known) continue;
        ++known;
        if (!p.without_battery.planned) ++only;
        // A package against the battery's own entry has nothing to be planned against without it.
        if (p.target_key == "osa_21") {
            ++against;
            SC_EXPECT(!p.without_battery.planned);
        }
        if (p.without_battery.planned) SC_EXPECT(p.without_battery.aircraft > 0 && p.without_battery.route_km > 0.0);
    }
    std::printf("  [battery cost] %d cycles, %d packages near it (%d against it, %d only for it), %d denied (%d aircraft), %d routed clear; net %+d aircraft, %+d suppressing, %+d ARMs, %+.0f km\n",
                cost.cycles, cost.packages, against, cost.only_for_it, cost.denied, cost.denied_aircraft, cost.routed_clear, cost.aircraft, cost.suppression,
                cost.arms, cost.route_km);
    SC_EXPECT(known == cost.packages && only == cost.only_for_it);
    SC_EXPECT(cost.packages > 0);
    SC_EXPECT(cost.notes.size() <= 40);
    // The debrief's lines, and a package's ledger carrying its counterpart's numbers.
    const std::string text = campaign::BatteryCostText(cost);
    SC_EXPECT(text.find("planning cycles planned again without it") != std::string::npos);
    SC_EXPECT(campaign::BatteryCostText(c0.CostOfBattery()).empty());
    for (const airwar::Package& p : c.Packages()) {
        if (!p.without_battery.planned) continue;
        const campaign::PackageLedger l = campaign::LedgerOf(p, airwar::PackageOutcome(), {}, "osa_21");
        SC_EXPECT(l.without_known && l.without_planned && l.without_aircraft == p.without_battery.aircraft);
        SC_EXPECT(l.arms_carried == p.ArmsCarried() && l.route_km == p.MainRouteKm());
        campaign::OutcomeLedger led;
        led.Played(p, airwar::PackageOutcome(), {}, "osa_21");
        SC_EXPECT(led.Text(nullptr, &cost).find("without the battery in the enemy's picture: " + std::to_string(l.without_aircraft) + " aircraft") !=
                  std::string::npos);
        break;
    }
}

namespace {

// A straight 100 km front along east, the enemy's bases south: our side north. Two sectors of 50 km (generic placeholder).
airwar::LineOfContact OutcomesLine() {
    airwar::FrontDef f;
    f.faction = "test";
    f.name = "Test";
    f.line = {Vec3{0.0, 0.0, 0.0}, Vec3{100000.0, 0.0, 0.0}};
    f.bases = Vec3{50000.0, -100000.0, 0.0};
    airwar::SectorDef a;
    a.id = "a";
    a.name = "A";
    a.from_m = 0.0;
    a.to_m = 50000.0;
    airwar::SectorDef b = a;
    b.id = "b";
    b.name = "B";
    b.from_m = 50000.0;
    b.to_m = 100000.0;
    f.sectors = {a, b};
    airwar::LineOfContact l;
    l.Build(f, 5000.0);
    return l;
}

airwar::IntelEntry OutcomesSam(const std::string& key, double e_km, double n_km, const std::string& system) {
    airwar::IntelEntry e;
    e.key = key;
    e.object_id = key;
    e.kind = airwar::ObjectKind::SamSite;
    e.pos = Vec3{e_km * 1000.0, n_km * 1000.0, 0.0};
    e.threat_radius_m = 10000.0;
    e.threat_lethality = 0.2;
    e.threat_radar = true;
    e.system = system;
    return e;
}

}  // namespace

SC_TEST("outcomes (F6.2): the battery's entry holds the enemy's air front: the cover without it by hand, the hours and steps kept") {
    // Sector A's next band [0, 20 km]: an S-125, the battery's Osa and a Kub, all in it before the war.
    const airwar::LineOfContact l = OutcomesLine();
    airwar::IntelPicture pic;
    pic.entries = {OutcomesSam("s125", 25, 10, "s125"), OutcomesSam("osa_21", 25, 12, "osa"), OutcomesSam("kub", 30, 5, "kub")};
    airwar::SectorCoverBook book;
    book.Start(pic, l);
    // The S-125 and the Kub believed destroyed since: the Osa alone holds a third of the cover and half our mobile air defence.
    pic.entries[0].function = 0.0;
    pic.entries[2].function = 0.0;
    std::vector<airwar::SectorCover> out;
    book.Measure(pic, l, std::vector<double>(), 20000.0, out);
    SC_EXPECT_NEAR(out[0].cover, 1.0 / 3.0, 1e-12);
    SC_EXPECT_NEAR(out[0].mobile_destroyed, 0.5, 1e-12);
    double cover = out[0].cover, mobile = out[0].mobile_destroyed;
    SC_EXPECT(campaign::CoverWithout(l, 0, out[0], pic.entries[1], cover, mobile));
    // Without it: what the book measures with the Osa gone (destroyed and gone are the same to the cover).
    airwar::IntelPicture gone = pic;
    gone.entries[1].function = 0.0;
    std::vector<airwar::SectorCover> out_gone;
    book.Measure(gone, l, std::vector<double>(), 20000.0, out_gone);
    SC_EXPECT_NEAR(cover, out_gone[0].cover, 1e-12);
    SC_EXPECT_NEAR(mobile, out_gone[0].mobile_destroyed, 1e-12);
    SC_EXPECT_NEAR(cover, 0.0, 1e-12);
    SC_EXPECT_NEAR(mobile, 1.0, 1e-12);
    // An entry whose ring is far from the band leaves the measure as it is.
    double c2 = 0.7, m2 = 0.2;
    SC_EXPECT(!campaign::CoverWithout(l, 0, out[0], OutcomesSam("far", 25, 60, "osa"), c2, m2));
    SC_EXPECT_NEAR(c2, 0.7, 1e-12);
    SC_EXPECT_NEAR(m2, 0.2, 1e-12);

    // The gates at 0.3 and 0.5 (the Pact's as written): shut with the battery (a third of the cover), open without it.
    campaign::AirFrontCheck a;
    a.sector = 0;
    a.sector_id = "a";
    a.contested = true;
    a.others_open = true;
    a.known = true;
    a.cover_with = out[0].cover;
    a.mobile_with = out[0].mobile_destroyed;
    a.cover_without = cover;
    a.mobile_without = mobile;
    a.gate_cover = 0.3;
    a.gate_mobile = 0.5;
    SC_EXPECT(!a.OpenWith() && a.OpenWithout() && a.HoldsBack());
    campaign::AirFrontCheck nothing_to_fly_for = a;
    nothing_to_fly_for.others_open = false;  // a shut gate of its own: the battery is not what holds it
    SC_EXPECT(!nothing_to_fly_for.HoldsBack());
    campaign::AirFrontCheck open = a;
    open.cover_with = 0.25;  // open even with the battery
    SC_EXPECT(open.OpenWith() && !open.HoldsBack());

    // The ledger: four hours watched, three of them held, then a step forward; a moment with no air front is not counted.
    campaign::OutcomeLedger led;
    led.AirFront(campaign::AirFrontCheck(), 1.0);
    SC_EXPECT(led.LastAirFront() == nullptr && led.AirFrontWatchedH() == 0.0);
    led.AirFront(a, 1.0);
    led.AirFront(a, 1.0);
    led.AirFront(nothing_to_fly_for, 1.0);
    led.AirFront(a, 1.0);
    campaign::AirFrontCheck stepped = open;
    stepped.advances = 1;
    stepped.depth_m = 20000.0;
    led.AirFront(stepped, 1.0);
    SC_EXPECT_NEAR(led.AirFrontHeldH(), 3.0, 1e-12);
    SC_EXPECT_NEAR(led.AirFrontWatchedH(), 5.0, 1e-12);
    SC_EXPECT(led.AirFrontSteps() == 1 && led.AirFrontPullbacks() == 0);
    // The battery moves to sector B, whose front has made two steps already: they are not the session's.
    campaign::AirFrontCheck b = a;
    b.sector = 1;
    b.sector_id = "b";
    b.advances = 2;
    led.AirFront(b, 1.0);
    b.advances = 3;
    led.AirFront(b, 1.0);
    SC_EXPECT(led.AirFrontSteps() == 2);
    const std::string text = led.Text();
    SC_EXPECT(text.find("The enemy's air front in the battery's sector 'b'") != std::string::npos);
    SC_EXPECT(text.find("held there by the battery's entry 5.0 h") != std::string::npos);
}

SC_TEST("outcomes (F6.2): in a running war the air front in the battery's sector is checked on the staff's own measure") {
    airwar::AirWarData d;
    std::string e;
    SC_EXPECT(airwar::LoadAirWarData(kData, "air_war/theatre_pannonia.json", "air_war/faction_warsaw_pact.json", d, &e));
    airwar::AirWarData off = d;
    d.tuning.values["air_front.mode"] = 1.0;
    airwar::AirCampaign c, c0;
    SC_EXPECT(c.Init(d, 21) && c0.Init(off, 21));
    while (c.Now() < 48.0) {
        if (c.Advance(48.0)) c.SkipPlayerMission();
    }
    const campaign::AirFrontCheck a = campaign::CheckAirFront(c, c.Now());
    SC_EXPECT(a.sector >= 0 && !a.sector_id.empty());
    SC_EXPECT(a.sector == c.FrontLine().SectorOf(c.Truth()[static_cast<std::size_t>(c.PlayerIndex())].pos));
    SC_EXPECT_NEAR(a.cover_with, c.SectorCovers()[static_cast<std::size_t>(a.sector)].cover, 1e-12);
    // Taking an entry off never raises the cover or lowers our mobile air defence's losses.
    SC_EXPECT(a.cover_without <= a.cover_with + 1e-12 && a.mobile_without >= a.mobile_with - 1e-12);
    // The gates are the faction's, moved by its chief's traits by at most air_front.trait_shift.
    const double shift = d.tuning.Get("air_front.trait_shift");
    SC_EXPECT(a.gate_cover >= d.faction.air_front.cover_at_most * (1.0 - shift) - 1e-12 && a.gate_cover <= d.faction.air_front.cover_at_most * (1.0 + shift) + 1e-12);
    SC_EXPECT(a.depth_m == c.AirFront().sectors[static_cast<std::size_t>(a.sector)].depth_m);
    // At air_front.mode 0 there is no air front to check.
    SC_EXPECT(campaign::CheckAirFront(c0, c0.Now()).sector == -1);
}

SC_TEST("outcomes (18.4): the regiment's word on the covered object: told when its state changes, and after a raid on it whatever it did") {
    SC_EXPECT(campaign::CoveredBand(1.0) == 3 && campaign::CoveredBand(0.95) == 3 && campaign::CoveredBand(0.7) == 2);
    SC_EXPECT(campaign::CoveredBand(0.45) == 1 && campaign::CoveredBand(0.3) == 0 && campaign::CoveredBand(0.0) == 0);
    SC_EXPECT(campaign::CoveredWords("road bridge", 3, 3, false).empty());  // nothing new: nothing said
    const std::string stood = campaign::CoveredWords("road bridge", 3, 3, true);
    SC_EXPECT(stood == "Regiment to the battery: the road bridge: attacked, no damage.");
    SC_EXPECT(campaign::CoveredWords("road bridge", 0, 2, true).find("destroyed in the raid") != std::string::npos);
    SC_EXPECT(campaign::CoveredWords("road bridge", 1, 2, false).find("badly damaged") != std::string::npos);
    SC_EXPECT(campaign::CoveredWords("The Kesmark bridges", 3, 0, false) == "Regiment to the battery: the Kesmark bridges: repaired.");
    SC_EXPECT(campaign::CoveredWords("road bridge", 3, 0, false).find("repaired") != std::string::npos);
    SC_EXPECT(campaign::CoveredWords("road bridge", 2, 0, false).find("partly repaired") != std::string::npos);
}
