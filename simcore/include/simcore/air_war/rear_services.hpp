// The campaign owns every store, including cargo on the theatre's existing movable columns.
// No addresses into the campaign survive a step or copy. See docs/campaign/13_LOGISTICS.md.
#pragma once
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>
#include "simcore/air_war/front_line.hpp"
#include "simcore/air_war/sortie_fuel.hpp"

namespace simcore {
namespace airwar {

struct FreightAccount {
    Freight opening{}, produced{}, used{}, lost{}, delivered{};
};

struct Depot {
    Freight stock{}, incoming{};
    std::array<double, GoodsCount> fractions{};
    int def = -1;
    int command = -1;
    double condition = 1.0;
    double runway_drop = 0.0;
    std::string hold;  // current dispatch reason, for own staff and debrief
    double work_h = 0.0;
    double repair_h = 0.0;
    bool active = true;
    bool requested = false;
};

// Mutations from the continuous session are replayed in campaign order.
enum class LineEvent { Reserve, Depart, Burn, Expend, Divert, Land, Inspect, Fill, Arm, Release, Destroy, Exhaust, Convert, Offload, DirectHit, HaulHit, Guide, Deliver, Park };

struct Airframe {
    Vec3 objective;
    bool support_load = false; // only a provisional background support debit can be reclaimed
    bool guided = false; // airborne assignment now stepped by the continuous session
    bool local = false, inspected = false, tanker = false;
    // Fictional Pannonian conversion programme. Only this regiment has receiver kits.
    bool Probe() const { return interceptor && type == "mig23ml"; }
    std::size_t origin = 0, home = 0;
    double departed_h = 0.;
    enum class Duty { Ready, Ferry, Intercept, Support, Service, Lost };
    // Recorded at the actual transition. Debriefing must not infer a cause from a nearby raid.
    enum class Loss { None, Combat, Exposed, Covered, Captured, NoField, NoFuel };
    Loss loss = Loss::None;
    double loss_fraction = 0.0;
    double loss_h = -1.0;
    std::string regiment;
    std::string type;
    std::size_t field = 0;   // destination during a ferry, recovery field during an intercept
    Duty duty = Duty::Ready;
    double until_h = 0.0;
    double available_h = 0.0;
    int fuel_kg = 0;
    bool armed = false;
    bool interceptor = true;
    int tank_kg = 2400;
    int cargo = 0;
    std::size_t receiver = 0;
    bool NeedsLoad() const { return interceptor || type == "mi24d" || type == "l39" || regiment == "fb_regiment"; }
    bool Lift() const { return type == "mi8" || type == "an26" || type == "an2"; }
    bool Rotary() const { return type == "mi2" || type == "mi8" || type == "mi24d"; }
    bool Flying() const { return duty == Duty::Ferry || duty == Duty::Intercept || duty == Duty::Support; }
};

struct ScrambleOffer {
    Vec3 objective;
    std::string regiment;
    std::string type;
    std::vector<std::size_t> aircraft;
    double distance_m = 0.0;
};

// One physical transfer, even when the recipient has less room than requested.
inline int MoveGoods(int& src, int& dst, int count) {
    const int amount = std::max(0, std::min(src, count));
    src -= amount;
    dst += amount;
    return amount;
}

// Absolute, non-replenishing inventory. A dispatch permanently retires the
// issued items even if a load is later cancelled, captured or destroyed.
struct BatteryBin {
    int opening=0,left=0,issued=0,lost=0;
};
using BatteryBins=std::map<std::string,BatteryBin>;
class RearServices {
    friend class CampaignFlights;
public:
    bool On() const { return !nodes_.empty(); }
    bool LimitedSpares() const {return !reserve_.empty();}
    const std::map<std::size_t,BatteryBins>& BatteryStores() const {return reserve_;}
    int Spares(std::size_t depot,const std::string& item) const {
        const auto store=reserve_.find(depot);
        if (store==reserve_.end()) return 0;
        const auto bin=store->second.find(item);
        return bin==store->second.end()?0:bin->second.left;
    }
    int Remaining(const std::string& item) const {
        int count=0;
        for (const auto& store:reserve_) count+=Spares(store.first,item);
        return count;
    }
    bool CanIssue(std::size_t depot,const BatteryStock& manifest) const {
        for (const auto& row:manifest)
            if (row.second<=0 || Spares(depot,row.first)<row.second) return false;
        return true;
    }
    bool IssueUnit(std::size_t depot,const std::string& key,int fuel,const std::vector<ObjectState>& truth) {
        if (key.rfind("unit_",0)!=0 || Spares(depot,key)<1 || !Open(depot,truth) ||
            !PayTransfer(depot,fuel)) return false;
        DebitReserve(depot,{{key,1}});
        return true;
    }
    const FreightAccount& Account() const { return book_; }
    const std::vector<Airframe>& Fleet() const { return fleet_; }
    const Depot& Node(std::size_t i) const { return nodes_[i]; }
    int Sorties() const { return sorties_; }
    int Rebases() const { return rebases_; }
    int Repairs() const { return repairs_; }
    int Mustered() const { return mustered_; }
    int SupportSorties() const { return support_sorties_; }
    int SupportTransfers() const { return support_transfers_; }
    int Stands(const AirWarData& d, std::size_t i) const {
        return i < nodes_.size() && nodes_[i].def >= 0 ? Definition(d,i).stands : 0;
    }
    bool CanUse(std::size_t i, const Airframe& f, const std::vector<ObjectState>& truth) const {
        if (i >= nodes_.size() || !nodes_[i].active || nodes_[i].def < 0 ||
            (!f.Rotary() && truth[i].id == "dombas_heliport")) return false;
        return Accepts(truth[i].function, truth[i].overrun, RunwayFor(f.type));
    }
    bool Dispatchable(const AirWarData& d, const Airframe& f, const std::vector<ObjectState>& truth) const {
        return !f.local && f.duty == Airframe::Duty::Ready && CanUse(f.field,f,truth) &&
               (f.Rotary() ? Command(f.field,truth) : CanFly(d,f.field,truth));
    }

