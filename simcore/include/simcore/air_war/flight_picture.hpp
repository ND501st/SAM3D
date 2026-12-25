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
// A nearby wingman may be just astern. Cover ahead along the reported
// course instead of reversing through the formation to reach a stale fix.
inline Vec3 CoverRendezvous(Vec3 self,Vec3 wing,Vec3 course) {
    course.z=0.;
    return wing+course.Normalized()*std::clamp(5500.-(self-wing).HorizontalLength()*.5,1500.,5000.);
}

// Compare reports delivered to ONE desk, at a common observation time.
// A second return inside the resolution cell is advisory only. A missing
// height cannot distinguish an otherwise coincident pair.
inline bool OverlappingReports(const command::SectorReport& a,const command::SectorReport& b) {
    if (a.subject==b.subject || a.subject.empty() || b.subject.empty()) return false;
    const double dt=(b.observed-a.observed)*3600.;
    if (std::abs(dt)>12.01) return false;
    const auto delta=dt>=0.?a.pos+a.estimated_velocity*dt-b.pos:a.pos-b.estimated_velocity*(-dt)-b.pos;
    const auto cell=std::clamp(.6*std::hypot(a.sigma,b.sigma),350.,2000.);
    return delta.HorizontalLength()<cell && (a.pos.z<=0. || b.pos.z<=0. || std::abs(delta.z)<600.);
}

struct FlightCue {
    std::string subject,source;
    Vec3 point{};
    double observed=-1.;
    int raid=-1;
    bool visual=false,identified=false,local=false,trail=false;
    bool relief=false; // friendly rendezvous, never a target report
    // Controller estimate carried by a copied warning, never a local fix.
    Vec3 course{};
    double motion=0.;
    bool confirmed=false,controllerTrack=false,unknownHeight=false;
    double Age(double h) const { return 3600.*(h-observed); }
    bool Valid(double h) const { return !subject.empty() && Age(h)>=-1.e-5 && Age(h)<=90.0001; }
    // A controller call normally spends 30 seconds in the circuit.
    // Match the original fix projected to the current observation, never
    // the route or a whole package. A bare voice grid expires sooner.
    bool Correlates(const std::string& id,double h,Vec3 localFix) const {
        if (trail || relief || id!=subject || !Valid(h)) return false;
        const bool motionFix=motion>=.20 && course.HorizontalLength()>=25.;
        if (Age(h)>(motionFix?45.001:24.001)) return false;
        const auto error=point+(motionFix?course*Age(h):Vec3{})-localFix;
        return ((unknownHeight && controllerTrack && motionFix) || std::abs(error.z)<=2200.) &&
            error.HorizontalLength()<=
            (motionFix?std::min(6000.,2500.+Age(h)*100.):3000.);
    }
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
    // A peer call updates a track before different threats compete for
    // attention. A nearby old position must not win over its own update.
    bool Readable(double h) const { return Valid(h) && Age(h)<=45.; }
    void ReceivePeer(const FlightCue& cue,Vec3 here,double h,const std::string& current) {
        if (!cue.Readable(h)) return;
        if (!Readable(h)) { *this=cue;return; }
        if (subject==cue.subject) {
            if (cue.observed>observed) *this=cue;
            return;
        }
        Consider(cue,here,h,current);
    }
    void Consider(const FlightCue& cue,Vec3 here,double h,const std::string& current) {
        if (!cue.Valid(h)) return;
        const double a=Priority(here,h,current),b=cue.Priority(here,h,current);
        if (b>a || (b==a && cue.subject<subject)) *this=cue;
    }
};

// One successfully received declaration per pilot and subject. Positions
// are in metres, times in campaign hours. Reports are never local fixes.
struct DeclaredTrack {
    double issued=-1.,last=-1.;
    Vec3 point{};
    int fixes=0;
    void Copy(const FlightCue& cue) {
        if (!cue.confirmed || cue.trail || cue.relief || cue.subject.empty() || cue.observed<=issued) return;
        issued=last=cue.observed;point=cue.point;fixes=0;
    }
    bool Match(double h,const Vec3& observation,bool mixed,bool friendly) {
        if (issued<0.) return false;
        const double gap=(h-last)*3600.;
        if (friendly || gap>30.0001 || (h-issued)*3600.>180.0001 ||
            (observation-point).Length()>1500.+400.*std::max(0.,gap)) {
            *this={};
            return false;
        }
        if (gap<0.) return false;
        // A merge or a short coast requires re-establishing local
        // continuity. Neither can extend the original declaration time.
        if (gap>10.0001 || mixed) fixes=0;
        if (gap>0. && !mixed) ++fixes;
        point=observation;last=h;
        return fixes>=2;
    }
};

