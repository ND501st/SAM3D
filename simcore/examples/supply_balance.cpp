// Offline balance runs. The opponent and the crew never receive this view of the war.
// supply_balance [data directory] [rebels|neutral|warsaw_pact|nato] [days 1..14] [seed] [recording.samlog] [--legacy-parking] [--review-last-day] [--coarse-review] [--shadow-pilots|--legacy-pilots]
#include <charconv>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include "simcore/air_war.hpp"
#include "simcore/review.hpp"
#include "simcore/command.hpp"
#include "simcore/campaign/relief_watch.hpp"

namespace {
using namespace simcore::airwar;
bool Number(const char* text, unsigned& value) {
    const char* end = text + std::strlen(text);
    const auto result = std::from_chars(text, end, value);
    return result.ec == std::errc{} && result.ptr == end;
}
bool Report(const AirCampaign& war) {
    for (const auto& item:war.ArmStores().stock) {
        const auto& b=item.second;
        if (!b.Balanced()) {std::fprintf(stderr,"Unbalanced ARM stock %s\n",item.first.c_str());return false;}
        std::fprintf(stderr,"ARM,%.2f,%s,%d,%d,%d,%d,%d,%d\n",war.Now(),item.first.c_str(),b.delivered,b.free,b.issued,b.fired,b.lost,b.returned);
    }
    const auto& supply = war.Supply();
    const auto& rear = supply.Rear();
    const auto& book = rear.Account();
    if (!rear.On() || !rear.Balanced()) {
        std::fprintf(stderr, "Unbalanced stocks at hour %.2f\n", war.Now());
        return false;
    }
    const auto& th = war.Data().theatre;
    int ready = 0, lost = 0, parks = 0, closed = 0;
    Freight stock{}, carried{}, aboard{};
    for (std::size_t i = 0; i < war.Truth().size(); ++i) {
        const auto& n = rear.Node(i);
        if (n.def >= 0 && n.active && th.stores[static_cast<std::size_t>(n.def)].establish_h) ++parks;
        for (int g = 0; g < GoodsCount; ++g) (n.def < 0 ? carried : stock)[g] += n.stock[g];
    }
    for (const auto& f : rear.Fleet()) {
        if (f.interceptor && f.duty == Airframe::Duty::Ready) ++ready;
        if (f.duty == Airframe::Duty::Lost) ++lost;
        carried[Rations] += f.cargo;
        aboard[JetKg] += f.fuel_kg;
        if (f.armed) ++aboard[AirLoads];
    }
    for (std::size_t i = 0; i < supply.Lines(); ++i) if (supply.Path(i).cut) ++closed;
    for (int g = 0; g < GoodsCount; ++g) {
        std::printf("%.2f,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%zu\n",
                    war.Now(), GoodsNames[g], book.opening[g], book.produced[g], stock[g], carried[g], aboard[g],
                    book.used[g], book.lost[g], book.delivered[g], parks, closed, ready, lost, rear.Sorties(),
                    rear.SupportSorties(), rear.Rebases(), rear.Mustered(), rear.Repairs(), war.Packages().size());
    }
    std::fflush(stdout);
    return true;
}
}  // namespace