    bool ApplyLine(const AirWarData& d, const std::vector<ObjectState>& truth, std::size_t k,
                   LineEvent action, int value, double at_h, int receiver = -1) {
        using Duty = Airframe::Duty;
        if (k >= fleet_.size() || value < 0) return false;
        auto& f = fleet_[k];
        if (f.duty == Duty::Lost) return false;
        if (action == LineEvent::DirectHit) {
            f.loss_h = at_h;
            Lose(f,Airframe::Loss::Combat);
            return true;
        }
        if (action == LineEvent::Convert) {
            if (d.theatre.year < 1985 || f.type != "an26" || f.regiment != "transport_squadron" ||
                f.tanker || f.local || f.duty != Duty::Ready ||
                std::count_if(fleet_.begin(),fleet_.end(),[](const auto& ac){ return ac.tanker; }) >= 2) return false;
            f.tanker = true;
            return true;
        }
        // The background scheduler has already charged the trip. The live controller
        // now owns arrival, so crossing until_h cannot unload or renew this aircraft.
        if (action == LineEvent::Guide) {
            if (f.local || f.guided || !f.Flying()) return false;
            // New live assignments take physical custody of the precharged load.
            // Legacy Guide actions (zero) and resolved interceptions keep their original debit.
            if (value==1 && f.duty==Duty::Support && f.support_load && !f.armed && book_.used[AirLoads]>0) {
                --book_.used[AirLoads];
                f.armed=true;
            }
            f.support_load=false;
            f.guided = true;
            return true;
        }
        if (action == LineEvent::Deliver) {
            if (!f.guided || !f.cargo || !Open(f.receiver,truth)) return false;
            nodes_[f.receiver].incoming[Rations] -= f.cargo;
            book_.delivered[Rations] += MoveGoods(f.cargo,nodes_[f.receiver].stock[Rations],f.cargo);
            return true;
        }
        if (action == LineEvent::Park) {
            if (!f.guided || (static_cast<std::size_t>(value)!=f.field && static_cast<std::size_t>(value)!=f.origin)) return false;
            // Cancellation on the ground can leave the flight at a closed origin.
            f.field = static_cast<std::size_t>(value);
            // An aborted mission brings its consignment to the actual recovery base.
            if (f.cargo) {
                nodes_[f.receiver].incoming[Rations] -= f.cargo;
                MoveGoods(f.cargo,nodes_[f.field].stock[Rations],f.cargo);
            }
            f.guided = false;
            f.duty = Duty::Service;
            f.until_h = at_h + 1.;
            return true;
        }
        const bool movement = f.guided && (action == LineEvent::Burn || action == LineEvent::Expend || action == LineEvent::Divert || action == LineEvent::Exhaust);
        if (action != LineEvent::Reserve && !f.local && !movement) return false;
        auto& stock = nodes_[f.field].stock;
        const bool service = f.duty == Duty::Service && CanUse(f.field,f,truth);
        switch (action) {
            case LineEvent::Reserve:
                if (!Dispatchable(d,f,truth)) return false;
                f.local = true;
                f.inspected = false;
                break;
            case LineEvent::Depart:
                if (f.duty != Duty::Ready || !CanUse(f.field,f,truth)) return false;
                f.origin = f.field;
                f.departed_h = at_h;
                f.duty = f.interceptor ? Duty::Intercept : Duty::Support;
                if (f.interceptor) ++sorties_; else ++support_sorties_;
                break;
            case LineEvent::Offload: {
                if (!f.tanker || !f.Flying() || receiver < 0 || static_cast<std::size_t>(receiver) >= fleet_.size() ||
                    value <= 0 || value > f.fuel_kg - f.tank_kg/3) return false;
                auto& dst = fleet_[static_cast<std::size_t>(receiver)];
                if (!dst.Probe() || !dst.Flying() || !dst.local || value > dst.tank_kg-dst.fuel_kg) return false;
                MoveGoods(f.fuel_kg,dst.fuel_kg,value);
                break;
            }
            case LineEvent::Burn:
                if (!f.Flying() || value > f.fuel_kg) return false;
                MoveGoods(f.fuel_kg, book_.used[JetKg], value);
                break;
            case LineEvent::Expend:
                if (!f.Flying() || !f.armed) return false;
                f.armed = false;
                ++book_.used[AirLoads];
                break;
            case LineEvent::Divert: {
                const auto dest = static_cast<std::size_t>(value);
                if (!f.Flying() || !CanUse(dest,f,truth) || !Definition(d,dest).stands) return false;
                f.field = dest;
                ++rebases_;
                break;
            }
            case LineEvent::Land:
                if (!f.Flying()) return false;
                f.duty = Duty::Service;
                break;
            case LineEvent::Inspect:
                if (!service || f.inspected || stock[Parts] < 1) return false;
                f.inspected = true;
                MoveGoods(stock[Parts],book_.used[Parts],1);
                break;
            case LineEvent::Fill:
                if (!service || !f.inspected || value > f.tank_kg-f.fuel_kg || stock[JetKg] < value) return false;
                MoveGoods(stock[JetKg],f.fuel_kg,value);
                break;
            case LineEvent::Arm:
                if (!service || !f.inspected || f.armed || !f.NeedsLoad() || !stock[AirLoads]) return false;
                --stock[AirLoads];
                f.armed = true;
                break;
            case LineEvent::Release:
                if (f.Flying() || (f.duty == Duty::Service && !f.inspected) || f.fuel_kg != f.tank_kg || (f.NeedsLoad() && !f.armed)) return false;
                f.local = false;
                f.duty = Duty::Ready;
                break;
            case LineEvent::Destroy:
            case LineEvent::Exhaust:
                f.loss_h = at_h;
                f.local = false;
                Lose(f,action == LineEvent::Exhaust ? Airframe::Loss::NoFuel : Airframe::Loss::Combat);
                break;
            default: return false;
        }
        return true;
    }

