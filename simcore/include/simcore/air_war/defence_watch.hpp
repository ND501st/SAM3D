// Campaign command game model. Loss returns travel separately from orders.
// Named leaders and personality traits come from the existing AD strategy file.
#pragma once
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "simcore/air_war/state.hpp"
#include "simcore/air_war/officers.hpp"
#include "simcore/command/air_lines.hpp"

namespace simcore::airwar {

struct DefenceWatch {
    struct Desk {
        Officer officer;
        bool adopted=false;
        int next_review=0;
        double chance=0.,roll=0.;
        void Assign(const DefenceCommander& profile,const AirWarData& d,unsigned seed) {
            officer.def.name=profile.name;
            officer.def.traits=profile.traits;
            auto draw=Rng(seed).Fork(Fnv1a("watch/"+profile.name));
            officer.def.skills.planning=Clamp01(.30+.45*profile.traits.methodical+draw.Uniform(-.12,.22));
            if (const auto* perk=d.Quirk(draw.Chance(.5)?"pattern_breaker":"by_the_book")) officer.quirks.push_back(*perk);
        }
        double Willingness(int losses) const {
            const auto& t=officer.def.traits;
            return std::clamp(.34+.30*officer.Effective(officer.def.skills.planning)+.20*t.creativity+
                .16*t.methodical-.16*t.rigidity-.13*t.boldness+
                (officer.HasQuirk("pattern_breaker")?.08:officer.HasQuirk("by_the_book")?-.06:0.)+
                .035*std::min(losses,10),.10,.96);
        }
    };
    struct Delivery {
        command::AirCircuit path;
        double sent_h=0.;
        std::string post;
    };
    Desk national,army;
    std::map<std::string,Delivery> pending;
    std::map<std::string,Delivery> orders;
    std::set<std::string> confirmed,damaged_sites,service_returns;
    int warning_losses=0,fire_losses=0;
    // Unique equipment casualties, never detections, rumours, ammunition
    // expenditure, voluntary silence, jamming, power cuts or packing.
    static bool Qualifies(const FireEquipment& p) {
        return p.role=="search" || p.role=="height" || p.role=="guidance" ||
               p.role=="telar" || p.role=="launcher" || p.model=="zsu_23_4";
    }
    bool Threshold() const {
        return warning_losses>=2 || fire_losses>=3 || (confirmed.size()>=3 && damaged_sites.size()>=2);
    }
    bool Confirm(const std::string& site,const FireEquipment& item) {
        if (!Qualifies(item) || !confirmed.insert(item.id).second) return false;
        damaged_sites.insert(site);
        if (item.role=="search" || item.role=="height") ++warning_losses;
        else ++fire_losses;
        return true;
    }
    static double Draw(unsigned seed,const std::string& key,int hour) {
        return Rng(seed).Fork(Fnv1a("ad-watch/"+key+"/"+std::to_string(hour))).Uniform();
    }
    static bool Received(const Delivery& letter,const command::AirLines& net,const std::string& post,double h) {
        return h>letter.sent_h && letter.post==post && net.Held(letter.path,letter.sent_h,h);
    }
    template<class Emit>
    void Review(Desk& desk,int hour,unsigned seed,Emit& emit) {
        if (desk.adopted || hour<desk.next_review || !Threshold()) return;
        const auto& who=desk.officer;
        desk.chance=desk.Willingness(static_cast<int>(confirmed.size()));
        desk.roll=Draw(seed,who.def.name,hour);
        desk.adopted=desk.roll<desk.chance;
        desk.next_review=hour+(who.def.traits.rigidity>.6?6:4);
        emit(who.def.name,desk.adopted?"Restricted watch ordered":"Routine watch retained",
            std::to_string(warning_losses)+" search or height sets and "+std::to_string(fire_losses)+
            " combat elements reported lost · "+(who.quirks.empty()?"Duty officer":who.quirks.front().name)+
            " · adoption "+std::to_string(static_cast<int>(100.*desk.chance))+
            "% · draw "+std::to_string(static_cast<int>(100.*desk.roll))+"%");
    }
    static WatchOrder Order(const Desk& desk,unsigned seed,const std::string& id,int hour) {
        const auto& t=desk.officer.def.traits;
        const double conservative=.25+.35*(1.-t.boldness)+.20*t.methodical;
        WatchOrder watch;
        watch.mode=Draw(seed,id+"/mode",hour)<conservative?WatchOrder::Reserve:WatchOrder::Intermittent;
        watch.phase=static_cast<unsigned>(Draw(seed,id+"/phase",hour)*12.);
        watch.issued_h=hour;
        return watch;
    }
};

} // namespace simcore::airwar
