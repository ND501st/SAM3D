#include "simcore/air_war.hpp"
#include "test_framework.hpp"
#include <cstdio>
#include <memory>
#include <set>

namespace {
using namespace simcore;
using namespace simcore::airwar;

const std::string theatre = "air_war/theatre_pannonia_supply.json";
const std::string faction = "air_war/faction_nato.json";

bool LoadRear(AirWarData& d, const std::string& enemy = faction) {
    std::string e;
    const bool ok = LoadAirWarData(SIMCORE_DATA_DIR, theatre, enemy, d, &e);
    if (!ok) std::printf("%s\n", e.c_str());
    SC_EXPECT(ok);
    return ok;
}
std::size_t FindRear(const AirWarData& d, const std::string& id) {
    const int i = d.theatre.IndexOf(id);
    SC_EXPECT(i >= 0);
    return static_cast<std::size_t>(std::max(i, 0));
}

SC_TEST("Rear services: every material store has a path from its producer or national missile reserve") {
    AirWarData d;
    if (!LoadRear(d)) return;
    for (int good = 0; good < GoodsCount; ++good) {
        if (good == People) continue;  // local pools of reservists
        std::set<std::string> reached;
        for (const auto& s : d.theatre.stores) {
            if (s.daily[good] || (good >= Osa && s.object == "central_missile_depot")) reached.insert(s.object);
        }
        std::size_t before = 0;
        while (before != reached.size()) {
            before = reached.size();
            for (const auto& l : d.theatre.supply_lines)
                if (l.freight[good] && reached.count(l.from)) reached.insert(l.to);
        }
        for (const auto& s : d.theatre.stores) {
            if (!s.capacity[good] || reached.count(s.object)) continue;
            std::printf("no path for %s to %s\n", GoodsNames[good], s.object.c_str());
            SC_EXPECT(false);
        }
    }
}

SC_TEST("Rear services: loads are conserved through cuts, losses, field parks and redeployment") {
    AirWarData d;
    if (!LoadRear(d)) return;
    auto game = std::make_unique<AirCampaign>();
    std::string e;
    if (!game->Init(d, 6, &e)) { std::printf("%s\n", e.c_str()); SC_EXPECT(false); return; }
    auto truth = game->Truth();
    SupplyNetwork lines;
    lines.Init(d, truth);
    const auto& rear = lines.Rear();
    SC_EXPECT(rear.On() && rear.Balanced());
    SC_EXPECT(rear.Fleet().size() == 254);
    SC_EXPECT(rear.Ready(FindRear(d, "kecel_airbase")) == 36);
    SC_EXPECT(rear.Ready(FindRear(d, "dombas_heliport")) == 0);
    const auto field = FindRear(d, "west_park"), mag = FindRear(d, "central_missile_depot");
    const auto convoy = FindRear(d, "central_missile_depot_to_sam15_tech_1");
    const auto ship = FindRear(d, "rava_wharf_to_capital_port_1");
    const auto launchers = FindRear(d, "osa_22");
    SC_EXPECT(!rear.Node(field).active);
    SC_EXPECT(lines.Path(static_cast<std::size_t>(d.theatre.objects[ship].supply_line)).pts.size() > 10);
    truth[launchers].missiles = 0;
    const auto initial = rear.Node(mag).stock[Osa];
    auto step = [&]() {
        lines.Step(d, truth, 1.0, true, nullptr, &game->FrontLine());
        SC_EXPECT(rear.Balanced());
    };
    step();
    SC_EXPECT(truth[launchers].missiles == 0);
    step();
    SC_EXPECT(rear.Node(mag).stock[Osa] < initial);
    SC_EXPECT(rear.Node(convoy).stock[Osa] == 48);
    truth[convoy].function = 0.0;
    step();
    SC_EXPECT(rear.Account().lost[Osa] == 48);
    SC_EXPECT(rear.Node(convoy).stock[Osa] == 0);
    for (int h = 3; h < 72; ++h) step();
    SC_EXPECT(rear.Node(field).active);
    SC_EXPECT(rear.Node(field).stock[Rounds] > 0);
    SC_EXPECT(rear.Account().delivered[Parts] > 0);
    SC_EXPECT(truth[launchers].missiles > 0);
    SC_EXPECT(rear.Rebases() > 0);
    SC_EXPECT(rear.Account().used[JetKg] > 0);
    SC_EXPECT(rear.Account().produced[JetKg] > 0);
    SC_EXPECT(rear.SupportSorties() > 0);
    SC_EXPECT(rear.Account().delivered[People] > 0);
    SC_EXPECT(rear.Account().used[DieselL] > 0);
    for (std::size_t i = 0; i < lines.Lines(); ++i) SC_EXPECT(!lines.Path(i).cut);
    for (int h = 72; h < 14 * 24; ++h) step();
    SC_EXPECT(rear.Account().delivered[Vehicles] > 0);
    SC_EXPECT(rear.Account().delivered[JetKg] > 0);
}

SC_TEST("Rear services: game save replays depot issues, cargo, and airframe status") {
    AirWarData d;
    if (!LoadRear(d)) return;
    auto game = std::make_unique<AirCampaign>();
    auto back = std::make_unique<AirCampaign>();
    std::string e;
    SC_EXPECT(game->Init(d, 6, &e));
    SC_EXPECT(game->IssueStores("kesmark_depot", "diesel_l", 3800));
    SC_EXPECT(!game->IssueStores("kesmark_depot", "osa", 1));
    SC_EXPECT(!game->IssueStores("kesmark_depot", "diesel_l", -1));
    while (game->Advance(24.0)) game->SkipPlayerMission();
    const auto save = SaveCampaignJson(*game, theatre, faction);
    if (!LoadCampaignJson(save, SIMCORE_DATA_DIR, *back, &e)) { std::printf("%s\n", e.c_str()); SC_EXPECT(false); return; }
    const auto& x = game->Supply().Rear();
    const auto& y = back->Supply().Rear();
    SC_EXPECT(x.Balanced() && y.Balanced());
    SC_EXPECT(x.Account().used == y.Account().used);
    SC_EXPECT(x.Account().lost == y.Account().lost);
    SC_EXPECT(x.Sorties() == y.Sorties());
    SC_EXPECT(x.Rebases() == y.Rebases());
    SC_EXPECT(x.Fleet().size() == y.Fleet().size());
    SC_EXPECT(x.SupportSorties() == y.SupportSorties());
    SC_EXPECT(x.SupportTransfers() == y.SupportTransfers());
    for (std::size_t k = 0; k < x.Fleet().size() && k < y.Fleet().size(); ++k) {
        const auto& u = x.Fleet()[k];
        const auto& v = y.Fleet()[k];
        SC_EXPECT(u.field == v.field && u.duty == v.duty && u.fuel_kg == v.fuel_kg && u.cargo == v.cargo);
        SC_EXPECT(u.armed == v.armed && u.until_h == v.until_h);
    }
    for (std::size_t i = 0; i < game->Truth().size(); ++i) {
        SC_EXPECT(x.Node(i).stock == y.Node(i).stock);
        SC_EXPECT(x.Node(i).incoming == y.Node(i).incoming);
    }
    SC_EXPECT(save == SaveCampaignJson(*back, theatre, faction));
    std::printf("NATO 24h, %zu packages, %d sorties, %d transfers, %d repairs\n", game->Packages().size(), x.Sorties(), x.Rebases(), x.Repairs());
}

SC_TEST("Rear services: no issue from a shut depot, independent field repairs, constrained fighters and diversion") {
    AirWarData d;
    if (!LoadRear(d)) return;
    auto game = std::make_unique<AirCampaign>();
    SC_EXPECT(game->Init(d, 13));
    auto truth = game->Truth();
    SupplyNetwork lines;
    lines.Init(d, truth);
    auto& rear = lines.Rear();
    const auto base = FindRear(d, "kecel_airbase");
    const auto unit = FindRear(d, "group_north");
    const auto depot = FindRear(d, "kesmark_depot");
    const auto tech = FindRear(d, "s125_tech_bn");
    const auto sam = FindRear(d, "s125_capital_ne");
    const auto bridge = FindRear(d, "horka_rail_bridge");
    const auto train = FindRear(d, "south_rail_1");
    auto step = [&]() {
        lines.Step(d, truth, 1.0, true, nullptr, &game->FrontLine());
        SC_EXPECT(rear.Balanced());
    };
    const auto offer = rear.Offer(d, truth, truth[base].pos);
    SC_EXPECT(offer.aircraft.size() == 4);
    if (offer.aircraft.size() < 2) return;
    rear.Fly(offer, 2, 1, true, 0.0);
    SC_EXPECT(rear.Ready(base) == 34);
    SC_EXPECT(rear.Fleet()[offer.aircraft[0]].duty == Airframe::Duty::Lost);
    const auto pool = FindRear(d, "army_rear_base");
    const auto li = static_cast<std::size_t>(d.theatre.objects[train].supply_line);
    const int parts = rear.Node(pool).stock[Parts];
    SC_EXPECT(rear.ReplaceColumn(d, truth, li));
    SC_EXPECT(rear.Node(pool).stock[Parts] < parts);
    truth[pool].overrun = true;
    SC_EXPECT(!rear.ReplaceColumn(d, truth, li));
    truth[pool].overrun = false;
    // A serviceable but damaged support field must also disperse, without using helicopter pads for jets.
    truth[FindRear(d, "lovas_airbase")].function = 0.68;
    truth[base].function = 0.0;
    truth[depot].function = 0.2;
    SC_EXPECT(!rear.Issue(depot, DieselL, 50, truth));
    truth[unit].function = 0.7;
    truth[tech].overrun = true;
    truth[sam].missiles = 0;
    truth[bridge].function = 0.0;
    step();
    SC_EXPECT(rear.Fleet()[offer.aircraft[1]].field != base);
    SC_EXPECT(lines.Path(static_cast<std::size_t>(d.theatre.objects[train].supply_line)).cut);
    for (int h = 1; h < 24; ++h) step();
    SC_EXPECT(truth[sam].missiles == 0);
    SC_EXPECT(rear.Repairs() > 0 && truth[unit].function > 0.7);
    SC_EXPECT(rear.Mustered() > 0);
    SC_EXPECT(rear.SupportTransfers() > 0);
    const auto pad = FindRear(d, "dombas_heliport");
    for (const auto& f : rear.Fleet()) if (f.field == pad) SC_EXPECT(f.Rotary());
    for (const auto& s : d.theatre.stores) {
        if (!s.stands) continue;
        const auto i = FindRear(d, s.object);
        int reserved = 0;
        for (const auto& f : rear.Fleet()) if (f.duty != Airframe::Duty::Lost && f.field == i) ++reserved;
        SC_EXPECT(reserved <= s.stands);
    }
    SC_EXPECT(truth[train].leg == 0);
    truth[bridge].function = 1.0;
    step();
    SC_EXPECT(!lines.Path(static_cast<std::size_t>(d.theatre.objects[train].supply_line)).cut);
}

SC_TEST("Rear services: four adversaries start with functioning fronts and finite stocks") {
    for (const char* id : {"rebels", "neutral", "warsaw_pact", "nato"}) {
        AirWarData d;
        if (!LoadRear(d, std::string("air_war/faction_") + id + ".json")) return;
        d.tuning.values["ground.mode"] = 1.0;
        d.tuning.values["ad_strategy.mode"] = 1.0;
        d.tuning.values["air_front.mode"] = 2.0;
        auto game = std::make_unique<AirCampaign>();
        std::string e;
        if (!game->Init(d, 6, &e)) { std::printf("%s\n", e.c_str()); SC_EXPECT(false); continue; }
        while (game->Advance(12.0)) game->SkipPlayerMission();
        SC_EXPECT(game->Supply().Rear().Balanced());
        SC_EXPECT(game->Supply().Rear().Account().delivered[Rations] > 0);
        std::printf("%s at 12h: %zu packages, %d transfers, %d sorties\n", id, game->Packages().size(),
                    game->Supply().Rear().Rebases(), game->Supply().Rear().Sorties());
    }
}

SC_TEST("Sortie fuel: cruise, turns, reheat and tanker conservation") {
    SC_EXPECT_NEAR(BurnFactor(1.0, 1.0, false), 1.0, 1e-10);
    SC_EXPECT_NEAR(BurnFactor(1.0, 3.0, false), 2.68, 1e-10);
    SC_EXPECT(BurnFactor(1.3, 1.0, false) > 1.0);
    SC_EXPECT(BurnFactor(1.3, 4.0, true) > BurnFactor(1.3, 4.0, false));
    double donor = 1000, received = 500;
    SC_EXPECT_NEAR(TransferKg(donor, 200, received, 3000, 2000), 800, 1e-9);
    SC_EXPECT_NEAR(TransferKg(donor, 200, received, 3000, 2000), 0, 1e-9);
    SC_EXPECT_NEAR(received + donor, 1500, 1e-9);
}
}  // namespace