    bool PayTransfer(std::size_t i,int litres) {
        if (i>=nodes_.size() || nodes_[i].def<0 || litres<=0 || nodes_[i].stock[DieselL]<litres) return false;
        return MoveGoods(nodes_[i].stock[DieselL],book_.used[DieselL],litres)==litres;
    }
    // Materials travelling with an engineer team are neither warehouse stock
    // nor consumed until unloading. Diesel is spent on dispatch.
    bool CanSupplyWorks(std::size_t i,int lots,int litres,const std::vector<ObjectState>& truth,Goods goods) const {
        return i<nodes_.size() && nodes_[i].def>=0 && Open(i,truth) && lots>0 && litres>=0 &&
            (goods==Stores || goods==Parts) && nodes_[i].stock[goods]>=lots && nodes_[i].stock[DieselL]>=litres;
    }
    bool LoadWorks(std::size_t i, int lots, int litres, const std::vector<ObjectState>& truth,Goods goods=Stores,
                   const BatteryStock& manifest={}) {
        if (!CanSupplyWorks(i,lots,litres,truth,goods) || !CanIssue(i,manifest)) return false;
        if (!manifest.empty()) DebitReserve(i,manifest);
        MoveGoods(nodes_[i].stock[goods],works_load_[goods],lots);
        MoveGoods(nodes_[i].stock[DieselL],book_.used[DieselL],litres);
        return true;
    }
    void UnloadWorks(int lots, bool lost,Goods goods=Stores) {
        const int moved=MoveGoods(works_load_[goods],lost ? book_.lost[goods] : book_.used[goods],lots);
        if (!lost) book_.delivered[goods] += moved;
    }
    int WorksLoad(Goods goods=Stores) const { return works_load_[goods]; }
    bool Balanced() const {
        for (const auto& store:reserve_) for (const auto& row:store.second) {
            const auto& bin=row.second;
            if (bin.left<0 || bin.issued<0 || bin.lost<0 || bin.left+bin.issued+bin.lost!=bin.opening) return false;
        }
        Freight sum=works_load_;
        Freight reserved{}, carried{};
        for (std::size_t i = 0; i < nodes_.size(); ++i) {
            const auto& n = nodes_[i];
            for (int g = 0; g < GoodsCount; ++g) {
                if (n.stock[g] < 0 || n.incoming[g] < 0) return false;
                sum[g] += n.stock[g];
                reserved[g] += n.incoming[g];
                if (n.def < 0) carried[g] += n.stock[g];
            }
        }
        for (const auto& f : fleet_) {
            sum[JetKg] += f.fuel_kg;
            sum[Rations] += f.cargo;
            carried[Rations] += f.cargo;
            sum[AirLoads] += f.armed ? 1 : 0;
        }
        for (int g = 0; g < GoodsCount; ++g) {
            if (sum[g] + book_.used[g] + book_.lost[g] != book_.opening[g] + book_.produced[g]) return false;
        }
        return reserved == carried;
    }

    void Init(const AirWarData& d, const std::vector<ObjectState>& truth) {
        *this = RearServices{};
        const auto& th = d.theatre;
        if (th.stores.empty()) return;
        nodes_.resize(truth.size());
        for (std::size_t k = 0; k < th.stores.size(); ++k) {
            const auto& s = th.stores[k];
            const auto i = static_cast<std::size_t>(th.IndexOf(s.object));
            Depot& n = nodes_[i];
            if (d.finite_battery_stock) for (const auto& row:s.battery_stock)
                reserve_[i][row.first]={row.second,row.second,0,0};
            n.def = static_cast<int>(k);
            n.active = s.establish_h == 0;
            n.command = th.IndexOf(s.command);
            for (int g = 0; g < GoodsCount; ++g) {
                n.stock[g] = s.capacity[g] * s.initial_pct / 100;
                book_.opening[g] += n.stock[g];
            }
            if (s.stands) fields_.push_back(i);
            // A launcher carries its initial issue in ObjectState. Do not also stock the same rounds here.
            if (th.objects[i].defence.missiles > 0) {
                for (int g = Osa; g < GoodsCount; ++g) {
                    book_.opening[g] -= n.stock[g];
                    n.stock[g] = 0;
                }
            }
            if (th.objects[i].kind == ObjectKind::Troops && !s.muster_h) {
                book_.opening[People] -= n.stock[People];
                book_.opening[Vehicles] -= n.stock[Vehicles];
                n.stock[People] = n.stock[Vehicles] = 0;
            }
            // Initial loads were issued before hour zero. Every further round is a delivery.
            for (const auto& reg : d.air_combat.ours.regiments) {
                if (reg.id != s.regiment) continue;
                for (const auto& type : reg.types) {
                    for (int j = 0; j < type.second; ++j) {
                        Airframe f;
                        f.field = i;
                        f.regiment = reg.id;
                        f.type = type.first;
                        Equip(f);
                        fleet_.push_back(f);
                    }
                }
            }
        }
        // Support aircraft come from their own service. The reconnaissance squadron shares its parent's field.
        for (const auto& unit : d.aviation) {
            const auto* host = &unit;
            if (host->objects.empty()) for (const auto& u : d.aviation) if (unit.parent == u.id) host = &u;
            for (const auto i : fields_) {
                if (std::find(host->objects.begin(), host->objects.end(), truth[i].id) == host->objects.end()) continue;
                for (const auto& item : unit.equipment) {
                    for (int j = 0; j < item.second; ++j) {
                        Airframe f;
                        f.regiment = unit.id;
                        f.type = item.first;
                        f.field = i;
                        f.interceptor = false;
                        f.tank_kg = f.type == "su22m3" || f.type == "an26" ? 3100 : f.type == "mi2" || f.type == "an2" ? 500 : 1100;
                        Equip(f);
                        fleet_.push_back(f);
                    }
                }
                break;
            }
        }
        for (auto& f : fleet_) f.home = f.origin = f.field;
        for (const auto& l : th.supply_lines) {
            from_.push_back(static_cast<std::size_t>(th.IndexOf(l.from)));
            to_.push_back(static_cast<std::size_t>(th.IndexOf(l.to)));
        }
    }

    // External issues (the physical battery) are recorded as replay actions at the campaign boundary.
    bool Issue(std::size_t i, int g, int count, const std::vector<ObjectState>& truth) {
        if (i >= nodes_.size() || nodes_[i].def < 0 || g < 0 || g >= GoodsCount || count <= 0 || !Open(i, truth) || nodes_[i].stock[g] < count) return false;
        MoveGoods(nodes_[i].stock[g], book_.used[g], count);
        return true;
    }