// Only an accepted motion estimate may replace a fighter order. The raw
// position remains useful to the desks and to a pilot looking for a threat.
struct VectorPolicy {
    using Plot=command::SectorReport;
    static double Quality(const Plot& r,double h) {
        const double age=(h-r.observed)*3600.;
        if (r.friendly || r.subject.empty() || age<-.0001 || age>90.0001 ||
            r.estimated_velocity.HorizontalLength()<25. || r.sigma<=0.) return 0.;
        return r.confidence*std::max(0.,1.-age/120.)/(1.+r.sigma/4000.);
    }
    static bool Approve(const Plot& r,const Vec3& projected,double h,const Plot* current=nullptr) {
        const double q=Quality(r,h);
        if (q<.14 || (projected-r.pos).HorizontalLength()<=1.) return false;
        if (!current || current->subject.empty()) return true;
        if (r.observed<=current->observed) return false;
        const double prior=Quality(*current,h);
        // A new radar may resolve a different member. A different flight in
        // the same raid must not silently inherit the active intercept.
        const auto group=[](const std::string& s){return s.substr(0,s.find("/member/"));};
        if (prior>0. && group(r.subject)!=group(current->subject)) return false;
        return q>=prior*.85;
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
    std::string covered{}; // already under control or locally tracking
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
    bool selective=false;
    // Tactical corroboration is per addressed flight AND subject. Navigation
    // still chooses a single cue. Never extend the observation time on receipt.
    std::map<std::pair<std::string,std::string>,FlightCue> confirmations;
    void Remember(const std::string& to,const FlightCue& cue) {
        if (cue.relief || cue.trail || (!cue.controllerTrack && !cue.confirmed)) return;
        auto& old=confirmations[{to,cue.subject}];
        if (cue.observed>old.observed) old=cue;
    }
private:
    std::map<std::string,command::SectorReport> control_,observations_,stationFixes_;
    std::map<std::string,double> warned_;
    bool Brief(const std::string& to,const VoiceStation& rx,const command::SectorReport& r,
               double h,FlightCue& cue) {
        if (rx.covered==r.subject) return false;
        const double range=(rx.point-r.pos).Length();
        // Routine raw sightings stay at the post. Permit one close, fresh
        // warning when there is no recent, better course for this contact.
        const bool track=rx.enemy && VectorPolicy::Quality(r,h)>=.14;
        const auto key=to+"|"+cue.subject;
        if (cue.Age(h)>45.0001 || range>(track?45000.:12000.) ||
            (warned_.count(key) && h<warned_.at(key))) return false;
        if (track) {cue.course=r.estimated_velocity;cue.motion=r.confidence;}
        warned_[key]=h+(track?60.:120.)/3600.;
        return true;
    }
public:
    std::map<std::string,FlightCue> copied,relief;
    bool Distinct(const std::string& post,const command::SectorReport& fix) const {
        const auto prefix=post+"|";
        for (auto i=stationFixes_.lower_bound(prefix);i!=stationFixes_.end() &&
             i->first.compare(0,prefix.size(),prefix)==0;++i)
            if (OverlappingReports(fix,i->second)) return false;
        return true;
    }
    const command::SectorReport* StationFix(const std::string& post,const std::string& subject) const {
        const auto it=stationFixes_.find(post+"|"+subject);
        return it==stationFixes_.end() || !Distinct(post,it->second)?nullptr:&it->second;
    }
    bool Report(int tick,const std::string& id,const FlightCue& cue) {
        const auto node=nodes.find(id);
        if (!cue.local || cue.trail || node==nodes.end() || cue.subject.empty()) return false;
        // Local surveillance exists even while the voice channel is busy.
        // Pilot relays enter Accept(), never this independent record.
        if (selective && node->second.reach>0. && !cue.relief) {
            auto& track=stationFixes_[id+"|"+cue.subject];
            if (track.subject.empty() || cue.observed>track.observed) {
                command::SectorReport fix;
                fix.subject=cue.subject;fix.source=id;fix.pos=cue.point;fix.observed=cue.observed;
                fix.sigma=node->second.airborne?1000.:1500.;fix.manual=!node->second.airborne;
                fix.MeasureCourse(track);
            }
        }
        const auto key=id+"/"+cue.subject;
        if (next_[key]>tick) return false;
        next_[key]=tick+3;
        auto report=cue;
        if (selective && !cue.relief) {
            command::SectorReport fix;
            fix.subject=cue.subject;fix.source=id;fix.pos=cue.point;
            fix.sigma=cue.visual?500.:1000.;fix.observed=cue.observed;
            fix.MeasureCourse(observations_[key]);
            report.course=fix.estimated_velocity;report.motion=fix.confidence;
        }
        pending_.push_back({id,{},node->second,report,tick});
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
        for (auto it=confirmations.begin();it!=confirmations.end();)
            if (it->second.Age(h)>45.) it=confirmations.erase(it);else ++it;
        for (auto it=next_.begin();it!=next_.end();) {
            if (it->second<=tick) it=next_.erase(it);else ++it;
        }
        if (selective) {
            for (auto it=warned_.begin();it!=warned_.end();)
                if (it->second<=h) it=warned_.erase(it);else ++it;
            for (auto* history:{&control_,&observations_,&stationFixes_})
                for (auto it=history->begin();it!=history->end();)
                    if ((h-it->second.observed)*3600.>180.) it=history->erase(it);else ++it;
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
            bool distinct=true;
            const auto title=item.cue.relief?"Escort relief":origin.airborne?"AWACS warning":(relayed || origin.reach>0.)?"Ground control warning":"Flight net";
            if (++busy[circuit]>origin.capacity) {
                if (item.cue.Age(h)<60.) later.push_back(item);
                continue;
            }
            command::SectorReport report;
            const auto send=[&](const std::string& to,const VoiceStation& rx,const std::string& kind) {
                const bool ok=command::VoiceReadable(origin.point,rx.point,roll(tx+"/"+to+"/"+item.cue.subject));
                const auto& p=item.cue.point;
                auto text=std::string("Aircraft · grid ")+std::to_string(std::lround(p.x/1000.))+" E "+
                    std::to_string(std::lround(p.y/1000.))+" N · "+std::to_string(std::lround(p.z/500.)*500)+
                    " m · age "+std::to_string(std::lround(item.cue.Age(h)))+" s";
                if (item.cue.relief) text="Cover "+item.cue.subject+" · "+text;
                if (selective && !item.cue.relief)
                    text+=" · "+(report.subject.empty()?command::CourseText(item.cue.course,item.cue.motion):report.Heading());
                if (!report.subject.empty()) text+=distinct && !relayed && origin.enemy && VectorPolicy::Quality(report,h)>=.14?
                    " · controller track":" · advisory only · maintain course";
                if (relayed) text+=" · via "+item.from;
                command::AirGroundMessage m{h,tx,to,kind,text,origin.point,rx.point};
                m.received=ok;
                log(m,origin.enemy);
                return ok;
            };
            if (selective && origin.reach>0. && !item.cue.relief) {
                auto& prior=control_[tx+"|"+item.cue.subject];
                report.subject=item.cue.subject;report.observed=item.cue.observed;
                report.pos=item.cue.point;report.manual=!origin.airborne;
                report.sigma=report.manual?1500.:1000.;
                if (!prior.subject.empty()) {
                    if (report.observed<=prior.observed) continue;
                    report.UpdateMotion(prior);
                }
                if (item.cue.motion>report.confidence) {
                    report.estimated_velocity=item.cue.course;report.confidence=item.cue.motion;
                }
                report.estimated_velocity=command::ReportedCourse(report.estimated_velocity,report.confidence);
                if (VectorPolicy::Quality(prior,h)>VectorPolicy::Quality(report,h)) continue;
                prior=report;
                distinct=Distinct(tx,report);
            }
            for (const auto& entry:nodes) {
                const auto& to=entry.first;
                const auto& rx=entry.second;
                if (rx.enemy!=origin.enemy || to==tx || to==item.from || rx.reach>0.) continue;
                if (origin.reach>0.) {
                    if (!origin.Covers(rx) || (relayed && (item.pilotFlight.empty()?rx.net==item.origin.net:to==item.pilotFlight))) continue;
                } else if (rx.net!=origin.net || rx.net.empty()) continue;
                auto cue=item.cue;
                if (!report.subject.empty() && !Brief(to,rx,report,h,cue)) continue;
                if ((cue.point-rx.point).Length()>80000. || !send(to,rx,title)) continue;
                cue.local=cue.visual=cue.identified=false;
                cue.controllerTrack=distinct && !relayed && !report.subject.empty() && VectorPolicy::Quality(report,h)>=.14;
                cue.source=std::string(title)+" · "+tx+(!item.pilotFlight.empty()?" via "+item.from:"");
                auto& p=cue.point;
                p={1000.*std::round(p.x/1000.),1000.*std::round(p.y/1000.),500.*std::round(p.z/500.)};
                Remember(to,cue);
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
