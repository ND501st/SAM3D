// Pannonia's fictional switchboards. Civil/field calls, reports and teleprinter
// traffic use the same dated plant. Never save object indices or expose them to a seat.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <map>
#include <string>
#include <vector>
#include "simcore/vec3.hpp"

namespace simcore::command {
struct AirLinesDef {
    struct Exchange { std::string node,power; Vec3 at; };
    struct Trunk { std::string from,to,via; bool relay=false; Vec3 crossing{}; };
    std::string primary,reserve;
    std::vector<Exchange> exchanges;
    std::vector<Trunk> trunks;
    double plot_work_s=12.,backlog_s=96.,relay_s=25.,voice_s=48.;
    bool workshops=false;
    double endurance_h=6.,recharge_h=12.,splice_h=1.5,crew_kph=32.,entry_s=2.,check_s=2.;
    int Index(const std::string& key) const {
        for (std::size_t i=0;i<exchanges.size();++i) if (exchanges[i].node==key) return static_cast<int>(i);
        return -1;
    }
};
enum class Bearer { Out, Cable, Relay, Voice, Local };
struct AirCircuit {
    Bearer by=Bearer::Out;
    std::uint64_t plant=0;
    bool operator==(const AirCircuit& b) const {return by==b.by && plant==b.plant;}
    const char* Label() const {
        switch (by) {
        case Bearer::Cable:return "Landline";
        case Bearer::Relay:return "Radio relay";
        case Bearer::Voice:return "Voice";
        case Bearer::Local:return "Local";
        default:return "No circuit";
        }
    }
};

// Theatre ENU. Each crew departs from its previous work site.
 // Transit uses straight-line distance at an estimated cross-country speed.
struct CableRun {
    std::vector<Vec3> path;
    double length_m=0.,cut_h=-1.,restored_h=-1.;
    Vec3 fault{};
    bool broken=false,carrier_up=true;
    int crew=-1;
};
struct LineParty {
    Vec3 at{},goal{};
    double start_h=0.,arrival_h=0.,done_h=0.;
    int job=-1;
    Vec3 Position(double h) const {
        if (job<0 || h>=arrival_h) return goal;
        if (h<=start_h) return at;
        return at+(goal-at)*((h-start_h)/(arrival_h-start_h));
    }
};
struct StationPower {double reserve_h=0.;bool mains=true;};
class AirLines {
public:
    struct Change {
        double h=0.;
        std::uint64_t up=0,automatic=0;
        bool operator==(const Change& b) const {return up==b.up && automatic==b.automatic;}
    };
    void Init(const AirLinesDef& def) {
        def_=def;log_.clear();ids_.clear();links_.clear();
        cables_.clear();parties_.clear();power_.clear();last_h_=0.;
        if (def.exchanges.size()>12 || def.trunks.size()>30) {def_={};return;}
        for (const auto& link:def.trunks) if (def.Index(link.from)<0 || def.Index(link.to)<0) {def_={};return;}
        for (const auto& e:def.exchanges) {
            ids_.push_back(e.node);
            power_.push_back({def.endurance_h,true});
            if (def.workshops && parties_.size()<2) parties_.push_back({e.at,e.at});
        }
        for (const auto& t:def.trunks) {
            links_.push_back({def.Index(t.from),def.Index(t.to),t.relay});
            ids_.push_back(t.via);
            CableRun run;
            if (def.workshops && !t.relay) {
                const auto a=def.exchanges[static_cast<std::size_t>(def.Index(t.from))].at;
                const auto b=def.exchanges[static_cast<std::size_t>(def.Index(t.to))].at;
                run.path={a,t.crossing,b};
                run.length_m=(a-t.crossing).Length()+(b-t.crossing).Length();
            }
            cables_.push_back(run);
        }
        for (const auto& e:def.exchanges) ids_.push_back(e.power);
        if (!def.exchanges.empty()) for (const auto& key:std::vector<std::string>{def.primary,def.reserve,
            "sector1_cp","sector1_cp_alt","sector2_cp","sector2_cp_alt","div_ad_cp","rgt_cp"}) ids_.push_back(key);
    }
    const std::vector<CableRun>& Cables() const {return cables_;}
    const std::vector<StationPower>& Generators() const {return power_;}
    const std::vector<LineParty>& Parties() const {return parties_;}
    // A recorded impact can cut buried cable anywhere along either leg.
    // Coalesce outstanding faults within the same cable work order.
    void Impact(Vec3 at,double h) {
        if (!def_.workshops || log_.empty() || h<last_h_) return;
        for (auto& run:cables_) {
            if (run.broken) continue;
            for (std::size_t j=1;j<run.path.size();++j) {
                auto delta=run.path[j]-run.path[j-1];
                auto offset=at-run.path[j-1];
                const double sq=delta.x*delta.x+delta.y*delta.y;
                const double t=sq>0.?std::clamp((offset.x*delta.x+offset.y*delta.y)/sq,0.,1.):0.;
                const auto point=run.path[j-1]+delta*t;
                if (std::hypot(at.x-point.x,at.y-point.y)>75.) continue;
                run.fault=point;run.broken=true;run.cut_h=h;break;
            }
        }
    }
    bool Enabled() const {return !ids_.empty() && !log_.empty();}
    const AirLinesDef& Def() const {return def_;}
    const std::vector<Change>& History() const {return log_;}
    // Sample only when a host has stepped. A copy carries the complete history
    // for replay of older calls. No equipment references survive a load.
    template<class Condition>
    void Sample(double h,Condition condition) {
        if (ids_.empty() || (!log_.empty() && h<log_.back().h)) return;
        if (def_.workshops && !log_.empty()) {
            // Generate exact intermediate transitions on coarse campaign steps.
            for (;;) {
                double due=h;
                for (const auto& g:power_) if (!g.mains && g.reserve_h>1.e-9) due=std::min(due,last_h_+g.reserve_h);
                for (const auto& p:parties_) if (p.job>=0 && p.done_h>last_h_) due=std::min(due,p.done_h);
                if (due>=h-1.e-9 || due<=last_h_) break;
                auto intermediate=raw_;intermediate.h=due;
                Service(intermediate);Publish(intermediate);
            }
        }
        Change state;
        state.h=h;
        for (std::size_t i=0;i<ids_.size();++i) {
            const double f=condition(ids_[i]);
            if (f>=.3) state.up|=Bit(i);
            if (f>=.7) state.automatic|=Bit(i);
        }
        raw_=state;
        if (def_.workshops) Service(state);
        Publish(state);
    }
private:
    Change raw_;
    std::vector<CableRun> cables_;
    std::vector<LineParty> parties_;
    std::vector<StationPower> power_;
    double last_h_=0.;
    void Service(Change& s) {
        const double dt=std::max(0.,s.h-last_h_);
        last_h_=s.h;
        for (std::size_t i=0;i<power_.size();++i) {
            auto& g=power_[i];
            g.reserve_h=std::clamp(g.reserve_h+(g.mains?dt*def_.endurance_h/def_.recharge_h:-dt),0.,def_.endurance_h);
            g.mains=(s.up&Bit(power_.size()+links_.size()+i))!=0;
            if (!g.mains && g.reserve_h<1.e-9) {s.up&=~Bit(i);s.automatic&=~Bit(i);}
        }
        for (auto& team:parties_) if (team.job>=0 && team.done_h<=s.h+1.e-9) {
            auto& run=cables_[static_cast<std::size_t>(team.job)];
            run.crew=-1;run.broken=false;run.restored_h=team.done_h;
            team.at=team.goal;team.job=-1;
        }
        for (std::size_t j=0;j<cables_.size();++j) {
            auto& run=cables_[j];
            if (run.path.empty()) continue;
            const auto mask=Bit(power_.size()+j);
            const bool carrier=(s.up&mask)!=0;
            if (!carrier && run.carrier_up && !run.broken) {run.fault=run.path[1];run.broken=true;run.cut_h=s.h;}
            run.carrier_up=carrier;
            if (!run.broken) continue;
            s.up&=~mask;s.automatic&=~mask;
            if (run.crew>=0) continue;
            double best=1.e30;
            for (std::size_t k=0;k<parties_.size();++k) {
                const auto& crew=parties_[k];
                const auto dist=(crew.at-run.fault).Length();
                if (crew.job<0 && dist<best) {best=dist;run.crew=static_cast<int>(k);}
            }
            if (run.crew>=0) {
                auto& crew=parties_[static_cast<std::size_t>(run.crew)];
                crew.job=static_cast<int>(j);crew.goal=run.fault;crew.start_h=s.h;
                crew.arrival_h=s.h+best/(1000.*def_.crew_kph);
                crew.done_h=crew.arrival_h+def_.splice_h;
            }
        }
    }
    void Publish(Change state) {
        const auto h=state.h;
        // Standby power keeps telephone service, but loses automatic switching.
        for (std::size_t i=0;i<def_.exchanges.size();++i)
            if (!(state.up&Bit(i+def_.exchanges.size()+links_.size()))) state.automatic&=~Bit(i);
        if (!log_.empty() && log_.back()==state) return;
        if (!log_.empty() && log_.back().h==h) log_.pop_back();
        log_.push_back(state);
    }
public:
    bool InService(const std::string& id,double t0,double t1,bool automatic=false) const {
        if (!Enabled()) return true;
        const auto it=std::find(ids_.begin(),ids_.end(),id);
        if (it==ids_.end()) return true;
        return Held({Bearer::Local,Bit(static_cast<std::size_t>(it-ids_.begin()))},t0,t1,automatic);
    }
    const Change& At(double h) const {
        static const Change empty{};
        if (log_.empty()) return empty;
        const auto it=std::upper_bound(log_.begin(),log_.end(),h,[](double t,const Change& s){return t<s.h;});
        return it==log_.begin()?log_.front():*std::prev(it);
    }
    bool Up(const std::string& id,double h,bool automatic=false) const {
        if (!Enabled()) return true;
        const auto it=std::find(ids_.begin(),ids_.end(),id);
        if (it==ids_.end()) return true;
        const auto& s=At(h);
        return ((automatic?s.automatic:s.up)&Bit(static_cast<std::size_t>(it-ids_.begin())))!=0;
    }
    std::string Headquarters(double h) const {
        if (!Enabled()) return {};
        return Up(def_.primary,h)?def_.primary:Up(def_.reserve,h)?def_.reserve:std::string{};
    }
    // A subscriber stays on its own exchange after a fault. Search intact
    // wire before considering a relay. Local loops do not need trunk service.
    AirCircuit Route(Vec3 a,Vec3 b,double h,bool relay=false,bool automatic=false) const {
        if (!Enabled()) return {Bearer::Local,0};
        const auto& state=At(h);
        const auto mask=automatic?state.automatic:state.up;
        const auto start=Subscriber(a),end=Subscriber(b);
        if (!(mask&Bit(start)) || !(mask&Bit(end))) return {};
        if (start==end) return {Bearer::Cable,Bit(start)};
        for (int pass=0;pass<=(relay?1:0);++pass) {
            std::uint64_t paths[12]={};
            std::size_t pending[12]={};
            paths[start]=Bit(start);pending[0]=start;
            std::size_t head=0,count=1;
            while (head<count) {
                const auto n=pending[head++];
                for (std::size_t j=0;j<links_.size();++j) {
                    const auto& edge=links_[j];
                    const auto id=Bit(j+def_.exchanges.size());
                    if (!(mask&id) || (edge.relay && !pass)) continue;
                    if (edge.a!=static_cast<int>(n) && edge.b!=static_cast<int>(n)) continue;
                    const auto next=static_cast<std::size_t>(edge.a==static_cast<int>(n)?edge.b:edge.a);
                    if (paths[next] || !(mask&Bit(next))) continue;
                    paths[next]=paths[n]|id|Bit(next);
                    if (next==end) return {pass?Bearer::Relay:Bearer::Cable,paths[next]};
                    pending[count++]=next;
                }
            }
        }
        return {};
    }
    bool Held(AirCircuit circuit,double start,double end,bool automatic=false) const {
        if (circuit.by==Bearer::Out) return false;
        if (!Enabled() || !circuit.plant) return true;
        const auto intact=[&](const Change& s){return ((automatic?s.automatic:s.up)&circuit.plant)==circuit.plant;};
        if (!intact(At(start))) return false;
        for (auto it=log_.rbegin();it!=log_.rend() && it->h>start;++it)
            if (it->h<=end && !intact(*it)) return false;
        return true;
    }
private:
    struct Edge {int a,b;bool relay;};
    AirLinesDef def_;
    std::vector<std::string> ids_;
    std::vector<Edge> links_;
    std::vector<Change> log_;
    static std::uint64_t Bit(std::size_t i) {return std::uint64_t{1}<<i;}
    std::size_t Subscriber(Vec3 p) const {
        double d=1.e30;
        std::size_t best=0;
        for (std::size_t i=0;i<def_.exchanges.size();++i) {
            const auto& at=def_.exchanges[i].at;
            const double ds=(p.x-at.x)*(p.x-at.x)+(p.y-at.y)*(p.y-at.y);
            if (ds<d) {d=ds;best=i;}
        }
        return best;
    }
};

// Simulated manual positions have one pair of hands and a finite pending tray.
// Reserve work by receipt order on the simulation clock, never a view query.
struct PlottingDesk {
    double free_h=0.;
    unsigned copied=0,overflow=0;
    bool Book(double& due,const AirLinesDef& def) {
        const double at=std::max(free_h,due);
        if ((at-due)*3600.>def.backlog_s+1.e-6) {++overflow;return false;}
        due=free_h=at+def.plot_work_s/3600.;
        ++copied;
        return true;
    }
};
} // namespace simcore::command