    // The original replacement delay still applies. Draw from the motor pool only once on return to service.
    bool ReplaceColumn(const AirWarData& d, const std::vector<ObjectState>& truth, std::size_t li) {
        const int base = d.theatre.IndexOf("army_rear_base");
        if (base < 0) return false;
        const auto i = static_cast<std::size_t>(base);
        const auto& line = d.theatre.supply_lines[li];
        const bool road = line.net == "road" || line.net == "march";
        const int vehicles = road ? std::max(1, line.vehicles / 2) : 0;
        const int parts = road ? 1 : 6;
        const int people = std::max(2, vehicles);
        const auto& inventory = nodes_[i].stock;
        if (!Open(i, truth) || inventory[Vehicles] < vehicles || inventory[Parts] < parts || inventory[People] < people) return false;
        if (vehicles) Issue(i, Vehicles, vehicles, truth);
        Issue(i, Parts, parts, truth);
        Issue(i, People, people, truth);
        return true;
    }

    // Runway denial affects access and repair time. It is not a direct hit on parked aircraft
    // or the stores at that airfield. Accumulate only the actual drop, including mixed raids.
    void RunwayHit(const AirWarData& d, std::size_t i, double drop) {
        if (i < nodes_.size() && nodes_[i].def >= 0 && Definition(d, i).stands &&
            d.tuning.Get("logistics.parking_mode") >= 1.0) nodes_[i].runway_drop += std::max(0.0, drop);
    }

    // Capture and combat losses before this step's repairs. Stock in transit belongs only to the column.
    void Damage(const AirWarData& d, const std::vector<ObjectState>& truth, int target = -1, double at_h = -1.0) {
        if (!On()) return;
        const auto first = target < 0 ? 0u : static_cast<std::size_t>(target);
        const auto end = target < 0 ? nodes_.size() : std::min(nodes_.size(), first + 1);
        for (std::size_t i = first; i < end; ++i) {
            auto& n = nodes_[i];
            const auto& ob = d.theatre.objects[i];
            const double fn = truth[i].overrun ? 0.0 : truth[i].function;
            const double drop = n.condition - fn - (truth[i].overrun ? 0.0 : n.runway_drop);
            n.runway_drop = 0.0;
            const double fraction = drop > 0.0 ? drop / n.condition : 0.0;
            n.condition = fn;
            if (drop <= 0.0) continue;
            const bool moving = ob.supply_line >= 0;
            const double loss = moving || truth[i].overrun ? fraction : fraction * (1.0 - 0.8 * ob.hardness);
            const auto reserve=reserve_.find(i);
            if (reserve!=reserve_.end()) for (auto& row:reserve->second) {
                auto& bin=row.second;
                const int writtenOff=fn<=0.?bin.left:static_cast<int>(std::round(bin.left*loss));
                MoveGoods(bin.left,bin.lost,writtenOff);
            }
            for (int g = 0; g < GoodsCount; ++g) {
                const int amount = MoveGoods(n.stock[g], book_.lost[g], static_cast<int>(std::round(n.stock[g] * loss)));
                if (moving) nodes_[to_[static_cast<std::size_t>(ob.supply_line)]].incoming[g] -= amount;
            }
            if (n.def < 0) continue;
            const auto& s = Definition(d, i);
            if (s.establish_h && fn <= 0.0) {
                n.active = false;
                n.work_h = 0.0;
            }
            if (!s.stands) continue;
            int parked = 0;
            double damage = 0.0;
            for (auto& f : fleet_) {
                if (f.field != i || f.Flying() || f.duty == Airframe::Duty::Lost) continue;
                const bool sheltered = ++parked <= s.shelters;
                damage += truth[i].overrun ? 1.0 : fraction * (sheltered ? 0.25 * (1.0 - ob.hardness) : 0.8);
                if (damage >= 1.0) {
                    f.loss_fraction = fraction;
                    f.loss_h = at_h;
                    Lose(f, truth[i].overrun ? Airframe::Loss::Captured :
                            sheltered ? Airframe::Loss::Covered : Airframe::Loss::Exposed);
                    damage -= 1.0;
                }
            }
        }
    }

    void Hold(std::size_t i, const std::string& reason) { nodes_[i].hold = reason; }

    bool Load(const AirWarData& d, const std::vector<ObjectState>& truth, std::size_t i, std::size_t li, double length_m) {
        const auto src = from_[li], dst = to_[li];
        auto& reason = nodes_[i].hold;
        reason.clear();
        const auto wait = [&](const char* why) { reason = why; return false; };
        if (!Open(src, truth)) return wait("Dispatch point closed");
        if (truth[dst].overrun || truth[dst].function <= 0.0) return wait("Receiving point unavailable");
        const auto& l = d.theatre.supply_lines[li];
        const auto& s = Definition(d, dst);
        auto& dest = nodes_[dst];
        auto& origin = nodes_[src];
        const auto& source = Definition(d, src);
        if (source.muster_h && origin.work_h < source.muster_h && l.freight[People]) return wait("Muster incomplete");
        if (l.freight[People] && l.freight[Vehicles] && (origin.stock[People] < 5 || !origin.stock[Vehicles])) return wait("Waiting for troops and vehicles");
        if (s.establish_h && !dest.requested) return false;
        if (s.establish_h && !dest.active && dest.stock[Stores] + dest.incoming[Stores] >= 8) return false;
        const auto& ob = d.theatre.objects[dst];
        if (nodes_[i].stock != Freight{}) return true;
        // Pay for a round trip before releasing any cargo. A stranded column has already drawn its allocation.
        const double litres_km = l.net == "rail" ? 3.0 : l.net == "river" ? 2.0 : 0.32 * l.vehicles * truth[i].function;
        const int journey_l = static_cast<int>(std::ceil(2.0 * length_m * litres_km / 1000.0));
        if (origin.stock[DieselL] < journey_l) return wait("Insufficient fuel for return journey");
        bool needed = false;
        // A flight-line shortage warrants a small urgent delivery on the
        // existing route, even below the ordinary quarter-load threshold.
        Freight requested{};
        if (s.stands) for (const auto& ac : fleet_) {
            if (!ac.local || ac.field!=dst || ac.duty==Airframe::Duty::Lost) continue;
            requested[JetKg]+=ac.Flying() ? ac.tank_kg : ac.tank_kg-ac.fuel_kg;
            if (!ac.inspected) ++requested[Parts];
            if (ac.NeedsLoad() && !ac.armed) ++requested[AirLoads];
        }
        for (int g = 0; g < GoodsCount; ++g) {
            if (!l.freight[g] || (!dest.active && g != Stores)) continue;
            int want = s.capacity[g] - dest.stock[g] - dest.incoming[g];
            if (ob.defence.missiles > 0 && g >= Osa) want -= std::max(0, truth[dst].missiles);
            const bool urgent=requested[g]>dest.stock[g]+dest.incoming[g];
            if (want <= 0 || (!urgent && want < s.capacity[g] / 4 && g < Osa && !s.establish_h)) continue;
            needed = true;
            const int load = static_cast<int>(std::ceil(l.freight[g] * truth[i].function * truth[src].function));
            const int available = origin.stock[g] - (g == DieselL ? journey_l : 0);
            const int amount = MoveGoods(origin.stock[g], nodes_[i].stock[g], std::min({want, load, available}));
            dest.incoming[g] += amount;
        }
        if (nodes_[i].stock != Freight{}) MoveGoods(origin.stock[DieselL], book_.used[DieselL], journey_l);
        if (source.muster_h && nodes_[i].stock[People]) origin.work_h = 0.0;
        if (nodes_[i].stock != Freight{}) return true;
        if (needed) return wait("Requested cargo unavailable at origin");
        return false;
    }

