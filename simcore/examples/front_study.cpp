// Offline paired campaign study. See docs/fronts/GROUND_MANOEUVRE.md.
// front_study [nato|warsaw_pact] [days] [seed] [optional recording prefix or --control]
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#define SIMCORE_FRONT_STUDY
#include "simcore/air_war.hpp"
#include "simcore/review.hpp"
#include "simcore/command.hpp"
#include "simcore/campaign/relief_watch.hpp"

using namespace simcore::airwar;
namespace {
struct Study : ReviewObserver {
    std::unique_ptr<simcore::review::Recorder> log;
    bool control=false;
    bool Withhold(const Package& p,const ObjectState& site,double h) override {
        if (!control) return false;
        std::printf("withheld,%.6f,%d,%s,%s,%.5f\n",h,p.id,p.interdiction.c_str(),site.id.c_str(),site.function);
        return true;
    }
    int hour=-1;
    std::size_t planned=0;
    void Frame(const AirCampaign& game,bool) override {
        const auto h=static_cast<int>(game.Now()+1.e-8);
        if (hour==h) return;
        hour=h;
        if (log) log->FrontFrame(game);
        const auto& line=game.FrontLine();
        std::printf("front,%d",h);
        for (std::size_t j=0;j<line.StationCount();++j)
            std::printf(",%.3f,%.3f,%.3f",line.StationOffset(j),line.ContactPoint(j).x,line.ContactPoint(j).y);
        std::puts("");
        while (planned<game.Packages().size()) {
            const auto& p=game.Packages()[planned++];
            if (!p.interdiction.empty())
                std::printf("plan,%d,%d,%.2f,%s,%s\n",h,p.id,p.tot_h,p.interdiction.c_str(),p.target_object.c_str());
        }
        std::fflush(stdout);
    }
    void Strike(const Package& p,std::size_t fi,const ObjectState& site,double h,const std::string& w,double before) override {
        if (log) log->Strike(p,fi,site,h,w,before);
        if (p.interdiction.empty() || before<=site.function || site.id!=p.target_object) return;
        std::printf("hit,%.6f,%d,%s,%s,%.5f,%.5f\n",h,p.id,p.interdiction.c_str(),site.id.c_str(),before,site.function);
        std::fflush(stdout);
    }
    void VehicleChanged(const simcore::groundwar::GroundWar& g,const std::string& id,double h) override {
        if (log) static_cast<ReviewObserver&>(*log).VehicleChanged(g,id,h);
    }
    void Leg(const Package&,const PackageRun&,std::size_t,std::size_t,std::size_t,std::size_t,std::size_t,std::size_t,bool) override {}
    void Weapons(const Package&,std::size_t,const ObjectState&,double,int,bool,const simcore::Vec3&,const std::string&,std::size_t) override {}
    void Intercept(const Package&,const RearServices&,const ScrambleOffer&,const AbstractFightResult&,const simcore::Vec3&,double) override {}
    void Jam(const Package&,const ObjectState&,double,const RadarInterference&) override {}
    void Collection(const ObjectState&,double,bool,double) override {}
    void Outcome(const Package&,const PackageOutcome&,double) override {}
};
}
int main(int argc,char** argv) {
    if (argc!=4 && argc!=5) return 2;
    const std::string data="data",enemy=argv[1];
    const int days=std::atoi(argv[2]);
    const auto seed=static_cast<unsigned>(std::atoi(argv[3]));
    if ((enemy!="nato" && enemy!="warsaw_pact") || days<1 || days>14) return 2;
    AirWarData d;
    std::string error;
    if (!LoadAirWarData(data, "air_war/theatre_pannonia_supply.json", "air_war/faction_" + enemy + ".json", d, &error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }

    d.continuous_duty=true;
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
    {
        if (!simcore::command::LoadChainData(data,"command/chain_pannonia.json",chain,&error)) {
            std::fprintf(stderr,"%s\n",error.c_str());
            return 1;
        }
        net.Init(chain,seed,d.theatre.start_hour);
        simcore::command::GiveTheatreSky(net,d.theatre);
        feed.Bind(&net);
        war->SetOrderSource(feed.OrderSource());
    }

    auto observer=std::make_shared<Study>();
    observer->control=argc==5 && std::string(argv[4])=="--control";
    simcore::campaign::ReliefWatch watch;
    for (int day=1;day<=days;++day) {
        if (argc==5 && !observer->control) {
            observer->log=std::make_unique<simcore::review::Recorder>(
                std::string(argv[4])+"."+std::to_string(day),"Front study");
            if (!observer->log->Good()) return 1;
            if (day>1) observer->log->FrontFrame(*war);
        }
        if (day==1) war->Observe(observer);
        for (int h=day*24-18;h<=24*day;h+=6) {
            bool mission;
            do {
                mission=war->Advance(h);
                if (mission) war->SkipPlayerMission();
                feed.Pump(*war);
            } while (mission);
            if (!war->Supply().Rear().Balanced() || war->Now()+1.e-6<h) return 1;
            if (h<days*24) watch.Review(*war,feed.Ad(),chain.PositionIndex("rgt_commander"),nullptr);
            observer->Frame(*war,true);
        }
        if (observer->log) {
            observer->log->Close();
            if (!observer->log->Good()) return 1;
            observer->log.reset();
        }
    }
    return 0;
}
