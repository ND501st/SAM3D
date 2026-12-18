// Replay a campaign save, or record a standalone scenario without the renderer.
#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include "simcore/review.hpp"
#include "simcore/battery_link.hpp"
#include "simcore/campaign/campaign_save.hpp"

int main(int argc, char** argv) {
    using namespace simcore;
    if (argc < 5 || argc > 6 || std::filesystem::path(argv[4]).extension() != ".samlog") {
        std::fprintf(stderr, "review_export DATA save|scenario|link INPUT OUTPUT.samlog [seconds]\n");
        return 2;
    }
    const std::string data = argv[1], mode = argv[2];
    std::string error;
    unsigned seconds = 600;
    if (argc == 6) {
        const auto* end = argv[5] + std::strlen(argv[5]);
        const auto r = std::from_chars(argv[5], end, seconds);
        if (r.ec != std::errc{} || r.ptr != end || !seconds || seconds > 86400) return 2;
    }
    auto recorder = std::make_shared<review::Recorder>(argv[4], mode == "save" ? "Save replay" : "Scenario");
    if (!recorder->Good()) return 1;
    if (mode == "save") {
        std::ifstream in(argv[3], std::ios::binary);
        if (!in) { std::fprintf(stderr, "Cannot open save\n"); return 1; }
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        auto save = std::make_unique<campaign::CampaignSave>();
        auto war = std::make_unique<airwar::AirCampaign>();
        const bool full = campaign::LoadCampaignSaveJson(text, *save, &error);
        error.clear();
        if (!airwar::LoadCampaignJson(full ? save->air_war : text, data, *war, &error, nullptr, nullptr, recorder)) {
            std::fprintf(stderr, "%s\n", error.c_str());
            return 1;
        }
        recorder->Frame(*war, true);
    } else if (mode == "link") {
        auto link = LoadBatteryLinkFile(argv[3], data, &error);
        if (!link) {
            std::fprintf(stderr, "%s\n", error.c_str());
            return 1;
        }
        const auto sample = [&](bool force) {
            recorder->SceneStep(link->Post(), "Post", 0.0, force);
            recorder->SceneStep(link->Osa(), "Osa " + link->Callsign(), 0.0, force);
        };
        sample(true);
        while (link->Time() < seconds && !link->Finished()) {
            link->Step(0.05);
            sample(false);
        }
        sample(true);
    } else if (mode == "scenario") {
        ScenarioDef def;
        ConsoleData console;
        if (!LoadScenarioFile(argv[3], data, def, console, &error)) {
            std::fprintf(stderr, "%s\n", error.c_str());
            return 1;
        }
        auto runner = std::make_unique<ScenarioRunner>(std::move(def), std::move(console));
        recorder->SceneStep(*runner, "Station", 0.0, true);
        while (runner->Time() < seconds && !runner->Finished()) {
            runner->Step(0.05);
            recorder->SceneStep(*runner, "Station");
        }
        recorder->SceneStep(*runner, "Station", 0.0, true);
    } else return 2;
    recorder->Close();
    return recorder->Good() ? 0 : 1;
}