    bool Unload(const std::vector<ObjectState>& truth, std::size_t i, std::size_t li) {
        const auto dst = to_[li];
        if (truth[dst].overrun || truth[dst].function <= 0.0) return false;
        for (int g = 0; g < GoodsCount; ++g) {
            const int amount = MoveGoods(nodes_[i].stock[g], nodes_[dst].stock[g], nodes_[i].stock[g]);
            nodes_[dst].incoming[g] -= amount;
            book_.delivered[g] += amount;
        }
        return true;
    }

    void Work(const AirWarData& d, std::vector<ObjectState>& truth, double dt, const LineOfContact* front,
              std::vector<std::string>* events) {
        elapsed_h_ += dt;
        if (elapsed_h_ + 1e-8 < hour_ + 1.0) return;
        // The outer campaign subdivides an hour for live raids. Issue once per completed hour.
        while (elapsed_h_ + 1e-8 >= hour_ + 1.0) {
            ++hour_;
            const auto functioning = [&](const char* id) {
                const int idx = d.theatre.IndexOf(id);
                return idx < 0 || truth[static_cast<std::size_t>(idx)].overrun ? 0.0 : truth[static_cast<std::size_t>(idx)].function;
            };
            const double grid = std::max(functioning("capital_power"), 0.5 * functioning("paksany_power"));
            const double crude = std::max(functioning("ps_main"), 0.5 * functioning("ps_neutral"));
            for (std::size_t i = 0; i < nodes_.size(); ++i) {
                auto& n = nodes_[i];
                if (n.def < 0) continue;
                const auto& s = Definition(d, i);
                const auto& ob = d.theatre.objects[i];
                auto& st = truth[i];
                if (st.overrun || st.function <= 0.0) continue;
                const bool orders = Command(i, truth) || functioning("javor_reserve") > 0.4;
                if (!n.active) {
                    // Road parties establish a site only on a front that needs it. An unopened site accepts construction stores alone.
                    const double depth = front ? front->DistanceTo(st.pos) : 50000.0;
                    if (orders && depth > 0.0 && depth < 110000.0) n.requested = true;
                    if (n.requested && n.stock[Stores] >= 8 && ++n.work_h >= s.establish_h) {
                        MoveGoods(n.stock[Stores], book_.used[Stores], 8);
                        n.active = true;
                        if (events) events->push_back(ob.name + " opened after delivery of stores");
                    }
                    continue;
                }
                const double rate = st.function * (ob.kind == ObjectKind::Port ? 1.0 : grid) *
                                    (ob.kind == ObjectKind::Refinery ? crude : 1.0);
                for (int g = 0; g < GoodsCount; ++g) {
                    if (!s.daily[g]) continue;
                    n.fractions[g] += s.daily[g] * rate / 24.0;
                    int supply = static_cast<int>(n.fractions[g]);
                    n.fractions[g] -= supply;
                    const int room = s.capacity[g] - n.stock[g] - n.incoming[g];
                    book_.produced[g] += MoveGoods(supply, n.stock[g], room);
                }
                if (s.muster_h) {
                    if (orders && n.stock[Rations] && n.stock[People] && n.stock[Vehicles]) {
                        Issue(i, Rations, 1, truth);
                        n.work_h += st.function;
                    }
                    continue;
                }
                // The last working generator carries the load. Redundant sets
                // alternate on the same site bus. Account for consumption once.
                const bool plant=d.adaptive_defence && st.equipment.Count("power")>0 && s.capacity[DieselL]>0;
                if (plant) {
                    const bool running=st.equipment.Supplied("power") && !st.march && st.travelling_until_h<=hour_;
                    const int cost=st.equipment.watch.mode==WatchOrder::Routine?12:8;
                    const bool fed=!running || n.stock[DieselL]>=cost;
                    if (running && fed) MoveGoods(n.stock[DieselL],book_.used[DieselL],cost);
                    if (events && fed!=st.equipment.generator_fed) events->push_back(ob.name+
                        (fed?" · generator supply restored":" · generator stopped, diesel unavailable"));
                    st.equipment.generator_fed=fed;
                }
                if (ob.defence.missiles > 0) {
                    const int family = GoodsIndex(ob.defence.system);
                    if (family >= Osa && st.function > 0.3 && !st.overrun && !st.march && st.travelling_until_h<=hour_ && st.missiles >= 0) {
                        book_.used[family] += MoveGoods(n.stock[family], st.missiles, st.equipment.ReloadRoom(ob.defence.missiles - st.missiles));
                        st.equipment.Reconcile(st.missiles);
                    }
                    const double movement = last_pos_.count(i) ? Dist2d(st.pos, last_pos_.at(i)) : 0.0;
                    last_pos_[i] = st.pos;
                    const int use_l = (plant?0:12) + static_cast<int>(std::ceil(movement * 0.004));
                    MoveGoods(n.stock[DieselL], book_.used[DieselL], use_l);
                    st.supply = std::min(1.0, n.stock[DieselL] / 600.0);
                } else if (plant && ob.kind==ObjectKind::EwRadar) {
                    const double distance=last_pos_.count(i)?Dist2d(st.pos,last_pos_.at(i)):0.;
                    last_pos_[i]=st.pos;
                    MoveGoods(n.stock[DieselL],book_.used[DieselL],static_cast<int>(std::ceil(.004*distance)));
                    st.supply=std::min(1.,n.stock[DieselL]/600.);
                } else if (ob.kind == ObjectKind::Troops) {
                    const double moved = Dist2d(st.pos, last_pos_.count(i) ? last_pos_.at(i) : st.pos);
                    last_pos_[i] = st.pos;
                    for (const int g : {DieselL, Rounds, Rations}) {
                        n.fractions[g] += s.capacity[g] * d.tuning.Get("logistics.consumption_per_day") / 24.0;
                        if (g == DieselL) n.fractions[g] += moved * 0.025;
                        const int use = static_cast<int>(n.fractions[g]);
                        n.fractions[g] -= use;
                        MoveGoods(n.stock[g], book_.used[g], use);
                    }
                    st.supply = 1.0;
                    for (int g : {DieselL, Rounds, Rations}) st.supply = std::min(st.supply, double(n.stock[g]) / s.capacity[g]);
                    // The ground war already accepts a rise in the tied object's strength as replacements.
                    if (st.supply > 0.1 && st.function > 0.3 && st.function < 0.995 && n.stock[Parts] && ++n.repair_h >= 4) {
                        n.repair_h = 0.0;
                        Issue(i, Parts, 1, truth);
                        st.function = std::min(1.0, st.function + 0.005);
                        ++repairs_;
                        if (n.stock[People] >= 5 && n.stock[Vehicles] && st.function <= 0.99) {
                            Issue(i, People, 5, truth);
                            Issue(i, Vehicles, 1, truth);
                            st.function += 0.01;
                            mustered_ += 5;
                        }
                    }
                }
            }
            Turnaround(d, truth, front, events);
        }
    }