int main(int argc, char** argv) {
    const bool shadow_pilots=argc>1 && !std::strcmp(argv[argc-1],"--shadow-pilots");
    const bool legacy_pilots=argc>1 && !std::strcmp(argv[argc-1],"--legacy-pilots");
    if (shadow_pilots || legacy_pilots) --argc;
    const bool coarse = argc > 1 && !std::strcmp(argv[argc-1],"--coarse-review");
    if (coarse) --argc;
    const bool last_day = argc > 1 && !std::strcmp(argv[argc-1],"--review-last-day");
    if (last_day) --argc;
    const bool legacy = argc > 1 && !std::strcmp(argv[argc - 1], "--legacy-parking");
    if (legacy) --argc;
    using namespace simcore::airwar;
    const std::string data = argc > 1 ? argv[1] : "data";
    const std::string enemy = argc > 2 ? argv[2] : "rebels";
    unsigned days = 1, seed = 6;
    if ((last_day && argc!=6) || argc > 6 || (enemy != "rebels" && enemy != "neutral" && enemy != "warsaw_pact" && enemy != "nato") ||
        (argc > 3 && !Number(argv[3], days)) || !days || days > 14 || (argc > 4 && !Number(argv[4], seed))) {
        std::fprintf(stderr, "supply_balance [data directory] [rebels|neutral|warsaw_pact|nato] [days 1..14] [seed] [recording.samlog] [--legacy-parking] [--review-last-day] [--coarse-review]\n");
        return 2;
    }
    AirWarData d;
    std::string error;
    if (!LoadAirWarData(data, "air_war/theatre_pannonia_supply.json", "air_war/faction_" + enemy + ".json", d, &error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    if (shadow_pilots || legacy_pilots) d.pilot_mode=shadow_pilots?1:0;
    if (legacy) d.tuning.values["logistics.parking_mode"] = 0.0;
    d.continuous_duty = !legacy;
    d.tuning.values["ground.mode"] = 1.0;
    d.tuning.values["ad_strategy.mode"] = 1.0;
    d.tuning.values["air_front.mode"] = 2.0;
    simcore::command::ChainData chain;
    simcore::command::InfoNet net;
    simcore::command::CampaignFeed feed;
    auto war = std::make_unique<AirCampaign>();
    if (!war->Init(d, seed, &error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    if (!legacy) {
        if (!simcore::command::LoadChainData(data,"command/chain_pannonia.json",chain,&error)) {
            std::fprintf(stderr,"%s\n",error.c_str());
            return 1;
        }
        net.Init(chain,seed,d.theatre.start_hour);
        simcore::command::GiveTheatreSky(net,d.theatre);
        feed.Bind(&net);
        war->SetOrderSource(feed.OrderSource());
    }
    std::shared_ptr<simcore::review::Recorder> review;
    // Run the lead-in normally. Delay only the observer so later ground
    // offensives can be inspected without bundling days of earlier air tracks.
    const unsigned begin=last_day?24*(days-1):0;
    if (argc>5 && std::filesystem::path(argv[5]).extension()!=".samlog") return 2;
    const auto start_review=[&](){
        review = std::make_shared<simcore::review::Recorder>(argv[5], legacy ? "Legacy parking" : "Campaign");
        if (!review->Good()) { std::fprintf(stderr, "Cannot open recording\n"); return false; }
        review->RecordAirMotion(!coarse);
        war->Observe(review);
        return true;
    };
    if (argc>5 && !begin && !start_review()) return 1;
    std::puts("hour,good,opening,produced,on_hand,freight,aircraft_stores,issued,lost,delivered,field_sites,cut_routes,"
              "ready_fighters,aircraft_lost,fighter_sorties,support_sorties,transfers,replacements,repairs,packages");
    simcore::campaign::ReliefWatch watch;
    if (!Report(*war)) return 1;
    for (unsigned h = 6; h <= 24 * days; h += 6) {
        bool mission;
        do {
            mission=war->Advance(h);
            if (mission) war->SkipPlayerMission();
            if (!legacy) feed.Pump(*war);
        } while (mission);
        if (begin==h && war->Now()+1.e-6>=begin && !start_review()) return 1;
        if (!legacy && h<24*days)
            watch.Review(*war,feed.Ad(),chain.PositionIndex("rgt_commander"),review.get());
        if (!Report(*war)) return 1;
        if (war->Now() + 1e-6 < h) break;
    }
    std::fprintf(stderr,"Ordered moves %zu\n",war->UnitMoves().size());
    if (last_day && !review) { std::fprintf(stderr,"Campaign ended before the final day\n"); return 1; }
    if (review) {
        review->Frame(*war, true);
        review->Close();
        if (!review->Good()) return 1;
    }
    return 0;
}
