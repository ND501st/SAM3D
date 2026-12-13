// The battery's mission balance (roadmap 16.5, first form): each war's campaign from a new start, headless over seeds for
// some game hours, and what came of it: the raids at the battery, what it shot down and prevented, what it covered, what it
// lost, and the crews' needs at the end. A table per run and the means per war.
//
//   mission_balance <data dir> [--hours 12] [--seeds 2] [--no-needs] [adversary ...]
//
// The numbers are the truth's (the outcomes ledger is the debrief's), so they are for balance only.

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "simcore/campaign/campaign_save.hpp"
#include "simcore/campaign/mission_session.hpp"

using namespace simcore;

namespace {

struct Row {
    double packages = 0, downed = 0, released = 0, prevented = 0, arms = 0, covered_h = 0, hits = 0, lost = 0, ready_min = -1,
           needs = 1.0, tired = 0;
};

void Add(Row& sum, const Row& r) {
    sum.packages += r.packages;
    sum.downed += r.downed;
    sum.released += r.released;
    sum.prevented += r.prevented;
    sum.arms += r.arms;
    sum.covered_h += r.covered_h;
    sum.hits += r.hits;
    sum.lost += r.lost;
    sum.ready_min += r.ready_min;
    sum.needs += r.needs;
    sum.tired += r.tired;
}

void Print(const char* who, unsigned seed, const Row& r, double n) {
    const std::string s = seed > 0 ? std::to_string(seed) : std::string("mean");
    std::printf("| %s | %s | %.1f | %.1f | %.1f | %.1f | %.1f | %.1f | %.1f | %.1f | %.0f | %.2f | %.1f |\n", who, s.c_str(), r.packages / n, r.downed / n,
                r.released / n, r.prevented / n, r.arms / n, r.covered_h / n, r.hits / n, r.lost / n, r.ready_min / n, r.needs / n, r.tired / n);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::printf("usage: mission_balance <data dir> [--hours 12] [--seeds 2] [--no-needs] [adversary ...]\n");
        return 2;
    }
    const std::string data = argv[1];
    double hours = 12.0;
    unsigned seeds = 2;
    bool needs = true;
    std::vector<std::string> wars;
    for (int i = 2; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--hours" && i + 1 < argc) {
            hours = std::atof(argv[++i]);
        } else if (a == "--seeds" && i + 1 < argc) {
            seeds = static_cast<unsigned>(std::atoi(argv[++i]));
        } else if (a == "--no-needs") {
            needs = false;
        } else {
            wars.push_back(a);
        }
    }
    campaign::CampaignsData cd;
    std::string e;
    if (!campaign::LoadCampaignsData(data, "campaign/campaigns.json", cd, &e)) {
        std::fprintf(stderr, "%s\n", e.c_str());
        return 1;
    }
    if (wars.empty()) {
        for (const campaign::CampaignAdversary& a : cd.adversaries) {
            if (a.playable) wars.push_back(a.id);
        }
    }
    std::printf("%.0f game hours a run, needs %s\n\n", hours, needs ? "on" : "off");
    std::printf("| War | Seed | Packages at the battery | Downed by it | Release flights | Prevented | ARMs fired | Covered h | Hits on the covered | Vehicles lost | Ready min | Needs factor | Tired reports |\n");
    std::printf("|---|---|---|---|---|---|---|---|---|---|---|---|---|\n");
    for (const std::string& war : wars) {
        Row sum;
        unsigned runs = 0;
        for (unsigned seed = 1; seed <= seeds; ++seed) {
            campaign::MissionSessionDef md;
            campaign::CampaignSave header;
            if (!campaign::NewCampaign(cd, war, data, "battery_commander", md, header, &e)) {
                std::fprintf(stderr, "%s: %s\n", war.c_str(), e.c_str());
                return 1;
            }
            md.seed = seed;
            md.hours = hours;
            md.seams = false;
            if (!needs) md.needs.clear();
            campaign::MissionSession s;
            if (!s.Start(md, data, &e)) {
                std::fprintf(stderr, "%s seed %u: %s\n", war.c_str(), seed, e.c_str());
                return 1;
            }
            ScenarioRunner& r = s.Runner();
            while (!r.Finished() && r.Time() < hours * 3600.0) s.Step(0.1);
            Row row;
            for (const campaign::PackageLedger& p : s.Outcomes().Packages()) {
                row.packages += 1.0;
                row.downed += p.downed_by_battery;
                row.released += p.release_flights;
                row.prevented += p.Prevented();
                row.arms += p.arms_fired;
            }
            for (const campaign::CoveredAsset& a : s.Outcomes().Assets()) {
                row.covered_h += a.covered_h;
                row.hits += a.hits;
            }
            if (r.GetBattery() != nullptr) {
                for (const Battery::Vehicle& v : r.GetBattery()->Vehicles()) row.lost += v.destroyed ? 1.0 : 0.0;
            }
            row.ready_min = r.TaskReadyS() >= 0.0 ? r.TaskReadyS() / 60.0 : -1.0;
            row.needs = r.NeedsFactor();
            row.tired = s.TiredReports();
            Print(war.c_str(), seed, row, 1.0);
            std::fflush(stdout);
            if (runs == 0) sum = row;
            else Add(sum, row);
            ++runs;
        }
        if (runs > 1) Print(war.c_str(), 0, sum, static_cast<double>(runs));
    }
    return 0;
}
