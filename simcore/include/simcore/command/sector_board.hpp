// Strategic warning net. A radar return, a sector board entry and an order
// delivered to a pilot are separate records. Time is campaign hours.
#pragma once
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>
#include "simcore/command/own_flights.hpp"

namespace simcore::command {
// Course over the ground (east, north), not the aircraft's nose or a bearing
// from the observer. Round before sharing, so the receiving desk and the
// words in the report have the same precision.
inline int CourseStep(double confidence) {return confidence>=.7?5:confidence>=.4?15:45;}
inline int CourseDegrees(const Vec3& velocity,double confidence) {
    const int step=CourseStep(confidence);
    const auto degrees=std::atan2(velocity.x,velocity.y)*180./3.141592653589793;
    return (360+step*static_cast<int>(std::lround(degrees/step)))%360;
}
inline std::string CourseText(const Vec3& velocity,double confidence) {
    if (confidence<=0. || velocity.HorizontalLength()<1.) return "Heading unknown";
    const auto deg=CourseDegrees(velocity,confidence);
    return std::string(confidence>=.7?"Heading ":confidence>=.4?"Estimated heading ":"Rough heading ")+
        (deg<10?"00":deg<100?"0":"")+std::to_string(deg)+"°";
}
inline Vec3 ReportedCourse(Vec3 velocity,double confidence,double bias_deg=0.) {
    const double speed=velocity.HorizontalLength();
    if (confidence<=0. || speed<10. || speed>500.) return {};
    const auto degrees=std::atan2(velocity.x,velocity.y)*180./3.141592653589793+bias_deg;
    const int step=CourseStep(confidence);
    const double rounded=std::round(degrees/step)*step*3.141592653589793/180.;
    return Vec3{std::sin(rounded),std::cos(rounded),0.}*std::max(25.,25.*std::round(speed/25.));
}
struct SectorReport {
    Vec3 pos;
    std::string source;
    int raid=-1;
    std::size_t receiver=0, station=0;
    Vec3 sensor, post;
    std::string controller;
    double observed=0., due=0., sigma=0.;
    bool manual=false;
    std::string subject{},height_source{};
    double sweep_s=0.;
    bool friendly=false;
    Vec3 estimated_velocity{};
    double confidence=0.;
    double height_observed_h=-1.;  // Independent of horizontal observation time.
    static constexpr double height_lifetime_h=40./3600.;
    void AgeHeight(double h) {
        if (height_observed_h>=0. && h+1.e-10>=height_observed_h+height_lifetime_h) {
            height_source.clear();pos.z=0.;height_observed_h=-1.;
        }
    }
    void UpdateMotion(const SectorReport& old) {
        const double dt=(observed-old.observed)*3600.;
        if (dt<9.999 || dt>120.001 || raid!=old.raid || subject!=old.subject) return;
        auto delta=pos-old.pos;delta.z=0.;
        const double speed=delta.Length()/dt;
        if (speed<25. || speed>500.) return;
        const double error=std::hypot(sigma,old.sigma);
        const auto v=delta*(1./dt);
        const bool stable=old.confidence>0. && (v-old.estimated_velocity).Length()<130.;
        const double trust=delta.Length()/(delta.Length()+error+1.);
        confidence=std::clamp(trust*(manual?.85:1.)*(stable?1.2:old.confidence>0.?.45:.85),0.,.98);
        estimated_velocity=stable?old.estimated_velocity*.55+v*.45:v;
    }
    // Repeated noisy samples need a useful baseline. Never combine
    // different aircraft in a formation, receivers, or out-of-order fixes.
    void MeasureCourse(SectorReport& anchor) {
        if (!anchor.subject.empty() && anchor.subject==subject && anchor.source==source &&
            anchor.raid==raid) {
            const double seconds=(observed-anchor.observed)*3600.;
            if (seconds<0.) return;
            if (seconds<9.999) {
                confidence=anchor.confidence;estimated_velocity=anchor.estimated_velocity;
                return;
            }
            UpdateMotion(anchor);
            estimated_velocity=ReportedCourse(estimated_velocity,confidence);
        }
        anchor=*this;
    }
    std::string Heading() const {return CourseText(estimated_velocity,confidence);}
    // Sector planning alone may use a rough course. Limit the influence
    // of old sightings and never change the original observation.
    Vec3 PlanningPoint(double h) const {
        const double age=(h-observed)*3600.;
        if (age<0. || age>180. || confidence<=0. || estimated_velocity.HorizontalLength()<1.) return pos;
        const double weight=std::min(1.,confidence*1.5)*(1.-age/180.);
        return pos+estimated_velocity*(std::min(90.,age+45.)*weight);
    }
    Vec3 Project(const Vec3& fighter,double h,double speed,double draw) const {
        const double age=(h-observed)*3600.;
        if (age<0. || age>=150. || speed<=0. || draw>=confidence*(1.-age/180.)) return pos;
        const auto current=pos+estimated_velocity*age;
        // Solve horizontal arrival times directly. Iterating flight time oscillates
        // on reciprocal courses, particularly when both aircraft are equally fast.
        auto offset=current-fighter;
        offset.z=0.;
        const double range2=offset.LengthSquared();
        if (range2<1.) return current;
        const double along=Dot(offset,estimated_velocity);
        const double disc=along*along+(speed*speed-estimated_velocity.LengthSquared())*range2;
        if (disc<0.) return pos;
        const double divisor=std::sqrt(disc)-along;
        if (divisor<=0.) return pos;
        return current+estimated_velocity*std::min(240.-age,range2/divisor);
    }
};

struct AirGroundMessage {
    double time;
    std::string from,to,title,text;
    Vec3 origin,destination;
    std::string listener{}, fragment{};
    Vec3 receiver{};
    bool received=true;
};

// Strategic estimates, not optical equipment specifications. A contact
// at the limit of visibility cannot be classified by silhouette.
enum class VisualLevel { None, Detected, Identified };
inline VisualLevel VisualLook(double slant_m,bool aircraft,double visibility) {
    const double limit=(aircraft?9500.:6500.)*visibility;
    if (slant_m>limit || visibility<=0.) return VisualLevel::None;
    return slant_m<=limit*.48?VisualLevel::Identified:VisualLevel::Detected;
}
// Fictional gameplay priors. Only applied after the recognition gate.
// One keyed draw persists through an encounter. A clearer look can correct
// the assessment without rerolling every time the recorder takes a sample.
inline double RecognitionRisk(double range_m,bool aircraft,double visibility,bool contested) {
    const double reach=(aircraft?9500.:6500.)*.48*std::max(.01,visibility);
    const double edge=std::clamp(range_m/reach,0.,1.);
    return std::clamp(.02+.14*edge*edge+.12*(1.-visibility)+(contested?.04:0.),0.,.35);
}
// One decision per pass, independent of the recognition draw. Only
// unclassified movement is eligible. No blind release or known friend.
inline double UncertainReleaseChance(VisualLevel level,double range_m,double visibility,bool friend_seen) {
    if (level!=VisualLevel::Detected || visibility<=0.) return 0.;
    const double clarity=std::clamp((1.-range_m/(6500.*visibility))/.52,0.,1.);
    return (.10+.45*clarity)*visibility*(friend_seen?.4:1.);
}
struct VisualAssessment {
    int last=-2;
    double roll=0.;
    bool mistaken=false;
    bool Update(int tick,double chance,double draw) {
        if (tick>last+1) roll=draw;
        last=tick;
        mistaken=roll<chance;
        return mistaken;
    }
};
struct VisualReport {
    std::string observer,subject,label;
    Vec3 estimate;
    double observed;
    bool enemy,aircraft,identified;
    bool assessed_friendly=false, error=false, correction=false;
    double risk=0.;
    std::string actual{};
    std::string heading{};
};

// Same effective-earth convention as the campaign's abstract radio.
// Readability fades near the horizon. The draw is supplied by the caller.
inline bool VoiceReadable(Vec3 a,Vec3 b,double draw) {
    const double reach=4120.*(std::sqrt(std::max(2.,a.z))+std::sqrt(std::max(2.,b.z)));
    const double fraction=std::hypot(a.x-b.x,a.y-b.y)/reach;
    return fraction<1. && draw<std::clamp(1.04-.34*fraction*fraction,0.,1.);
};

class SectorBoard {
    std::vector<SectorReport> pending_;
    std::map<int,SectorReport> board_, guidance_;
    std::map<int,double> latest_;
    std::map<std::pair<int,std::string>,SectorReport> fixes_;
public:
    // Independent sensor errors precede the command network.
    // Independent keyed errors preserve replay and leave combat draws untouched.
    static SectorReport Measure(const GciDef& rules, unsigned seed, int tick, SectorReport report) {
        GciDef service=rules;
        service.automated=rules.automated && !report.manual;
        report.manual=!service.automated;
        OwnGciPicture station;
        const auto key=(static_cast<std::uint64_t>(tick)*1000003ull+static_cast<unsigned>(report.raid)) ^
            (report.subject.empty()?0ull:em::StringKey(report.source+"|"+report.subject));
        station.Init(service,report.sensor,seed,key);
        const double t=report.observed*3600.;
        station.Observe(t,{{report.raid,{},report.pos,{},false,false}},{});
        report.due=report.observed+station.AgeS(1)/3600.;
        const auto sample=station.At(report.due*3600.);
        if (sample.empty()) {report.raid=-1;return report;}
        report.pos=sample.front().pos;
        report.sigma=service.error_m;
        return report;
    }
    // A copied visual loss report can retire a specific older track only.
    // The package and other posts may still have independent contacts.
    void StandDown(const std::string& post,const std::string& subject,double h) {
        if (subject.empty()) return;
        const auto matches=[&](const SectorReport& r) {
            return r.controller==post && r.subject==subject && r.observed<=h;
        };
        pending_.erase(std::remove_if(pending_.begin(),pending_.end(),matches),pending_.end());
        for (auto* records:{&board_,&guidance_}) for (auto it=records->begin();it!=records->end();) {
            if (matches(it->second)) it=records->erase(it);
            else ++it;
        }
    }
    void Send(const SectorReport& report) {
        if (report.raid>=0 && !report.controller.empty()) pending_.push_back(report);
    }
    template<class Available,class Received>
    void Step(double h,Available available,Received received) {
        // A controller can pass on only the picture from the previous update.
        for (auto& item:board_) item.second.AgeHeight(h);
        guidance_=board_;
        for (auto it=guidance_.begin();it!=guidance_.end();) {
            if (!available(it->second.receiver) || h-it->second.due>90./3600.) it=guidance_.erase(it);
            else ++it;
        }
        // An older manual return cannot overwrite a newer automated report.
        for (auto it=pending_.begin();it!=pending_.end();) {
            if (it->due>h+1e-10) {++it;continue;}
            auto r=*it;
            it=pending_.erase(it);
            const auto old=latest_.find(r.raid);
            if (!available(r.receiver) || h-r.due>90./3600. ||
                (old!=latest_.end() && old->second>=r.observed)) continue;
            const auto key=std::make_pair(r.raid,r.subject);
            const auto prior=fixes_.find(key);
            if (prior!=fixes_.end()) r.UpdateMotion(prior->second);
            if (prior==fixes_.end() || (r.observed-prior->second.observed)*3600.>=9.999) fixes_[key]=r;
            r.AgeHeight(h);
            latest_[r.raid]=r.observed;
            board_[r.raid]=r;
            received(r);
        }
        for (auto it=board_.begin();it!=board_.end();) {
            if (!available(it->second.receiver) || h-it->second.due>90./3600.) it=board_.erase(it);
            else ++it;
        }
    }
    const std::map<int,SectorReport>& Guidance() const {return guidance_;}
    const std::map<int,SectorReport>& Entries() const {return board_;}
};
} // namespace simcore::command
