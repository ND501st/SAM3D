#include <memory>
#include "simcore/air_war/save.hpp"
#include "test_framework.hpp"

namespace {
using namespace simcore::airwar;
SC_TEST("signal service: a saved handoff reproduces each workstation with pilot rules enabled") {
    const std::string path=SIMCORE_DATA_DIR;
    const std::string theatre="air_war/theatre_pannonia_supply.json",side="air_war/faction_nato.json";
    AirWarData d;
    std::string error;
    SC_EXPECT(LoadAirWarData(path,theatre,side,d,&error));
    auto live=std::make_unique<AirCampaign>();
    SC_EXPECT(live->Init(d,6,&error));
    if (!live->Lines().Enabled()) {SC_EXPECT(false);return;}
    const auto at=d.theatre.Find("rgt_cp")->pos;
    SC_EXPECT(live->NotePlotSlip("21/7",at,at,0.));
    bool compared=false;
    for (int t=1;t<=85;++t) {
        live->Advance(t/3600.);
        if (compared || live->AirTraffic().corps.empty()) continue;
        const auto& office=*live->AirTraffic().corps.begin();
        if (!office.second.entry.served || office.second.control.served) continue;
        auto copy=std::make_unique<AirCampaign>();
        const auto save=SaveCampaignJson(*live,theatre,side);
        SC_EXPECT(LoadCampaignJson(save,path,*copy,&error));
        SC_EXPECT(copy->Data().dynamic_identity && copy->Data().vector_discipline &&
                  copy->Data().tactical_handoff && copy->Lines().Def().workshops);
        for (int tick=t;tick<=85;++tick) {
            live->Advance(tick/3600.);copy->Advance(tick/3600.);
            const auto& journal=copy->AirTraffic().corps;
            if (!journal.count(office.first)) {SC_EXPECT(false);return;}
            const auto& other=journal.at(office.first);
            SC_EXPECT(office.second.entry.served==other.entry.served);
            SC_EXPECT(office.second.control.served==other.control.served);
            SC_EXPECT(office.second.board.size()==other.board.size());
            SC_EXPECT(live->AirTraffic().delivered==copy->AirTraffic().delivered);
            SC_EXPECT(live->NationalAirPicture().size()==copy->NationalAirPicture().size());
        }
        SC_EXPECT(copy->AirTraffic().delivered==1);
        SC_EXPECT(SaveCampaignJson(*live,theatre,side)==SaveCampaignJson(*copy,theatre,side));
        compared=true;
        break;
    }
    SC_EXPECT(compared);
    auto old=SaveCampaignJson(*live,theatre,side);
    const auto key=old.find("signal_service");
    if (key==std::string::npos) {SC_EXPECT(false);return;}
    old.replace(key,14,"older_option");
    auto legacy=std::make_unique<AirCampaign>();
    SC_EXPECT(LoadCampaignJson(old,path,*legacy,&error));
    SC_EXPECT(legacy->Lines().Enabled() && !legacy->Lines().Def().workshops);
    SC_EXPECT(legacy->AirTraffic().corps.empty());
}
}
