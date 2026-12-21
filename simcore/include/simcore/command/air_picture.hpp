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
            r.confidence=0.;r.estimated_velocity={};
            if (prev!=history.end()) {
                const auto& base=prev->second;
                const double dt=(r.observed-base.observed)*3600.;
                if (dt>=9.999) r.UpdateMotion(base);
                else {r.confidence=base.confidence;r.estimated_velocity=base.estimated_velocity;}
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
public:
    const Board& National() const {return national_;}
    const Board& Sectors() const {return sectors_;}
    bool Pending() const {return !incoming_.empty() || !upstream_.empty() || !national_.empty() || !sectors_.empty();}
    void Send(AirPlot p) {
        if (p.fix.controller.empty() || p.fix.subject.empty() || p.fix.due<p.fix.observed) return;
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
            if (!Merge(sectors_,p.desk+"/"+p.Group(),p,h,serial_)) continue;
            notify(p,false,false);
            if (hq.empty()) continue;
            p.desk=hq;
            upstream_.emplace(h+relay_s/3600.,std::move(p));
        }
        while (!upstream_.empty() && upstream_.begin()->first<=h+1.e-10) {
            auto p=upstream_.begin()->second;upstream_.erase(upstream_.begin());
            if (hq.empty() || hq!=p.desk || !available(p.fix.receiver) || h>=p.Expiry()) continue;
            const auto key=p.Group();
            if (!national_.count(key) && national_.size()>=80) {
                auto oldest=std::min_element(national_.begin(),national_.end(),[](const auto& l,const auto& r) {
                    if (l.second.advisory!=r.second.advisory) return l.second.advisory;
                    return l.second.fix.observed<r.second.fix.observed;
                });
                if (p.advisory && !oldest->second.advisory) continue;
                notify(oldest->second,true,true);motion_.erase(oldest->first);national_.erase(oldest);
            }
            if (Merge(national_,key,p,h,serial_)) notify(p,true,false);
        }
    }
};
} // namespace simcore::command