    int Ready(std::size_t field) const {
        int ready = 0;
        for (const auto& f : fleet_) if (!f.local && f.interceptor && f.field == field && f.duty == Airframe::Duty::Ready) ++ready;
        return ready;
    }

    ScrambleOffer Offer(const AirWarData& d, const std::vector<ObjectState>& truth, const Vec3& at) const {
        ScrambleOffer best;
        double distance = 1e18;
        for (const auto i : fields_) {
            const double leg = Dist2d(truth[i].pos, at);
            if (leg >= distance || leg > 325000.0 || !CanFly(d, i, truth)) continue;
            // A lone survivor must not prevent another flight at the same field from scrambling.
            std::map<std::pair<std::string, std::string>, ScrambleOffer> flights;
            for (std::size_t k = 0; k < fleet_.size(); ++k) {
                const auto& f = fleet_[k];
                if (f.local || !CanUse(i,f,truth) || !f.interceptor || f.field != i || f.duty != Airframe::Duty::Ready) continue;
                auto& next = flights[{f.regiment, f.type}];
                next.objective = at;
                next.regiment = f.regiment;
                next.type = f.type;
                next.aircraft.push_back(k);
                if (next.aircraft.size() >= 2) {
                    distance = next.distance_m = leg;
                    best = next;
                    if (next.aircraft.size() == 4) break;
                }
            }
        }
        return best;
    }

    void Fly(const ScrambleOffer& offer, int count, int losses, bool combat, double t_h) {
        for (int j = 0; j < count && static_cast<std::size_t>(j) < offer.aircraft.size(); ++j) {
            auto& f = fleet_[offer.aircraft[static_cast<std::size_t>(j)]];
            if (f.local || f.duty != Airframe::Duty::Ready) continue;
            f.origin = f.field;
            f.objective = offer.objective;
            f.departed_h = t_h;
            ++sorties_;
            if (j < losses) {
                Lose(f, Airframe::Loss::Combat);
                continue;
            }
            const double cruise_s = 2.0 * offer.distance_m / 240.0;
            const double demand = 0.48 * (cruise_s + 180.0 + (combat ? 75.0 * BurnFactor(1.25, 4.0, true) : 0.0));
            MoveGoods(f.fuel_kg, book_.used[JetKg], static_cast<int>(std::ceil(demand)));
            if (combat && f.armed) {
                f.armed = false;
                ++book_.used[AirLoads];
            }
            f.duty = Airframe::Duty::Intercept;
            f.until_h = t_h + (cruise_s + 300.0) / 3600.0;
        }
    }

private:
    std::map<std::size_t,BatteryBins> reserve_;
    void DebitReserve(std::size_t depot,const BatteryStock& manifest) {
        for (const auto& row:manifest) {
            auto& b=reserve_.at(depot).at(row.first);
            MoveGoods(b.left,b.issued,row.second);
        }
    }
    const StoreDef& Definition(const AirWarData& d, std::size_t i) const {
        return d.theatre.stores[static_cast<std::size_t>(nodes_[i].def)];
    }
    bool Open(std::size_t i, const std::vector<ObjectState>& truth) const {
        return nodes_[i].active && truth[i].function > 0.3 && !truth[i].overrun;
    }
    bool Command(std::size_t i, const std::vector<ObjectState>& truth) const {
        return nodes_[i].command < 0 || Open(static_cast<std::size_t>(nodes_[i].command), truth);
    }
    bool CanFly(const AirWarData& d, std::size_t i, const std::vector<ObjectState>& truth) const {
        if (d.integrated_air && d.field_perception && d.sector_reports && d.national_picture &&
            !d.air_lines.exchanges.empty() && d.theatre.year>=1985 && nodes_[i].command>=0) {
            // Standing duty survives a national outage. A local command post
            // must still be staffed. Other services keep their own chain.
            const auto& owner=truth[static_cast<std::size_t>(nodes_[i].command)].id;
            if (owner==d.air_lines.primary || owner==d.air_lines.reserve) {
                if (!Open(i,truth)) return false;
                for (const auto& key:{d.air_lines.primary,d.air_lines.reserve,std::string("sector1_cp"),
                        std::string("sector1_cp_alt"),std::string("sector2_cp"),std::string("sector2_cp_alt")}) {
                    const int j=d.theatre.IndexOf(key);
                    if (j>=0 && Open(static_cast<std::size_t>(j),truth)) return true;
                }
                return false;
            }
        }
        const int alt = d.theatre.IndexOf("javor_cp");
        return Open(i, truth) && (Command(i, truth) || (alt >= 0 && Open(static_cast<std::size_t>(alt), truth)));
    }
    void Lose(Airframe& f, Airframe::Loss cause) {
        f.local = false;
        if (f.cargo > 0) {
            nodes_[f.receiver].incoming[Rations] -= f.cargo;
            MoveGoods(f.cargo,book_.lost[Rations],f.cargo);
        }
        f.guided = false;
        f.loss = cause;
        f.duty = Airframe::Duty::Lost;
        MoveGoods(f.fuel_kg, book_.lost[JetKg], f.fuel_kg);
        if (f.armed) ++book_.lost[AirLoads];
        f.armed = false;
    }
    void Equip(Airframe& f) {
        auto& stock = nodes_[f.field].stock;
        MoveGoods(stock[JetKg], f.fuel_kg, f.tank_kg - f.fuel_kg);
        if (f.NeedsLoad() && !f.armed && stock[AirLoads] > 0) {
            --stock[AirLoads];
            f.armed = true;
        }
        f.duty = (!f.NeedsLoad() || f.armed) && f.fuel_kg == f.tank_kg ? Airframe::Duty::Ready : Airframe::Duty::Service;
    }

