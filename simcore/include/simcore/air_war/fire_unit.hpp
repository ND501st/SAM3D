// Equipment within a campaign air-defence site. All mounts draw from the site's single
// ready-round total. Attribution within a salvo is a deterministic game convention.
#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "simcore/command/oob.hpp"
#include "simcore/air_war/unit_moves.hpp"
#include "simcore/air_war/warning_radar.hpp"

namespace simcore {
namespace airwar {

// Campaign game values. Severity belongs to the affected item, never to
// whether the parent can still fire. A due time requires a delivered load.
enum class RepairGrade { None, Minor, Moderate, Heavy };
struct SiteRepair {
    RepairGrade grade=RepairGrade::None;
    double due_h=-1.;
    bool Waiting() const { return due_h<0. && (grade==RepairGrade::Minor || grade==RepairGrade::Moderate); }
    int Lots() const { return grade==RepairGrade::Minor?1:grade==RepairGrade::Moderate?3:0; }
    void Deliver(double h) { if (Waiting()) due_h=h+(grade==RepairGrade::Minor?48.:336.); }
    bool Complete(double h) const { return due_h>=0. && h>=due_h && grade!=RepairGrade::Heavy; }
    static RepairGrade Blast(double distance,double radius) {
        if (radius<=0.) return RepairGrade::Moderate;
        return distance<=radius*.25?RepairGrade::Heavy:distance<=radius*.65?RepairGrade::Moderate:RepairGrade::Minor;
    }
};

struct FireEquipment {
    std::string id;       // stable across redeployment and rearming
    std::string model;    // the order of battle's equipment type
    std::string role;
    int capacity = 0;
    int loaded = 0;
    int fired = 0;
    bool disabled = false;
    SiteRepair repair{};
    // An empty establishment slot has no physical identity. A waiting
    // reserve is a real vehicle parked at its last reported position.
    bool vacant=false,reserve=false;
    Vec3 park{};
    void DisableFor(RepairGrade severity=RepairGrade::Moderate) {
        disabled=true;
        if (severity>repair.grade) repair={severity,-1.};
    }
};

// A campaign order controls game sweep opportunities. The clock is shared
// by scans, the emission record, the mission bridge and the warning model.
struct WatchOrder {
    enum Mode { Routine, Intermittent, Reserve };
    Mode mode=Routine;
    unsigned phase=0;
    double issued_h=-1.;
    const char* Label() const {
        return mode==Routine?"Routine watch":mode==Intermittent?"Intermittent watch":"Reserve watch";
    }
    bool Open(const FireEquipment& part,std::size_t k,double seconds) const {
        if (mode==Routine || seconds<issued_h*3600.) return true;
        const auto spec=WarningRadar::Type(part.model);
        if (!spec.period || spec.height) return true; // A cued height request can finish.
        const unsigned length=mode==Reserve?6u:4u;
        const auto slot=static_cast<unsigned>(std::max(0.,seconds)/spec.period);
        return (slot+phase+static_cast<unsigned>(k)*2u)%length<2u;
    }
};

struct FireUnit {
    std::vector<FireEquipment> parts;
    std::size_t cursor = 0;
    std::vector<std::size_t> salvo;
    WatchOrder watch{};
    bool generator_fed=true,warning_post=false;

