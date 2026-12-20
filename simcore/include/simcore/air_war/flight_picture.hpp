// Campaign air picture. Only local observations and copied calls enter the
// ranking. Distances, circuit assignments and delays are gameplay estimates.
#pragma once
#include "simcore/command/sector_board.hpp"
#include <map>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>

namespace simcore::airwar {
struct FlightCue {
    std::string subject,source;
    Vec3 point{};
    double observed=-1.;
    int raid=-1;
    bool visual=false,identified=false,local=false,trail=false;
    bool relief=false; // friendly rendezvous, never a target report
    double Age(double h) const { return 3600.*(h-observed); }
    bool Valid(double h) const { return !subject.empty() && Age(h)>=-1.e-5 && Age(h)<=90.0001; }
    std::string Evidence() const {
        return !local?source:trail?"Possible contrail":identified?"Visual identification":visual?"Visual contact":"Onboard radar";
    }
    double Priority(Vec3 here,double h,const std::string& current) const {
        if (!Valid(h)) return -1.e9;
        const auto range=(point-here).Length();
        const bool direct=local && !trail;
        return (direct?3.:trail?-2.:0.)+(identified?1.:0.)+(subject==current?.8:0.)
            +(direct && range<=6000.?4.:0.)-range/4000.-Age(h)/20.;
    }
    void Consider(const FlightCue& cue,Vec3 here,double h,const std::string& current) {
        if (!cue.Valid(h)) return;
        const double a=Priority(here,h,current),b=cue.Priority(here,h,current);
        if (b>a || (b==a && cue.subject<subject)) *this=cue;
    }
};

// Move across the protected aircraft's path first. The inputs are a
// friendly position and a dated estimate, never an opponent's future route.
inline Vec3 ScreenPoint(Vec3 friendly,Vec3 plot,Vec3 velocity,double age,bool shortRange) {
    const double speed=velocity.HorizontalLength();
    if (speed>450.) velocity=velocity*(450./speed);
    const auto estimate=plot+velocity*std::clamp(age+15.,0.,45.);
    const auto delta=estimate-friendly;
    const auto reach=std::min(shortRange?9000.:18000.,delta.HorizontalLength()*.55);
    auto point=friendly+delta*(reach/std::max(1.,delta.HorizontalLength()));
    point.z=std::max(300.,plot.z);
    return point;
}

struct VoiceStation {
    std::string net;
    Vec3 point{};
    bool enemy=false;
    double reach=0.; // positive only at a controller
    bool airborne=false;
    int capacity=1;
    bool Covers(const VoiceStation& other) const {
        return enemy==other.enemy && (point-other.point).Length()<=reach;
    }
};

class FlightVoice {
    struct Call {
        std::string from,via;
        VoiceStation origin;
        FlightCue cue;
        int sent;
        std::string pilotFlight{};
    };
    std::vector<Call> pending_;
    std::map<std::string,int> next_;
public:
    using Nodes=std::map<std::string,VoiceStation>;
    Nodes nodes;
    std::map<std::string,FlightCue> copied,relief;
    bool Report(int tick,const std::string& id,const FlightCue& cue) {
        const auto node=nodes.find(id);
        if (!cue.local || cue.trail || node==nodes.end() || cue.subject.empty()) return false;
        const auto key=id+"/"+cue.subject;
        if (next_[key]>tick) return false;
        next_[key]=tick+3;
        pending_.push_back({id,{},node->second,cue,tick});
        return true;
    }
    // Only a copied first-hand report may enter this controller's queue.
    // Keep the observing pilot and original fix time through the downlink.
    bool Accept(int tick,const std::string& post,const FlightCue& report,const std::string& flight) {
        const auto node=nodes.find(post);
        if (node==nodes.end() || node->second.reach<=0. || report.source.empty() ||
            report.local || report.subject.empty() || report.trail || report.identified || report.visual) return false;
        const auto sender=nodes.find(flight);
        if (sender==nodes.end() || sender->second.enemy!=node->second.enemy) return false;
        const auto key=post+"/"+report.subject;
        if (next_[key]>tick) return false;
        next_[key]=tick+3;
        pending_.push_back({report.source,post,sender->second,report,tick,flight});
        return true;
    }
    // A reported loss cancels only older queued warnings for this exact
    // track at the addressed post. No package-wide or global kill credit.
    void StandDown(const std::string& post,const std::string& subject,double when) {
        pending_.erase(std::remove_if(pending_.begin(),pending_.end(),[&](const Call& call) {
            return (call.via.empty()?call.from:call.via)==post &&
                call.cue.subject==subject && call.cue.observed<=when && !call.cue.relief;
        }),pending_.end());
    }
    // One tick to copy a direct call, two via control. A relay cannot
    // rebroadcast a warning as its own sighting or refresh its age.
    template<class Roll,class Log>
    void Deliver(int tick,double h,Roll roll,Log log) {
        copied.clear();relief.clear();
        for (auto it=next_.begin();it!=next_.end();) {
            if (it->second<=tick) it=next_.erase(it);else ++it;
        }
        std::vector<Call> later;
        std::map<std::string,int> busy;
        for (const auto& item:pending_) {
            if (item.sent>=tick) {later.push_back(item);continue;}
            if (!item.cue.Valid(h) || item.cue.Age(h)>=90.-1.e-6) continue;
            const bool relayed=!item.via.empty();
            const auto tx=relayed?item.via:item.from;
            const auto post=nodes.find(tx);
            if (post==nodes.end() || (!relayed && post->second.net!=item.origin.net)) continue;
            const auto& origin=post->second;
            const auto circuit=origin.reach>0.?tx:origin.net;
            const auto title=item.cue.relief?"Escort relief":origin.airborne?"AWACS warning":(relayed || origin.reach>0.)?"Ground control warning":"Flight net";
            if (++busy[circuit]>origin.capacity) {
                if (item.cue.Age(h)<60.) later.push_back(item);
                continue;
            }
            const auto send=[&](const std::string& to,const VoiceStation& rx,const std::string& kind) {
                const bool ok=command::VoiceReadable(origin.point,rx.point,roll(tx+"/"+to+"/"+item.cue.subject));
                const auto& p=item.cue.point;
                auto text=std::string("Aircraft · grid ")+std::to_string(std::lround(p.x/1000.))+" E "+
                    std::to_string(std::lround(p.y/1000.))+" N · "+std::to_string(std::lround(p.z/500.)*500)+
                    " m · age "+std::to_string(std::lround(item.cue.Age(h)))+" s";
                if (item.cue.relief) text="Cover "+item.cue.subject+" · "+text;
                if (relayed) text+=" · via "+item.from;
                command::AirGroundMessage m{h,tx,to,kind,text,origin.point,rx.point};
                m.received=ok;
                log(m,origin.enemy);
                return ok;
            };
            for (const auto& entry:nodes) {
                const auto& to=entry.first;
                const auto& rx=entry.second;
                if (rx.enemy!=origin.enemy || to==tx || to==item.from || rx.reach>0.) continue;
                if (origin.reach>0.) {
                    if (!origin.Covers(rx) || (relayed && (item.pilotFlight.empty()?rx.net==item.origin.net:to==item.pilotFlight))) continue;
                } else if (rx.net!=origin.net || rx.net.empty()) continue;
                if ((item.cue.point-rx.point).Length()>80000. || !send(to,rx,title)) continue;
                auto cue=item.cue;
                cue.local=cue.visual=cue.identified=false;
                cue.source=std::string(title)+" · "+tx+(!item.pilotFlight.empty()?" via "+item.from:"");
                auto& p=cue.point;
                p={1000.*std::round(p.x/1000.),1000.*std::round(p.y/1000.),500.*std::round(p.z/500.)};
                (cue.relief?relief:copied)[to].Consider(cue,rx.point,h,{});
            }
            if (relayed || origin.reach>0.) continue;
            // Address the closest available controlling post. Failed
            // uplinks cannot create downlinks.
            auto best=nodes.end();
            for (auto it=nodes.begin();it!=nodes.end();++it) {
                const auto& rx=it->second;
                if (rx.reach<=0. || !rx.Covers(origin)) continue;
                if (best==nodes.end() || (rx.point-origin.point).Length()<(best->second.point-origin.point).Length()) best=it;
            }
            if (best!=nodes.end() && send(best->first,best->second,item.cue.relief?"Request escort relief":"Flight lead · air report"))
                later.push_back({item.from,best->first,origin,item.cue,tick});
        }
        pending_=std::move(later);
    }
};
} // namespace simcore::airwar
