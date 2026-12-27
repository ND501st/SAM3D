// Record the same seven-day ground exercise with or without a rear outage.
// This fixture has no aircraft. Use supply_balance for actual campaign strikes.
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
#include "simcore/air_war.hpp"
#include "simcore/ground_war.hpp"
#include "simcore/review.hpp"

int main(int argc,char** argv) {
    using namespace simcore;
    using namespace airwar;
    using namespace groundwar;
    const bool outage=argc==5 && std::string(argv[4])=="--rear-outage";
    if (argc!=4 && !outage) {
        std::fprintf(stderr,"ground_rotation data_dir faction output.samlog [--rear-outage]\n");
        return 2;
    }
    const std::string side=argv[2];
    constexpr unsigned seed=6;
    std::string error;
    AirWarData data;
    auto tables=std::make_shared<GroundWarData>();
    if (!LoadAirWarData(argv[1],"air_war/theatre_pannonia_supply.json","air_war/faction_"+side+".json",data,&error) ||
        !LoadGroundWarData(argv[1],side,*tables,&error)) {
        std::fprintf(stderr,"%s\n",error.c_str());
        return 1;
    }
    LineOfContact line;
    const auto* front=data.theatre.FrontFor(data.faction.front);
    if (!front) return 1;
    line.Build(*front,data.tuning.Get("air_front.station_m"));
    auto game=std::make_unique<GroundWar>();
    if (!game->Build(tables,line,data.theatre,data.country.get(),seed,&error,true)) {
        std::fprintf(stderr,"%s\n",error.c_str());
        return 1;
    }
    game->StartVehicles(line,true,true,true,true,true,&data.theatre,true);
    if (!game->FieldCycle()) return 1;
    std::vector<ObjectState> truth(data.theatre.objects.size());
    std::vector<airwar::Weather> weather(30,airwar::Weather::Clear);
    GroundEnv env;
    env.theatre=&data.theatre;env.truth=&truth;env.weather=&weather;
    review::Recorder observer(argv[3],outage?"Ground exercise with simulated rear outage":"Ground exercise");
    if (!observer.Good()) return 1;
    std::vector<std::string> last(game->Formations().size());
    std::puts("hour,formation,order,strength,capacity,handovers,refits,losses_inflicted,surrendered");
    for (int h=0;h<=168;++h) {
        // A controlled experiment. Apply one step of damage after the
        // brigade assembles, then restore all providers at the same time.
        if (outage && (h==11 || h==73)) {
            for (std::size_t k=0;k<truth.size();++k) {
                const auto& site=data.theatre.objects[k];
                using K=ObjectKind;
                if (site.id=="polna_barracks" || site.kind==K::Headquarters || site.kind==K::CommandPost ||
                    site.kind==K::Factory || site.kind==K::Depot || site.kind==K::MaterialsDepot || site.kind==K::Refinery)
                    truth[k].function=h==11?.5:1.;
            }
        }
        game->Step(h,env,line);
        game->ServiceVehicles(h,[](const Hull&,int){return true;});
        observer.GroundFrame(*game,line,data,seed);
        for (std::size_t i=0;i<last.size();++i) {
            if (h%24 && h!=11 && h!=73 && last[i]==game->Movement(i)) continue;
            last[i]=game->Movement(i);
            const auto& f=game->Formations()[i];
            const auto& r=game->Field(i);
            std::printf("%d,%s,%s,%.4f,%.4f,%d,%d,%d,%d\n",h,f.unit.id.c_str(),last[i].c_str(),
                        f.unit.Fraction(),r.work,r.handovers,r.tours,r.victories,r.surrendered);
        }
    }
    observer.Close();
    return observer.Good()?0:1;
}
