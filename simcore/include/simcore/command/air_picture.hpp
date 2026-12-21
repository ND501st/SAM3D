// Pannonian air defence reporting. Time is campaign hours. Local evidence,
// sector receipt and national receipt are separate events. See campaign/23.
#pragma once
#include "simcore/command/sector_board.hpp"

namespace simcore::command {
enum class AirSource { Radar, Battery, Pilot, Observer };
struct AirPlot {
    SectorReport fix;
    AirSource kind=AirSource::Radar;
    std::string description,desk;
    double received=-1.,sector_h=-1.,height_h=-1.;
    unsigned number=0;
    bool advisory=false,withdrawn=false;
    // Confidence in the presence of traffic, separate from motion or affiliation.
    bool checked=false,confidence_update=false;
    bool course_reported=false;
    std::string witnesses;
    unsigned observers=0;
    bool other_intel=false;
    double Reliability() const {
        if (checked && kind==AirSource::Observer)
            return other_intel?.60:observers>=3?.50:observers==2?.35:.10;
        if (observers) return advisory?.45:.90;
        return advisory?.25:.80;
    }
    double PlanningWeight() const {
        if (checked && kind==AirSource::Observer)
            return other_intel?.40:observers>=3?.30:observers==2?.20:0.;
        if (observers) return advisory?.30:1.10;
        return advisory?.20:1.;
    }
    // Flight association is a campaign abstraction. A raid can produce
    // multiple independent tracks. Only the local number is displayed.
    std::string Group() const {return fix.subject.substr(0,fix.subject.find("/member/"));}
    bool Usable(double h) const {
        return !withdrawn && !advisory && !fix.friendly && fix.raid>=0 && h>=fix.observed &&
            (h-fix.observed)*3600.<=90.0001;
    }
    double Expiry() const {
        return advisory?received+120./3600.:fix.observed+90./3600.;
    }
    const char* Channel() const {
        switch (kind) {
        case AirSource::Pilot:return "Pilot voice";
        case AirSource::Battery:return "Battery report";
        case AirSource::Observer:return "Ground sighting";
        default:return fix.manual?"Manual plot":"Vozdukh-1M";
        }
    }
};

// Game estimates. Distance to a staffed exchange matters more for a
// civilian than for a crew that already has a military reporting circuit.
enum class Watcher { Civilian, Reservist, Sentry, GunCrew };
struct GroundWatch {
    Watcher role;
    double Detection(double metres,double agl,double light) const {
        const double training=role==Watcher::Civilian?.23:role==Watcher::Reservist?.48:.70;
        return training*std::clamp(light,0.,1.)*std::clamp(1.-metres/11000.,0.,1.)*
            std::clamp(1.-agl/9500.,0.,1.);
    }
    double Recognition(double metres,double agl,double light) const {
        const double training=role==Watcher::Civilian?.32:role==Watcher::Reservist?.55:.83;
        return training*std::clamp(light,0.,1.)*std::clamp(1.-metres/7500.,0.,1.)*
            std::clamp(1.-agl/5000.,0.,1.);
    }
    double Delay(double town_m,double draw) const {
        const auto km=std::max(0.,town_m)/1000.;
        switch (role) {
        case Watcher::Civilian:return 180.+15.*km+180.*draw;
        case Watcher::Reservist:return 90.+8.*km+90.*draw;
        case Watcher::Sentry:return 45.+3.*km+45.*draw;
        default:return 20.+km+35.*draw;
        }
    }
};

class AirPicture {
public:
    using Board=std::map<std::string,AirPlot>;
private:
    Board sectors_,national_;
    std::multimap<double,AirPlot> incoming_,upstream_;
    unsigned serial_=0;
    bool corroborate_=true;
    struct Evidence {
        double observed,sigma;
        Vec3 pos;
        std::string source;
        bool ground,friendly;
    };
    // Preserve the original observer, even when a report travels through two desks.
    // A site's own radar and sentry are conservatively counted as one source.
    struct File {
        std::vector<Evidence> reports;
        std::string desk;
        std::size_t receiver=0;
        bool national=false;
    };
    std::map<std::string,File> files_;
    double prune_h_=0.;
    static std::string Origin(const std::string& source) {
        if (source.rfind("tail/",0)==0 || source.rfind("watch/",0)==0) return source;
        return source.substr(0,source.find('/'));
    }
    static void Assess(AirPlot& track,const File& file) {
        track.checked=true;track.witnesses.clear();track.observers=0;track.other_intel=false;
        const auto& fix=track.fix;
        const bool ground=track.kind==AirSource::Observer;
        if (ground) track.observers=1;
        const auto origin=Origin(fix.source);
        std::map<std::string,const Evidence*> unique;
        for (const auto& e:file.reports) {
            if ((!ground && !e.ground) || e.friendly!=fix.friendly || e.source==origin) continue;
            const double dt=std::abs(e.observed-fix.observed)*3600.;
            if (dt>60.0001) continue;
            const double distance=std::hypot(e.pos.x-fix.pos.x,e.pos.y-fix.pos.y);
            const double gate=std::min(12000.,std::max(1500.,fix.sigma+e.sigma)+200.*dt);
            if (distance>gate) continue;
            auto& selected=unique[e.source];
            if (!selected || (selected->ground && !e.ground)) selected=&e;
        }
        for (const auto& item:unique) {
            const auto& e=*item.second;
            if (e.ground) ++track.observers;
            else track.other_intel=true;
            if (!track.witnesses.empty()) track.witnesses+=", ";
            track.witnesses+=e.source;
        }
    }
    // Several sites can refresh a plot just seconds apart. Keep a longer
    // baseline per member at each desk so frequent returns do not erase speed.
    std::map<std::string,std::map<std::string,SectorReport>> motion_;
    bool Merge(Board& board,const std::string& key,AirPlot& p,double h,unsigned& serial) {
        auto it=board.find(key);
        if (it!=board.end()) {
            const auto& prior=it->second;
            const auto& old=prior.fix;
            auto& r=p.fix;
            if ((old.observed>r.observed && (!prior.advisory || p.advisory)) || (p.advisory && !prior.advisory)) return false;
            if (old.observed==r.observed && prior.advisory==p.advisory &&
                old.sigma<=r.sigma && (!old.height_source.empty() || r.height_source.empty())) return false;
            p.number=prior.number;
            if (!prior.advisory && !p.advisory) {
                if (r.height_source.empty() && prior.height_h>=0. && (h-prior.height_h)*3600.<=40.) {
                    r.height_source=old.height_source;r.pos.z=old.pos.z;p.height_h=prior.height_h;
                }
            }
        } else p.number=++serial;
        if (!p.advisory) {
            auto& r=p.fix;
            auto& history=motion_[key];
            auto prev=history.find(r.subject);
            const double reported=r.confidence;
            const auto course=r.estimated_velocity;
            r.confidence=0.;r.estimated_velocity={};
            if (prev!=history.end()) {
                const auto& base=prev->second;
                const double dt=(r.observed-base.observed)*3600.;
                if (dt>=9.999) r.UpdateMotion(base);
                else {r.confidence=base.confidence;r.estimated_velocity=base.estimated_velocity;}
            }
            // A sector may receive a measured course before it has enough
            // observations of its own. Do not manufacture a second sample.
            if (p.course_reported && reported>r.confidence && course.HorizontalLength()>=10.) {
                r.confidence=reported;r.estimated_velocity=course;
            }
            if (prev==history.end() || (r.observed-prev->second.observed)*3600.>=9.999)
                history[r.subject]=r;
            if (p.height_h>=0. && (h-p.height_h)*3600.>40.0001) {
                r.height_source.clear();r.pos.z=0.;p.height_h=-1.;
            }
        }
        p.received=h;
        board[key]=p;
        return true;
    }
    // Even an older observation may independently support the retained fix.
    // Publish a confidence-only change without retiming or re-sending that fix.
    template<class Notify>
    bool Receive(Board& board,const std::string& key,AirPlot& p,double h,bool national,Notify& notify) {
        const bool accepted=!p.confidence_update && Merge(board,key,p,h,serial_);
        if (corroborate_) {
            auto& file=files_[key];
            file.desk=p.desk;file.receiver=p.fix.receiver;file.national=national;
            const auto& r=p.fix;
            if (!r.source.empty() && h-r.observed<=1./3.) {
                file.reports.push_back({r.observed,r.sigma,r.pos,Origin(r.source),
                                        p.kind==AirSource::Observer,r.friendly});
            }
            auto& retained=board.at(key);
            const auto prior=retained.Reliability();
            Assess(retained,file);
            if (!accepted && prior!=retained.Reliability()) {
                auto update=retained;
                update.confidence_update=true;
                notify(update,national,false);
            }
        }
        if (accepted) notify(board.at(key),national,false);
        return accepted;
    }
public:
    void Corroboration(bool enabled) {corroborate_=enabled;}
    const Board& National() const {return national_;}
    const Board& Sectors() const {return sectors_;}
    bool Pending() const {return !incoming_.empty() || !upstream_.empty() || !national_.empty() || !sectors_.empty();}
    void Send(AirPlot p) {
        if (p.fix.controller.empty() || p.fix.subject.empty() || p.fix.due<p.fix.observed) return;
        if (p.kind==AirSource::Observer) p.advisory=true;
        if (!p.fix.height_source.empty()) p.height_h=p.fix.observed;
        incoming_.emplace(p.fix.due,std::move(p));
    }
    void ReportLoss(const std::string& post,const std::string& subject,double h) {
        // A copied loss for one aircraft cannot erase its whole flight.
        for (auto& entry:sectors_) {
            auto& p=entry.second;
            if (p.desk==post && p.fix.subject==subject && p.fix.observed<=h) p.withdrawn=true;
        }
        for (auto it=upstream_.begin();it!=upstream_.end();) {
            const auto& r=it->second.fix;
            if (r.controller==post && r.subject==subject && r.observed<=h) it=upstream_.erase(it);
            else ++it;
        }
        for (auto it=incoming_.begin();it!=incoming_.end();) {
            const auto& r=it->second.fix;
            if (r.controller==post && r.subject==subject && r.observed<=h) it=incoming_.erase(it);
            else ++it;
        }
    }
    // notify(plot,national,lost) is recording only. Never depend on a viewer.
    template<class Available,class Notify>
    void Step(double h,const std::string& hq,double relay_s,Available available,Notify notify) {
        // Delayed calls may match a historical plot, but never resurrect it.
        const bool prune=h>=prune_h_;
        if (prune) prune_h_=h+30./3600.;
        for (auto it=files_.begin();it!=files_.end();) {
            auto& file=it->second;
            auto& reports=file.reports;
            if (prune) reports.erase(std::remove_if(reports.begin(),reports.end(),[h](const Evidence& e){
                return h-e.observed>1./3.;
            }),reports.end());
            if (reports.empty() || (file.national?file.desk!=hq:!available(file.receiver))) it=files_.erase(it);
            else ++it;
        }
        const auto expire=[&](Board& board,bool top) {
            for (auto it=board.begin();it!=board.end();) {
                const auto& p=it->second;
                if (p.withdrawn || h+1.e-10>=p.Expiry() || (top?p.desk!=hq:!available(p.fix.receiver))) {
                    notify(p,top,true);motion_.erase(it->first);it=board.erase(it);
                } else ++it;
            }
        };
        expire(sectors_,false);expire(national_,true);
        while (!incoming_.empty() && incoming_.begin()->first<=h+1.e-10) {
            auto p=incoming_.begin()->second;incoming_.erase(incoming_.begin());
            auto& r=p.fix;
            if (!available(r.receiver) || (h-r.due)*3600.>90.) continue;
            p.advisory|=(h-r.observed)*3600.>=90.;
            p.desk=r.controller;p.sector_h=h;
            const bool accepted=Receive(sectors_,p.desk+"/"+p.Group(),p,h,false,notify);
            if (!accepted) {
                if (!corroborate_ || p.kind!=AirSource::Observer) continue;
                // Forward the original sighting as evidence, never the sector's conclusion.
                p.received=h;p.confidence_update=true;
            }
            if (hq.empty()) continue;
            p.desk=hq;
            upstream_.emplace(h+relay_s/3600.,std::move(p));
        }
        while (!upstream_.empty() && upstream_.begin()->first<=h+1.e-10) {
            auto p=upstream_.begin()->second;upstream_.erase(upstream_.begin());
            if (hq.empty() || hq!=p.desk || !available(p.fix.receiver) || h>=p.Expiry()) continue;
            const auto key=p.Group();
            if (p.confidence_update && !national_.count(key)) continue;
            if (!national_.count(key) && national_.size()>=80) {
                auto oldest=std::min_element(national_.begin(),national_.end(),[](const auto& l,const auto& r) {
                    if (l.second.advisory!=r.second.advisory) return l.second.advisory;
                    return l.second.fix.observed<r.second.fix.observed;
                });
                if (p.advisory && !oldest->second.advisory) continue;
                notify(oldest->second,true,true);motion_.erase(oldest->first);national_.erase(oldest);
            }
            Receive(national_,key,p,h,true,notify);
        }
    }
};
} // namespace simcore::command