    void Muster(const command::OobUnit& unit, const std::string& site, const std::string& system, int rounds) {
        parts.clear();
        watch={};generator_fed=true;warning_post=false;
        cursor = 0;
        salvo.clear();
        const auto add = [&](const std::string& model, const std::string& role) {
            const int count = unit.EquipmentCount(model);
            for (int i = 1; i <= count; ++i) {
                FireEquipment part;
                part.id = site + "/" + model + "/" + std::to_string(i);
                part.model = model;
                part.role = role;
                if ((role == "launcher" || role == "telar") && rounds > 0)
                    part.loaded = part.capacity = rounds / count + (i <= rounds % count ? 1 : 0);
                parts.push_back(std::move(part));
            }
        };
        if (system=="outer_watch") {
            warning_post=true;
            add("p18","search");add("tps43","search");add("diesel_generator","power");
        } else if (system=="ihawk") {
            add("hawk_search","search");add("hawk_director","guidance");
            add("hawk_launcher","launcher");add("diesel_generator","power");
        } else if (system=="p19" || system=="p40") {
            // The regiment owns two separate stations. Each has one receiver.
            add(system,"search");
            add("ural_truck","support");
            add("uaz469","liaison");
        } else if (unit.EquipmentCount("p14") > 0) {
            add("p14", "search");
            add("p18", "search");
            add("prv11", "height");
            add("diesel_generator", "power");
            add("ural_truck", "support");
        } else if (system == "s75m2" || system == "s75" || system == "s125m1" || system == "s125") {
            const bool high = system == "s75m2" || system == "s75";
            const std::string family = high ? "s75" : "s125";
            add(high ? "p18" : "p15", "search");
            add(family + "_radar", "guidance");
            add(family + "_launcher", "launcher");
            add(family + "_transloader", "reload");
            add("diesel_generator", "power");
        } else if (system == "kub") {
            add("kub_radar", "guidance");
            add("kub_launcher", "launcher");
            add("kub_transloader", "reload");
            add("ural_truck", "support");
        } else if (system == "osa") {
            add("pu12m", "command");
            add("osa_9a33", "telar");
            add("tzm_9t217", "reload");
            add("9v210m3", "workshop");
            add("zip2", "spares");
            add("atz_38", "fuel");
            add("ural_truck", "support");
            add("uaz469", "liaison");
        } else if (system == "manpads") add("strela2", "launcher");
        else if (system == "strela1") add("strela1_9p31", "launcher");
        else if (system == "zu23") add("zu23", "gun");
        else if (system == "zsu234") {
            // The mixed unit's shared vehicles occur once, with its radar guns.
            add("zsu_23_4", "gun");
            add("pu12", "command");
            add("ural_truck", "support");
            add("uaz469", "liaison");
        }
        else if (system == "s60" || system == "ks30") {
            add(system == "s60" ? "son9_radar" : "son30_radar", "guidance");
            add(system + "_gun", "gun");
            add("at_t_tractor", "tow");
            add("ural_truck", system=="s60"?"tow":"support");
        }
    }
    // Scenario-only batteries have no campaign OOB. Use nominal game complements.
    void Scenario(const std::string& site,const std::string& system,int rounds,int channels) {
        command::OobUnit u;
        const auto n=std::clamp(channels,1,4);
        if (system=="osa") u.equipment={{"osa_9a33",n}};
        else if (system=="kub") u.equipment={{"kub_radar",1},{"kub_launcher",4}};
        else if (system=="s75" || system=="s75m2") u.equipment={{"p18",1},{"s75_radar",1},{"s75_launcher",6}};
        else if (system=="s125" || system=="s125m1") u.equipment={{"p15",1},{"s125_radar",1},{"s125_launcher",4}};
        else if (system=="strela1") u.equipment={{"strela1_9p31",n}};
        else if (system=="zsu234") u.equipment={{"zsu_23_4",n}};
        else if (system=="zu23") u.equipment={{"zu23",n}};
        else if (system=="s60" || system=="ks30") u.equipment={{system=="s60"?"son9_radar":"son30_radar",1},{system+"_gun",6}};
        Muster(u,site,system,rounds);
    }
    // For targets without a vehicle manifest, retain the actual number of aim
    // points from the theatre profile. These are sections, never invented vehicles.
    void Sections(const std::string& site, const std::string& kind, int points) {
        if (!parts.empty()) return;
        for (int i = 1; i <= std::max(1, points); ++i) {
            FireEquipment part;
            part.id = site + "/section/" + std::to_string(i);
            part.model = kind;
            part.role = "section";
            parts.push_back(std::move(part));
        }
    }
    bool Segmented() const { return !parts.empty() && parts.front().role == "section"; }
    bool RadarCompany() const {
        if (parts.empty()) return false;
        const auto& model=parts.front().model;
        return warning_post || model=="p14" || model=="p19" || model=="p40";
    }
    int Working() const {
        int n = 0;
        for (const auto& part : parts) if (!part.disabled) ++n;
        return n;
    }
    int Count(std::string_view role,bool live=false) const {
        int n=0;
        for (const auto& p:parts) if (p.role==role && (!live || !p.disabled)) ++n;
        return n;
    }
    // A dependency exists only where the manifest supplies that equipment.
    // Reduced scenarios and self-contained vehicles have organic services.
    bool Supplied(std::string_view role) const {
        bool required=false;
        for (const auto& p:parts) if (p.role==role) {
            if (!p.disabled) return true;
            required=true;
        }
        return !required;
    }
    bool WrittenOff(std::string_view role) const {
        bool present=false;
        for (const auto& p:parts) if (p.role==role) {
            if (!p.vacant && (!p.disabled || p.repair.grade!=RepairGrade::Heavy)) return false;
            present=true;
        }
        return present;
    }
    bool SearchDetachment() const {
        return Count("search",true)>0 && (WrittenOff("guidance") || WrittenOff("launcher"));
    }
    bool Powered() const { return generator_fed && Supplied("power"); }
    bool Linked() const { return Supplied("command"); }
    bool CanSearch() const { return Count("search",true)>0 && Powered(); }
    bool CanMeasureHeight() const { return CanSearch() && Count("height",true)>0; }
    bool CanSense(std::size_t k) const {
        if (k>=parts.size() || parts[k].disabled) return false;
        return parts[k].role=="height"?CanMeasureHeight():Radio(parts[k]) && Powered();
    }
    bool Controls(const std::string& id) const {
        for (std::size_t i=0;i<parts.size();++i) if (parts[i].id==id)
            return CanSense(i) && (parts[i].role=="guidance" || parts[i].role=="telar" || parts[i].model=="zsu_23_4");
        return false;
    }
    bool LocalGuns() const { return Count("gun",true)>0 && (!Supplied("guidance") || !Powered()); }
    bool CanFire() const { return !Detailed() || (!RadarCompany() && (Operational() || LocalGuns())); }
    bool InService() const {
        if (Operational() || LocalGuns()) return true;
        for (std::size_t k=0;k<parts.size();++k) if (CanSense(k)) return true;
        return false;
    }
    // The site ledger already includes every disabled vehicle. Divide that
    // loss out before applying area damage to a working crew, so a missing
    // truck cannot also degrade a surviving radar or launcher.
    double Capacity() const {
        if (!Detailed()) return 1.;
        // A dry tank is reversible, it is never structural damage.
        if (!generator_fed) {
            auto structure=*this;
            structure.generator_fed=true;
            return structure.Capacity();
        }
        return InService()?static_cast<double>(Working())/static_cast<double>(parts.size()):0.;
    }
    double CrewCondition(double site) const {
        const double available=Capacity();
        return available>0.?std::clamp(site/available,0.,1.):0.;
    }
    bool CanMove() const { return Supplied("tow") && (!RadarCompany() || Supplied("support")); }
    double MarchFactor() const {
        int total=0,lost=0;
        for (const auto& p:parts) if (p.role=="tow" || p.role=="support" || p.role=="liaison" || p.role=="fuel") {
            ++total;
            if (p.disabled) ++lost;
        }
        const double delay=total?1.+static_cast<double>(lost)/total:1.;
        // A short towing section shuttles back for the remaining working guns.
        const int tow=Count("tow",true),guns=Count("gun",true);
        if (tow && guns>tow) return std::max(delay,2.*((guns+tow-1)/tow)-1.);
        return delay;
    }
    // Limit this delivery to accessible racks and remaining handling capacity.
    // Stock which cannot be loaded stays in the logistics ledger.
    int ReloadRoom(int requested) const {
        if (!Detailed() || requested<=0) return std::max(requested,0);
        if (WrittenOff("guidance") || WrittenOff("power")) return 0;
        int space=0,capacity=0;
        for (const auto& p:parts) if (!p.disabled && !p.reserve && p.capacity>0) {
            space+=p.capacity-p.loaded;
            capacity+=p.capacity;
        }
        const int teams=Count("reload");
        if (teams) space=std::min(space,(capacity*Count("reload",true)+teams-1)/teams);
        return std::min(requested,space);
    }
    bool Operational() const {
        if (parts.empty() || Segmented()) return true;
        if (!generator_fed) return false;
        for (const auto* role : {"power", "guidance", "launcher", "telar", "gun", "search"}) {
            if (std::string_view(role) == "search" && !RadarCompany()) continue;
            bool present = false, ready = false;
            for (const auto& p : parts) if (p.role == role) {
                present = true;
                if (!p.disabled) { ready = true; break; }
            }
            if (present && !ready) return false;
        }
        return true;
    }
    // A hit disables one surviving item. Power and search each have redundant sets.
    double Disable(int index) {
        for (auto& part : parts) if (!part.disabled && index-- == 0) {
            part.disabled = true;
            break;
        }
        if (!InService() || parts.empty()) return 0.0;
        return static_cast<double>(Working()) / static_cast<double>(parts.size());
    }
    // Ground combat and played missions sometimes supply only aggregate damage.
    // Resolve those transitions deterministically, without consuming combat draws.
    void SyncSections(double function) {
        if (!Segmented()) return;
        const auto count = static_cast<int>(parts.size());
        const int wanted = std::clamp(static_cast<int>(function * count + 0.999999), 0, count);
        int n = Working();
        for (auto& part : parts) {
            if (n == wanted) break;
            if (part.disabled && n < wanted) { part.disabled = false; ++n; }
            else if (!part.disabled && n > wanted) { part.disabled = true; --n; }
        }
    }
    int Loaded() const {
        int n = 0;
        for (const auto& part : parts) n += part.loaded;
        return n;
    }
    // Resupply and administrative losses are adjustments, not launches.
    void Reconcile(int rounds) {
        if (rounds < 0 || parts.empty() || Segmented()) return;
        int delta = rounds - Loaded();
        // Deliver to working mounts first. Rounds still on damaged vehicles stay there until repair.
        for (bool disabled : {false, true}) {
            for (auto& part : parts) {
                if (!delta) return;
                if (part.disabled != disabled) continue;
                const int moved = std::clamp(delta, -part.loaded, part.capacity - part.loaded);
                part.loaded += moved;
                delta -= moved;
            }
        }
    }
    // A command channel and the mount it orders may be different vehicles.
    static constexpr std::size_t none = static_cast<std::size_t>(-1);
    bool Detailed() const { return !parts.empty() && !Segmented(); }
    static bool Radio(const FireEquipment& p) {
        return p.role=="search" || p.role=="guidance" || p.role=="telar" || p.model=="zsu_23_4";
    }
    std::size_t NextMount(std::size_t skip=0) const {
        for (std::size_t i=0;i<parts.size();++i) {
            const auto k=(cursor+i)%parts.size();
            const auto& x=parts[k];
            if (x.disabled || (x.role!="gun" && x.loaded<=0)) continue;
            if (!skip--) return k;
        }
        return none;
    }
    std::size_t Director(std::size_t mount) const {
        for (std::size_t k=0;k<parts.size();++k)
            if (parts[k].role=="guidance" && CanSense(k)) return k;
        return CanSense(mount) && Radio(parts[mount])?mount:none;
    }
    // The watch rotates within an intact battery. A local hold or controller
    // report can bring a second receiver up without transmitting from the HQ.
    bool Watch(std::size_t k,double seconds,bool alerted,bool supporting=false) const {
        if (!CanSense(k) || !Radio(parts[k])) return false;
        const auto& p=parts[k];
        if (supporting) return true;
        if (!watch.Open(p,k,seconds)) return false;
        if (alerted || (p.role!="telar" && p.model!="zsu_23_4")) return true;
        std::size_t n=0,index=0;
        for (std::size_t i=0;i<parts.size();++i) {
            const auto& x=parts[i];
            if (x.model==p.model && !x.disabled) {if (i==k) index=n;++n;}
            if (x.role=="command" && x.disabled) return true;
        }
        return n && static_cast<std::size_t>(std::max(0.,seconds)/120.)%n==index;
    }
    std::size_t Emitter() const {
        const auto k=Director(NextMount());
        if (k!=none) return k;
        for (std::size_t i=0;i<parts.size();++i) if (Radio(parts[i]) && CanSense(i)) return i;
        return none;
    }
    Vec3 Place(Vec3 centre,std::size_t k,const UnitMove* trip=nullptr,double h=0.) const {
        if (k>=parts.size()) return centre;
        auto offset=UnitMove::Slot({},k);
        const auto& x=parts[k];
        if (x.reserve) return x.park;
        if (x.role=="telar") {
            std::size_t n=0;
            for (std::size_t i=0;i<k;++i) if (parts[i].role=="telar") ++n;
            offset=UnitMove::Pair(n);
        } else if (x.model=="kub_launcher" || x.model=="strela1_9p31" || x.model=="zsu_23_4")
            offset=offset*3.;
        return trip?trip->MemberAt(h,k,parts.size(),&offset):centre+offset;
    }
    // Plan against a nominal formation at the reported position. No live
    // readiness, movements or repair state leak into a pilot's orders.
    std::size_t StrikeSlot(int member) const {
        if (!Detailed()) return none;
        std::vector<std::size_t> choices;
        for (const char* role : {"guidance","search","telar","launcher","gun","height"})
            for (std::size_t k=0;k<parts.size();++k)
                if (parts[k].role==role && !parts[k].vacant) choices.push_back(k);
        return choices.empty()?none:choices[static_cast<std::size_t>(std::max(0,member-1))%choices.size()];
    }
    // One functioning site can contain a mix of disabled and working parts.
    // Apply a volley to the pre-impact condition once, including redundant sets.
    double AfterLoss(double before,int working) const {
        return working>0 && Capacity()>0.?before*Working()/working:0.;
    }
    bool Hit(std::size_t k,RepairGrade severity=RepairGrade::Moderate) {
        if (k>=parts.size() || parts[k].disabled || (!Radio(parts[k]) && parts[k].role!="height")) return false;
        parts[k].DisableFor(severity);
        return true;
    }
    void BatteryVolley(int count,int& rounds,const std::vector<std::size_t>& orders={}) {
        if (!orders.empty()) {
            salvo.clear();
            if (!CanFire()) return;
            for (auto k:orders) {
                if (count<=0 || k>=parts.size() || parts[k].disabled) continue;
                auto& x=parts[k];
                if (rounds>=0) {
                    if (!rounds || !x.loaded) continue;
                    --rounds;--x.loaded;
                } else if (x.role!="gun") continue;
                ++x.fired;--count;
                salvo.push_back(k);cursor=(k+1)%parts.size();
            }
            return;
        }
        if (rounds>=0) {Fire(count,rounds);return;}
        salvo.clear();
        if (!CanFire()) return;
        while (count-->0) {
            const auto k=NextMount();
            if (k==none || std::find(salvo.begin(),salvo.end(),k)!=salvo.end()) break;
            ++parts[k].fired;
            salvo.push_back(k);
            cursor=(k+1)%parts.size();
        }
    }
    void RadarHit() {
        for (auto& part : parts) {
            if (!part.disabled && (part.role == "guidance" || part.role == "telar")) {
                part.disabled = true;
                return;
            }
        }
    }
    void Restore(double function) {
        if (Segmented()) { SyncSections(function); return; }
        if (!parts.empty()) {
            // Bring back a working power/search pair first, then the remaining vehicles.
            const int wanted = static_cast<int>(function * static_cast<double>(parts.size()) + 1e-8);
            for (const auto* role : {"power", "guidance", "launcher", "telar", "gun", "search"}) {
                if (std::none_of(parts.begin(), parts.end(), [&](const auto& p) { return p.role == role && !p.disabled; }))
                    for (auto& p : parts) if (p.role == role && p.repair.grade==RepairGrade::None) { p.disabled = false; break; }
            }
            for (auto& p : parts) if (p.disabled && p.repair.grade==RepairGrade::None && Working() < wanted) p.disabled = false;
            return;
        }
    }
    // Round-robin allocation, starting with the next mount. No extra random draws.
    int Fire(int requested, int& rounds) {
        salvo.clear();
        if (rounds <= 0 || requested <= 0) return 0;
        const int count = std::min(requested, rounds);
        if (!Operational()) return 0;
        if (parts.empty() || Segmented()) { rounds -= count; return count; }
        Reconcile(rounds);
        for (int j = 0; j < count; ++j) {
            bool fired = false;
            for (std::size_t i = 0; i < parts.size(); ++i) {
                const auto k = cursor;
                cursor = (cursor + 1) % parts.size();
                auto& part = parts[k];
                if (part.disabled || !part.loaded) continue;
                --part.loaded;
                ++part.fired;
                --rounds;
                salvo.push_back(k);
                fired = true;
                break;
            }
            if (!fired) break;
        }
        return static_cast<int>(salvo.size());
    }
    int Available(int rounds) const {
        if (!CanFire()) return 0;
        if (rounds <= 0 || parts.empty() || Segmented()) return rounds;
        bool has_mount = false;
        int loaded = 0;
        for (const auto& p : parts) {
            if (p.capacity > 0) {
                has_mount = true;
                if (!p.disabled) loaded += p.loaded;
            }
        }
        return has_mount ? std::min(rounds, loaded) : rounds;
    }
    bool Ready(int rounds) const { return Available(rounds) != 0; }
};

}  // namespace airwar
}  // namespace simcore
