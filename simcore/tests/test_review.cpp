// Offline campaign review. Preserve the existing campaign save and clock contract.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>
#include "simcore/review.hpp"
#include "simcore/air_war/save.hpp"
#include "test_framework.hpp"

namespace {
using namespace simcore;
using namespace simcore::airwar;
const std::string data = SIMCORE_DATA_DIR;
const std::string theatre = "air_war/theatre_pannonia_supply.json";
const std::string kReviewFaction = "air_war/faction_nato.json";

SC_TEST("review: runway denial, mixed hits, capture and legacy parking losses") {
    AirWarData d;
    std::string error;
    SC_EXPECT(LoadAirWarData(data, theatre, kReviewFaction, d, &error));
    const int site = d.theatre.IndexOf("dombas_heliport");
    SC_EXPECT(site >= 0);
    if (site < 0) return;
    const auto i = static_cast<std::size_t>(site);
    const auto lost = [&](double runway, double total, bool capture) {
        auto game = std::make_unique<AirCampaign>();
        SC_EXPECT(game->Init(d, 6, &error));
        auto truth = game->Truth();
        auto rear = game->Supply().Rear();
        const auto stock = rear.Node(i).stock;
        rear.RunwayHit(d, i, runway);
        truth[i].function = 1.0 - total;
        truth[i].overrun = capture;
        rear.Damage(d, truth);
        if (runway == total && !capture && d.tuning.Get("logistics.parking_mode") == 1.0)
            SC_EXPECT(stock == rear.Node(i).stock);
        SC_EXPECT(rear.Node(i).runway_drop == 0.0);
        SC_EXPECT(rear.Balanced());
        return std::count_if(rear.Fleet().begin(), rear.Fleet().end(), [](const Airframe& f) {
            return f.duty == Airframe::Duty::Lost;
        });
    };
    SC_EXPECT(lost(0.75, 0.75, false) == 0);
    SC_EXPECT(lost(0.25, 0.75, false) == lost(0.0, 0.5, false));
    SC_EXPECT(lost(1.0, 1.0, true) == 64);
    d.tuning.values["logistics.parking_mode"] = 0.0;
    SC_EXPECT(lost(0.75, 0.75, false) > 0);
}

SC_TEST("review: observation preserves campaign replay and every emitted row parses") {
    AirWarData d;
    std::string error;
    SC_EXPECT(LoadAirWarData(data, theatre, kReviewFaction, d, &error));
    const auto file = std::filesystem::path("test-campaign-review.samlog");
    auto run = [&](bool capture) {
        auto game = std::make_unique<AirCampaign>();
        SC_EXPECT(game->Init(d, 6, &error));
        if (capture) game->Observe(std::make_shared<review::Recorder>(file));
        while (game->Advance(14.0)) game->SkipPlayerMission();
        return SaveCampaignJson(*game, theatre, kReviewFaction);
    };
    const auto save = run(true);
    SC_EXPECT(save == run(false));
    auto replay = std::make_unique<AirCampaign>();
    SC_EXPECT(LoadCampaignJson(save, data, *replay, &error));
    SC_EXPECT(replay->Data().tuning.Get("logistics.parking_mode") == 1.0);
    SC_EXPECT_NEAR(replay->Now(), 14.0, 1e-6);
    std::ifstream in(file);
    std::string line;
    bool header = false, end = false, signal = false, field = false;
    while (std::getline(in, line)) {
        json::Value row;
        SC_EXPECT(json::Parse(line, row));
        header |= line.find("[\"m\",1,") == 0;
        end |= line.find("[\"end\",50400000]") == 0;
        signal |= line.find("\"elint\"") != std::string::npos;
        field |= line.find("\"dombas_heliport\"") != std::string::npos;
    }
    SC_EXPECT(header && end && signal && field);
    in.close();
    std::filesystem::remove(file);
}
}  // namespace
