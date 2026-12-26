// Pannonian air defence reporting. Time is campaign hours. Local evidence,
// sector receipt and national receipt are separate events. See campaign/23.
#pragma once
#include "simcore/command/air_lines.hpp"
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
    int transfer_stage=0;
    double wire_h=-1.;
    std::string intermediate;
    AirCircuit leg{Bearer::Local,0},uplink{Bearer::Local,0};
    double submitted_h=0.;
    bool hand_copy=false,hq_copy=false,booked=false,integrated=false;
    bool alternate_hq=false,post_copy=false;
    // Confidence in the presence of traffic, separate from motion or affiliation.
    bool checked=false,confidence_update=false;
    bool course_reported=false;
    bool height_expired=false;
    double HeightExpiry() const {return height_h<0.?1.e18:height_h+SectorReport::height_lifetime_h;}
    bool AgeHeight(double h) {
        if (height_h<0. || h+1.e-10<HeightExpiry()) return false;
        fix.height_source.clear();fix.pos.z=0.;height_h=fix.height_observed_h=-1.;
        return true;
    }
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

struct WatchEntry {
    std::string desk;
    unsigned number;
    double observed,received;
    bool manual;
};
struct OperatorReturn {
    unsigned number;
    double observed,received;
    Vec3 estimate;
    std::string source;
    bool advisory;
};
struct Workstation {
    double free_h=0.;
    unsigned served=0,refused=0;
    std::vector<OperatorReturn> ledger;
    bool Reserve(double& due,double work_s,double limit_s) {
        if ((free_h-due)*3600.>limit_s+1.e-6) {++refused;return false;}
        due=free_h=std::max(due,free_h)+work_s/3600.;
        return true;
    }
    void Record(const AirPlot& p,double h) {
        ++served;
        if (ledger.size()==32) ledger.erase(ledger.begin());
        ledger.push_back({p.number,p.fix.observed,h,p.fix.pos,p.fix.source,p.advisory});
    }
};
struct IntermediatePost {
    Workstation entry,control;
    std::map<std::string,OperatorReturn> board;
    unsigned bypass=0;
};
struct TrafficLog {
    std::map<std::string,IntermediatePost> corps;
    std::vector<WatchEntry> returns;
    unsigned lost=0,delivered=0,manual=0,via_relay=0;
    std::map<std::string,double> next_return;
    std::map<std::string,PlottingDesk> desks;
};

class AirPicture {
public:
    using Board=std::map<std::string,AirPlot>;
private:
    Board sectors_,national_;
    std::multimap<double,AirPlot> incoming_,upstream_;
    unsigned serial_=0;
    TrafficLog traffic_;
    // Book a hand copy only when its call reaches the desk. A later phone
    // call must not block an earlier one just because it was sent first.
    bool HandCopy(AirPlot& p,double h,const AirLines& plant,bool national) {
        if (p.booked || !(national?p.hq_copy:p.hand_copy)) return false;
        p.booked=true;
        double due=h;
        auto& desk=traffic_.desks[national?p.desk:p.fix.controller];
        if (desk.Book(due,plant.Def())) {
            (national?upstream_:incoming_).emplace(due,std::move(p));
        } else ++traffic_.lost;
        return true;
    }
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
            if (p.advisory && !prior.advisory) return false;
            const bool same=!prior.advisory && !p.advisory && old.subject==r.subject;
            const bool older=old.observed>r.observed || (old.observed==r.observed && old.sigma<=r.sigma);
            if (prior.advisory==p.advisory && older) {
                // A late height measurement can improve this aircraft's plot
                // without rewinding its position or supplying another course fix.
                if (!same || p.height_h<=prior.height_h || h+1.e-10>=p.HeightExpiry()) return false;
                auto merged=old;
                merged.height_source=r.height_source;merged.height_observed_h=p.height_h;merged.pos.z=r.pos.z;
                r=std::move(merged);
            } else if (same && prior.height_h>p.height_h) {
                r.height_source=old.height_source;r.pos.z=old.pos.z;
                r.height_observed_h=p.height_h=prior.height_h;
            }
            p.number=prior.number;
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
        }
        p.AgeHeight(h);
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
        if (accepted && !national && p.integrated && p.Usable(h) && h>=traffic_.next_return[p.desk]) {
            traffic_.returns.push_back({p.desk,p.number,p.fix.observed,h,p.hand_copy});
            traffic_.next_return[p.desk]=h+5./60.;
        }
        if (accepted) notify(board.at(key),national,false);
        return accepted;
    }