    void Turnaround(const AirWarData& d, const std::vector<ObjectState>& truth, const LineOfContact* front, std::vector<std::string>* events) {
        std::map<std::size_t, int> parked, serviced;
        for (const auto& f : fleet_) if (f.duty != Airframe::Duty::Lost) ++parked[f.field];
        for (auto& f : fleet_) {
            if (f.local || f.guided || f.duty == Airframe::Duty::Lost || f.until_h > hour_) continue;
            if (f.Flying()) {
                if (f.cargo) {
                    nodes_[f.receiver].incoming[Rations] -= f.cargo;
                    if (Open(f.receiver, truth))
                        book_.delivered[Rations] += MoveGoods(f.cargo, nodes_[f.receiver].stock[Rations], f.cargo);
                    else
                        MoveGoods(f.cargo, book_.lost[Rations], f.cargo);
                }
                if (!CanUse(f.field, f, truth)) {
                    std::size_t alternate = f.field;
                    double distance = 1e18;
                    for (const auto i : fields_) {
                        const double leg = Dist2d(truth[i].pos, truth[f.field].pos);
                        if (leg < distance && (f.Rotary() || truth[i].id != "dombas_heliport") && CanUse(i,f,truth) && parked[i] < Definition(d, i).stands) {
                            alternate = i;
                            distance = leg;
                        }
                    }
                    if (alternate == f.field || !Ferry(f, alternate, distance, parked)) {
                        --parked[f.field];
                        Lose(f, alternate == f.field ? Airframe::Loss::NoField : Airframe::Loss::NoFuel);
                    }
                    continue;
                }
                f.duty = Airframe::Duty::Service;
                f.until_h = hour_ + 1.0;
                continue;
            }
            if (f.duty != Airframe::Duty::Service || !CanUse(f.field,f,truth)) continue;
            const int slots = std::max(1, static_cast<int>(Definition(d, f.field).stands * truth[f.field].function / 5.0));
            const auto& stock = nodes_[f.field].stock;
            if (serviced[f.field] >= slots || !stock[Parts] || (f.NeedsLoad() && !f.armed && !stock[AirLoads]) || stock[JetKg] + f.fuel_kg < f.tank_kg) continue;
            ++serviced[f.field];
            Issue(f.field, Parts, 1, truth);
            Equip(f);
        }
        if (!front || hour_ % 6) return;
        // The air staff can split a crowded support regiment before the runway closes. Life-saving
        // withdrawals may use any compatible field. Routine moves need better cover or a working lift base.
        std::map<std::size_t, int> leaving;
        for (auto& f : fleet_) {
            const auto src = f.field;
            if (f.local || !CanUse(src,f,truth) || f.interceptor || f.duty != Airframe::Duty::Ready || f.available_h > hour_ ||
                leaving[src] >= 2 || !CanFly(d, src, truth)) continue;
            const auto& origin = Definition(d, src);
            const double depth = front->DistanceTo(truth[src].pos);
            const bool urgent = depth < 32000.0 || truth[src].function < 0.7 || nodes_[src].stock[JetKg] < f.tank_kg;
            const bool stranded = f.Lift() && !origin.capacity[Rations];
            if (!urgent && f.tanker) continue;
            if (!urgent && !stranded && parked[src] - origin.shelters <= 16) continue;
            std::size_t dst = src;
            double best = -1e18;
            for (const auto j : fields_) {
                if (j == src || !CanUse(j,f,truth) || (!f.Rotary() && truth[j].id == "dombas_heliport") ||
                    !CanFly(d, j, truth) || truth[j].function < 0.8) continue;
                const auto& candidate = Definition(d, j);
                const auto& stock = nodes_[j].stock;
                const double ahead = front->DistanceTo(truth[j].pos);
                const double leg = Dist2d(truth[src].pos, truth[j].pos);
                const bool shelter = parked[j] < candidate.shelters;
                const bool lift_base = stock[Rations] >= 20;
                if (parked[j] >= candidate.stands || !stock[Parts] || stock[JetKg] < f.tank_kg ||
                    (f.NeedsLoad() && !stock[AirLoads]) || ahead < 40000.0 ||
                    (f.Rotary() && leg > 155000.0)) continue;
                if (!urgent && ((f.Lift() && !lift_base) || (!stranded && !shelter) ||
                    (truth[j].id == "javor_airbase" && parked[j] >= candidate.shelters - 12))) continue;
                const double score = ahead - leg * 0.5 + (shelter ? 90000.0 : 0.0) +
                                     (f.Lift() && lift_base ? 150000.0 : 0.0) - 2000.0 * parked[j];
                if (score > best) { best = score; dst = j; }
            }
            if (dst == src || !Ferry(f, dst, Dist2d(truth[src].pos, truth[dst].pos), parked)) continue;
            ++leaving[src];
            ++support_transfers_;
            if (events) events->push_back(f.regiment + " detachment from " + truth[src].id + " to " + truth[dst].id);
        }
        // Separate service tasking. Supply flights physically carry one lot at a time in the aircraft account.
        std::map<std::string, int> assigned;
        for (auto& f : fleet_) {
            if (f.local || !CanUse(f.field,f,truth) || f.interceptor || f.tanker || f.duty != Airframe::Duty::Ready || assigned[f.regiment] >= 2 || !CanFly(d, f.field, truth)) continue;
            if (d.continuous_duty && f.regiment=="fb_regiment") continue; // tasked by reported ground contacts
            const bool lift = f.Lift();
            double need = 0.0;
            std::size_t supported = 0;
            for (std::size_t i = 0; i < nodes_.size(); ++i) {
                if (nodes_[i].def < 0 || d.theatre.objects[i].kind != ObjectKind::Troops || !Open(i, truth) || Definition(d, i).muster_h) continue;
                const double demand = lift ? 1.0 - truth[i].supply : 1.0 - truth[i].function;
                if (demand <= need || (lift && nodes_[i].stock[Rations] + nodes_[i].incoming[Rations] + 20 > Definition(d, i).capacity[Rations])) continue;
                const double leg = Dist2d(truth[f.field].pos, truth[i].pos);
                if (leg > (f.type == "mi8" || f.type == "mi24d" ? 155000.0 : 300000.0)) continue;
                need = demand;
                supported = i;
            }
            if (need < 0.05) continue;
            if (lift) {
                if (nodes_[f.field].stock[Rations] < 20) continue;
                MoveGoods(nodes_[f.field].stock[Rations], f.cargo, 20);
                nodes_[supported].incoming[Rations] += f.cargo;
                f.receiver = supported;
            }
            f.receiver = supported;
            const double distance = Dist2d(truth[f.field].pos, truth[supported].pos);
            const double speed = f.type == "su22m3" ? 225.0 : f.type == "mi8" || f.type == "mi24d" || f.type == "mi2" ? 65.0 : 130.0;
            const double flight_s = 2.0 * distance / speed + 600.0;
            const int burn = static_cast<int>(std::ceil(f.tank_kg * std::min(0.85, flight_s / 8000.0)));
            MoveGoods(f.fuel_kg, book_.used[JetKg], burn);
            f.support_load=f.armed;
            if (f.armed) { ++book_.used[AirLoads]; f.armed = false; }
            f.origin = f.field;
            f.departed_h = hour_;
            f.duty = Airframe::Duty::Support;
            f.until_h = hour_ + flight_s / 3600.0;
            ++assigned[f.regiment];
            ++support_sorties_;
        }
        // The six-hour duty review moves at most one pair. Reserve stands include aircraft already inbound.
        std::size_t destination = 0, source = 0;
        double gain = 0.0;
        for (const auto i : fields_) {
            if (!CanFly(d, i, truth) || Ready(i) < 2) continue;
            const double depth = front->DistanceTo(truth[i].pos);
            const bool withdraw = depth < 32000.0 || truth[i].function < 0.7 || nodes_[i].stock[JetKg] < 5000;
            for (const auto j : fields_) {
                const auto& s = Definition(d, j);
                const double next = front->DistanceTo(truth[j].pos);
                if (j == i || truth[j].id == "dombas_heliport" || !CanFly(d, j, truth) || next < 38000.0 || truth[j].function < 0.75 ||
                    parked[j] + 2 > s.stands || nodes_[j].stock[JetKg] < 6000 || nodes_[j].stock[AirLoads] < 2) continue;
                if (!withdraw && (Ready(i) < 10 || parked[j] >= 8 || next > 105000.0 || depth < next + 30000.0)) continue;
                const double benefit = withdraw ? 500000.0 + next + 120000.0 * s.shelters / s.stands
                                                : depth - next - 10000.0 * parked[j];
                if (benefit > gain) {
                    source = i;
                    destination = j;
                    gain = benefit;
                }
            }
        }
        if (gain <= 0.0) return;
        int moved = 0;
        for (auto& f : fleet_) {
            if (f.local || !CanUse(source,f,truth) || !CanUse(destination,f,truth) || !f.interceptor || f.field != source || f.duty != Airframe::Duty::Ready || f.available_h > hour_) continue;
            if (Ferry(f, destination, Dist2d(truth[source].pos, truth[destination].pos), parked) && ++moved == 2) break;
        }
        if (moved && events) events->push_back(std::to_string(moved) + " fighters redeploy from " + truth[source].id + " to " + truth[destination].id);
    }

