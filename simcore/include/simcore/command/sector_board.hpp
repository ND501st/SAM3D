// Strategic warning net. A radar return, a sector board entry and an order
// delivered to a pilot are separate records. Time is campaign hours.
#pragma once
#include <map>
#include <string>
#include <vector>
#include "simcore/command/own_flights.hpp"

namespace simcore::command {
struct SectorReport {
    Vec3 pos;
    std::string source;
    int raid=-1;
    std::size_t receiver=0, station=0;
    Vec3 sensor, post;
    std::string controller;
    double observed=0., due=0., sigma=0.;
    bool manual=false;
};

struct AirGroundMessage {
    double time;
    std::string from,to,title,text;
    Vec3 origin,destination;
};

class SectorBoard {
    std::vector<SectorReport> pending_;
    std::map<int,SectorReport> board_, guidance_;
    std::map<int,double> latest_;
public:
    // The simulation samples a representative reporting station per group.
    // Independent keyed errors preserve replay and leave combat draws untouched.
    static SectorReport Measure(const GciDef& rules, unsigned seed, int tick, SectorReport report) {
        GciDef service=rules;
        service.automated=rules.automated && !report.manual;
        report.manual=!service.automated;
        OwnGciPicture station;
        const auto key=static_cast<std::uint64_t>(tick)*1000003ull+static_cast<unsigned>(report.raid);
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
    void Send(const SectorReport& report) {
        if (report.raid>=0 && !report.controller.empty()) pending_.push_back(report);
    }
    template<class Available,class Received>
    void Step(double h,Available available,Received received) {
        // A controller can pass on only the picture from the previous update.
        guidance_=board_;
        for (auto it=guidance_.begin();it!=guidance_.end();) {
            if (!available(it->second.receiver) || h-it->second.due>90./3600.) it=guidance_.erase(it);
            else ++it;
        }
        // An older manual return cannot overwrite a newer automated report.
        for (auto it=pending_.begin();it!=pending_.end();) {
            if (it->due>h+1e-10) {++it;continue;}
            const auto r=*it;
            it=pending_.erase(it);
            const auto old=latest_.find(r.raid);
            if (!available(r.receiver) || h-r.due>90./3600. ||
                (old!=latest_.end() && old->second>=r.observed)) continue;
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