public:
    void Corroboration(bool enabled) {corroborate_=enabled;}
    const TrafficLog& Traffic() const {return traffic_;}
    const Board& National() const {return national_;}
    const Board& Sectors() const {return sectors_;}
    double NextEvent() const {
        double h=1.e18;
        if (!incoming_.empty()) h=incoming_.begin()->first;
        if (!upstream_.empty()) h=std::min(h,upstream_.begin()->first);
        for (const auto* board:{&sectors_,&national_}) for (const auto& item:*board)
            h=std::min(h,std::min(item.second.Expiry(),item.second.HeightExpiry()));
        return h;
    }
    bool Pending() const {return !incoming_.empty() || !upstream_.empty() || !national_.empty() || !sectors_.empty();}
    void Send(AirPlot p) {
        if (p.fix.controller.empty() || p.fix.subject.empty() || p.fix.due<p.fix.observed) return;
        if (p.kind==AirSource::Observer) p.advisory=true;
        if (!p.fix.height_source.empty()) {
            if (p.fix.height_observed_h<0.) p.fix.height_observed_h=p.fix.observed;
            p.height_h=p.fix.height_observed_h;
        }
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
    void Step(double h,const std::string& hq,double relay_s,Available available,Notify notify,
              const AirLines* plant=nullptr,Vec3 hq_pos={},bool hq_auto=true) {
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
                auto& p=it->second;
                if (p.withdrawn || h+1.e-10>=p.Expiry() || (top?p.desk!=hq:!available(p.fix.receiver))) {
                    notify(p,top,true);motion_.erase(it->first);it=board.erase(it);
                } else {
                    if (p.AgeHeight(h)) {
                        auto update=p;update.confidence_update=true;update.height_expired=true;
                        notify(update,top,false);
                    }
                    ++it;
                }
            }
        };
        expire(sectors_,false);expire(national_,true);
        if (plant) for (auto& pair:traffic_.corps) {
            auto& board=pair.second.board;
            if (!plant->Up(pair.first,h)) {board.clear();continue;}
            for (auto it=board.begin();it!=board.end();) {
                const auto& v=it->second;
                if (h>=(v.advisory?v.received+120./3600.:v.observed+90./3600.)) it=board.erase(it);
                else ++it;
            }
        }
        while (!incoming_.empty() && incoming_.begin()->first<=h+1.e-10) {
            auto p=incoming_.begin()->second;incoming_.erase(incoming_.begin());
            auto& r=p.fix;
            if (plant) {
                if (!available(r.receiver) || !plant->InService(r.controller,p.submitted_h,h,!r.manual && p.kind!=AirSource::Pilot) ||
                    (!p.booked && !plant->Held(p.leg,p.submitted_h,h,!r.manual))) {
                    ++traffic_.lost;continue;
                }
                if (HandCopy(p,h,*plant,false)) continue;
            }
            if (!available(r.receiver) || (!plant && (h-r.due)*3600.>90.)) continue;
            p.advisory|=(h-r.observed)*3600.>=90.;
            p.desk=r.controller;p.sector_h=h;
            const bool accepted=Receive(sectors_,p.desk+"/"+p.Group(),p,h,false,notify);
            if (!accepted) {
                if (!corroborate_ || p.kind!=AirSource::Observer) continue;
                // Forward the original sighting as evidence, never the sector's conclusion.
                p.received=h;p.confidence_update=true;
            }
            if (plant && plant->Def().workshops) {
                // The intermediate installation is housed at the main sector
                // site. Relief desks can use direct voice if it is unavailable.
                p.intermediate=r.controller.find("sector2_")==0?"sector2_cp":"sector1_cp";
                auto& post=traffic_.corps[p.intermediate];
                if (plant->Up(p.intermediate,h,true) && p.intermediate==r.controller) {
                    double due=h;
                    if (!post.entry.Reserve(due,plant->Def().entry_s,plant->Def().backlog_s)) {++traffic_.lost;continue;}
                    p.transfer_stage=1;
                    upstream_.emplace(due,std::move(p));continue;
                }
                ++post.bypass;
                p.transfer_stage=3;
            }
            if (hq.empty()) continue;
            p.desk=hq;
            double delay=relay_s;
            if (plant) {
                p.integrated=true;p.booked=false;
                p.alternate_hq=hq!=plant->Def().primary;
                const bool auto_ok=p.transfer_stage!=3 && hq_auto && plant->Up(r.controller,h,true);
                p.uplink=auto_ok?plant->Route(r.post,hq_pos,h,true,true):AirCircuit{};
                p.hq_copy=p.uplink.by==Bearer::Out;
                if (p.hq_copy) {
                    p.uplink=plant->Route(r.post,hq_pos,h,true);
                    if (p.uplink.by==Bearer::Out) {++traffic_.lost;continue;}
                    delay=plant->Def().voice_s;
                }
                if (p.uplink.by==Bearer::Relay) delay=std::max(delay,plant->Def().relay_s);
            }
            upstream_.emplace(h+delay/3600.,std::move(p));
        }
        while (!upstream_.empty() && upstream_.begin()->first<=h+1.e-10) {
            auto p=upstream_.begin()->second;upstream_.erase(upstream_.begin());
            if (plant && (p.transfer_stage==1 || p.transfer_stage==2)) {
                auto& post=traffic_.corps[p.intermediate];
                if (!available(p.fix.receiver) || !plant->InService(p.intermediate,p.sector_h,h,true) || h>=p.Expiry()) {
                    ++traffic_.lost;continue;
                }
                if (p.transfer_stage==1) {
                    post.entry.Record(p,h);
                    double due=h;
                    if (!post.control.Reserve(due,plant->Def().check_s,plant->Def().backlog_s)) {++traffic_.lost;continue;}
                    p.transfer_stage=2;
                    upstream_.emplace(due,std::move(p));continue;
                }
                post.control.Record(p,h);
                post.board[p.Group()]=post.control.ledger.back();
                if (hq.empty()) continue;
                p.desk=hq;p.alternate_hq=hq!=plant->Def().primary;
                p.transfer_stage=4;p.booked=false;p.wire_h=h;
                p.uplink=hq_auto?plant->Route(p.fix.post,hq_pos,h,true,true):AirCircuit{};
                p.hq_copy=p.uplink.by==Bearer::Out;
                if (p.hq_copy) p.uplink=plant->Route(p.fix.post,hq_pos,h,true);
                if (p.uplink.by==Bearer::Out) {++traffic_.lost;continue;}
                double delay=p.hq_copy?plant->Def().voice_s:relay_s;
                if (p.uplink.by==Bearer::Relay) delay=std::max(delay,plant->Def().relay_s);
                upstream_.emplace(h+delay/3600.,std::move(p));continue;
            }
            if (plant) {
                const auto sent=p.wire_h<0.?p.sector_h:p.wire_h;
                if (hq.empty() || hq!=p.desk || !available(p.fix.receiver) ||
                    !plant->InService(p.desk,sent,h,!p.hq_copy) ||
                    !plant->InService(p.fix.controller,sent,h,!p.hq_copy) ||
                    (!p.booked && !plant->Held(p.uplink,sent,h,!p.hq_copy))) {
                    ++traffic_.lost;continue;
                }
                if (HandCopy(p,h,*plant,true)) continue;
                if (h>=p.Expiry()) {++traffic_.lost;continue;}
                ++traffic_.delivered;
                if (p.hand_copy || p.hq_copy) ++traffic_.manual;
                if (p.leg.by==Bearer::Relay || p.uplink.by==Bearer::Relay) ++traffic_.via_relay;
            }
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
