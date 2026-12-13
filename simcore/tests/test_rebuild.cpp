#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "simcore/air_war/campaign.hpp"
#include "simcore/air_war/save.hpp"
#include "test_framework.hpp"

using namespace simcore;
using namespace simcore::airwar;

namespace {
const std::string kData = SIMCORE_DATA_DIR;

AirWarData District() {
    AirWarData d;
    std::string e;
    if (!LoadAirWarData(kData, "air_war/theatre_pannonia.json", "air_war/faction_warsaw_pact.json", d, &e)) std::printf("    %s\n", e.c_str());
    return d;
}

TheatreObject Object(const char* id, ObjectKind kind, double east_m, double repair_h) {
    TheatreObject o;
    o.id = id;
    o.name = id;
    o.kind = kind;
    o.pos = Vec3{east_m, 0.0, 0.0};
    o.repair_h = repair_h;
    return o;
}
}  // namespace

SC_TEST("rebuild (13.5): the engineers take the crossings first, fetch materials, drive there and work; a raid on them") {
    const AirWarData d = District();
    TuningTable t = d.tuning;
    t.values["rebuild.teams"] = 1.0;
    const std::vector<TheatreObject> objects = {Object("depot", ObjectKind::MaterialsDepot, 0.0, 48.0),
                                                Object("bridge_a", ObjectKind::Bridge, 20000.0, 10.0),
                                                Object("factory", ObjectKind::Factory, 5000.0, 4.0),
                                                Object("bridge_b", ObjectKind::Bridge, 40000.0, 10.0),
                                                Object("sam", ObjectKind::SamSite, 1000.0, 4.0)};
    std::vector<ObjectState> truth;
    for (const TheatreObject& o : objects) {
        ObjectState s;
        s.id = o.id;
        s.pos = o.pos;
        truth.push_back(s);
    }
    const auto wreck = [&truth](int i, double h) {
        truth[static_cast<std::size_t>(i)].function = 0.0;
        truth[static_cast<std::size_t>(i)].wrecked_h = h;
    };
    wreck(2, 0.0);  // the factory, first wrecked
    wreck(3, 1.0);
    wreck(1, 0.5);
    wreck(4, 0.0);  // a unit: not the engineers'
    RebuildWorks works;
    std::vector<RebuildNews> news;
    works.Step(2.0, 1.0, objects, truth, t, news);
    // The crossing wrecked first, although the factory went before it; 20 km from the depot by road.
    const double road_h = 20000.0 * 1.3 / 5.6 / 3600.0;
    SC_EXPECT(news.size() == 1 && news[0].kind == RebuildNews::Kind::Sent && news[0].object == 1);
    SC_EXPECT_NEAR(news[0].hours, road_h + 10.0, 1e-9);
    double now = 3.0;
    while (truth[1].function <= 0.0 && now < 30.0) {
        news.clear();
        works.Step(now, 1.0, objects, truth, t, news);
        now += 1.0;
    }
    SC_EXPECT_NEAR(truth[1].function, t.Get("repair.restored_function"), 1e-9);
    SC_EXPECT(now - 1.0 >= 2.0 + road_h + 10.0 - 1.0 && now - 1.0 <= 2.0 + road_h + 10.0 + 1e-9);
    // The same hour the team set off for the other crossing, from the first by way of the depot.
    SC_EXPECT(news.size() == 2 && news[0].kind == RebuildNews::Kind::Opened && news[1].kind == RebuildNews::Kind::Sent && news[1].object == 3);
    SC_EXPECT_NEAR(news[1].hours, (20000.0 + 40000.0) * 1.3 / 5.6 / 3600.0 + 10.0, 1e-9);
    // A raid before the team is there does nothing to it; one while it works takes it for a day.
    const double start = works.Teams()[0].start_h;
    news.clear();
    works.Struck(3, start - 0.5, start - 0.5, t, news);
    SC_EXPECT(news.empty() && works.Teams()[0].site == 3);
    works.Struck(3, start + 1.0, start + 1.0, t, news);
    SC_EXPECT(news.size() == 1 && news[0].kind == RebuildNews::Kind::TeamLost && works.Teams()[0].site == -1);
    news.clear();
    works.Step(start + 2.0, 1.0, objects, truth, t, news);
    SC_EXPECT(news.empty());  // reforming
    // Back a day later, with the materials depot wrecked: the crossing still comes before the depot, and with nothing to
    // draw on it takes three times as long.
    truth[0].function = 0.0;
    truth[0].wrecked_h = start + 2.0;
    news.clear();
    works.Step(start + 1.0 + t.Get("rebuild.team_lost_h") + 0.1, 1.0, objects, truth, t, news);
    SC_EXPECT(news.size() == 1 && news[0].object == 3);
    SC_EXPECT_NEAR(news[0].hours, 0.0 + 30.0, 1e-9);     // where it was, on what is there: 3 x 10 h
}

SC_TEST("rebuild (13.5): a campaign with engineers rebuilds the same way again when loaded") {
    AirWarData d = District();
    d.tuning.values["rebuild.mode"] = 1.0;
    AirCampaign c;
    SC_EXPECT(c.Init(d, 11));
    while (c.Now() < 72.0) {
        if (c.Advance(72.0)) c.SkipPlayerMission();
    }
    int engineer_lines = 0;
    for (const JournalEntry& j : c.Journal()) engineer_lines += j.who == "engineers" ? 1 : 0;
    std::printf("    %d engineer entries in three days\n", engineer_lines);
    AirCampaign again;
    std::string e;
    SC_EXPECT(LoadCampaignJson(SaveCampaignJson(c, "air_war/theatre_pannonia.json", "air_war/faction_warsaw_pact.json"), kData, again, &e));
    if (!e.empty()) std::printf("    %s\n", e.c_str());
    SC_EXPECT_NEAR(again.Data().tuning.Get("rebuild.mode"), 1.0, 1e-12);
    SC_EXPECT(again.Journal().size() == c.Journal().size());
    bool same = again.Journal().size() == c.Journal().size();
    for (std::size_t i = 0; same && i < c.Journal().size(); ++i) same = c.Journal()[i].text == again.Journal()[i].text;
    SC_EXPECT(same);
}
