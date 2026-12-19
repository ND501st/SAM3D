// Offline duty officer. The live session has its own battery commander.
// Use only current friendly returns and sector priorities delivered to the regiment.
// Weighting, duration, placement and relief thresholds are gameplay estimates.
#pragma once
#include "simcore/campaign/ad_strategy.hpp"
#include "simcore/review.hpp"

namespace simcore::campaign {
class ReliefWatch {
    struct Duty {
        std::string formation;
        double until=0.;
    };
    std::map<std::string,Duty> duties_;
public:
    void Review(airwar::AirCampaign& war,const AdStrategy& ad,int post,review::Recorder* recorder) {
        const int chief=ad.CommanderIndex("army_ad_chief");
        const auto* ground=war.Ground();
        if (!ground || chief<0 || post<0) return;
        const auto& pic=ground->Picture(groundwar::Side::Ours);
        const auto& line=war.FrontLine();
        const auto& forms=ground->Formations();
        const double h=war.Now();
        const auto& traits=ad.Def(chief).traits;
        const auto& objects=war.Data().theatre.objects;
        double best=0.;
        std::size_t chosen=objects.size();
        Vec3 goal{};
        std::string supported,task;
        for (std::size_t j=0;j<pic.units.size() && j<forms.size();++j) {
            const auto& report=pic.units[j];
            if (report.source!=groundwar::PictureSource::Own || report.out || report.sector<0 ||
                h<report.observed_h || h-report.observed_h>6. || static_cast<std::size_t>(report.sector)>=line.SectorCount()) continue;
            const auto& id=forms[j].unit.id;
            bool covered=false;
            for (const auto& duty:duties_)
                if (duty.second.formation==id && duty.second.until>h) covered=true;
            if (covered) continue;
            const auto k=static_cast<std::size_t>(report.sector);
            const auto priority=ad.PriorityKnownBy(chief,post,report.sector);
            const auto& sector=line.Sector(k);
            const double along=.5*(sector.from_m+sector.to_m);
            const double offset=pic.line_m.empty()?0.:pic.line_m[std::min(pic.line_m.size()-1,
                static_cast<std::size_t>(std::max(0.,along/line.StationSpacing())))];
            const auto aim=line.PointAt(along)+line.InwardNormal(along)*(offset+18000.);
            double pressure=0.;
            for (const auto& e:pic.units)
                if (!e.out && e.sector==report.sector && e.source!=groundwar::PictureSource::Own &&
                    e.source!=groundwar::PictureSource::None && e.source!=groundwar::PictureSource::Prior &&
                    h>=e.observed_h && h-e.observed_h<6.) pressure+=1./(1.+h-e.observed_h);
            if (priority==SectorPriority::Economy && pressure==0.) continue;
            for (std::size_t i=0;i<objects.size();++i) {
                const auto& o=objects[i];
                if (!o.mobile || o.decoy || o.defence.system!="osa") continue;
                const auto& st=war.Truth()[i];
                auto& old=duties_[o.id];
                if (old.until>h || st.overrun || st.march || st.function<.5 || st.missiles==0 ||
                    (o.player && war.Marching())) continue;
                const double distance=airwar::Dist2d(st.pos,aim);
                if (distance<6000. || (old.formation==id && distance<25000.)) continue;
                const auto to=st.pos+(aim-st.pos)*std::min(1.,28000./distance);
                if (line.DistanceTo(to)<8000.) continue;
                const double score=1.+pressure*(.5+traits.boldness)+(priority==SectorPriority::Economy?0.:1.)
                    +std::min(1.,(h-old.until)/48.)-distance/250000.;
                if (score<=best) continue;
                best=score;chosen=i;goal=to;supported=id;
                task=std::string(priority==SectorPriority::Offence?"Forward duty":pressure>0.?"Reinforce":"Sector relief")+
                    " · "+id+" · sector "+std::to_string(k+1);
            }
        }
        if (chosen==objects.size()) return;
        const auto& unit=objects[chosen];
        const auto from=war.Truth()[chosen].pos;
        if (!(unit.player?war.BatteryRoadOrder(goal):war.MoveUnit(unit.id,goal))) return;
        duties_[unit.id]={supported,h+12.+12.*traits.rigidity};
        if (recorder) recorder->Attachment(h,unit.id,from,task,supported);
    }
};
} // namespace simcore::campaign