    bool Ferry(Airframe& f, std::size_t destination, double distance, std::map<std::size_t, int>& parked) {
        const int burn = f.Rotary() ? 40 + static_cast<int>(std::ceil(distance / 650.0))
                                    : 120 + static_cast<int>(std::ceil(distance / 500.0));
        if (f.fuel_kg < burn) return false;
        MoveGoods(f.fuel_kg, book_.used[JetKg], burn);
        --parked[f.field];
        ++parked[destination];
        f.origin = f.field;
        f.departed_h = hour_;
        f.field = destination;
        f.duty = Airframe::Duty::Ferry;
        f.until_h = hour_ + 0.25 + distance / (f.Rotary() ? 234000.0 : 800000.0);
        f.available_h = hour_ + 12.0;
        ++rebases_;
        return true;
    }

    Freight works_load_{};
    FreightAccount book_;
    std::vector<Depot> nodes_;
    std::vector<std::size_t> from_, to_, fields_;
    std::vector<Airframe> fleet_;
    std::map<std::size_t, Vec3> last_pos_;
    double elapsed_h_ = 0.0;
    int support_sorties_ = 0, support_transfers_ = 0;
    int hour_ = 0, sorties_ = 0, rebases_ = 0, repairs_ = 0, mustered_ = 0;
};

}  // namespace airwar
}  // namespace simcore
