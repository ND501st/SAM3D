// simcore/air_war/state.hpp — the enemy air command's working state: packages and flights, what happened to them, the
// squadrons, the player's side as it really is, politics, and the journal (docs/air_war/04_PLANNING.md,
// 05_EXECUTION.md).
#pragma once

#include <cmath>
#include <cstddef>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "simcore/air_war/data.hpp"
#include "simcore/flights.hpp"
#include "simcore/air_war/fire_unit.hpp"
#include "simcore/air_war/types.hpp"

namespace simcore {
namespace airwar {

struct RoutePoint {
    Vec3 pos;          // theatre ENU [m]; z unused
    double agl_m = 0;  // height above the ground there
    double t_h = 0;    // campaign hour at this point
    std::string tag;   // "entry", "letdown", "checkpoint", "gate", "turn", "ip", "target", "egress", "climb", "exit",
                       // "orbit", "loiter" (docs/air_battle/01_ROUTES.md §6.1)
    double leg_mps = 0;   // the speed on the leg from this point to the next (0: the route's one speed, TimeRoute's old form)
    std::string feature;  // the map feature it is on (route_planner.hpp: "settlement:<id>", "crossing:<id>"...), "" computed
};

// The Pact's planned counter-SAM programme for one believed zone its route crosses (01_ROUTES.md §9; flown by B4): full
// speed to the zone's nearest boundary, down, the jammers on, back on the route at `rejoin`.
struct ZoneEscape {
    std::string threat;        // the intel entry's key
    int first = -1;            // the first route index whose leg is inside the believed ring
    int last = -1;             // the last such index
    double heading_rad = 0.0;  // to the nearest boundary from where it enters, clockwise from North
    double dz_m = 0.0;         // the height change (down)
    bool full_speed = true;
    bool jam = true;
    int rejoin = -1;           // the route point it is back on
};

struct Flight {
    std::string callsign;
    FlightRole role = FlightRole::Strike;
    std::string squadron;
    std::string aircraft;
    int count = 2;
    Profile profile = Profile::Low;
    std::vector<RoutePoint> route;
    int release_index = -1;   // route index where the weapons go
    std::string aim_key;      // the intel entry aimed at
    Vec3 aim_pos;             // where the weapons are aimed (the believed position)
    int officer = -1;         // a staff officer flying in it (the lead aircraft)
    int arms = 0;             // ARMs carried by the flight
    std::string arm_fit; // preferred fit for a brief, also the fallback for old saves
    std::string arm_report,arm_secondary;
    std::vector<std::vector<std::string>> arm_load; // one-based aircraft, zero-based station
    bool arms_returned=false;
    void AssignArms(const AircraftType& type,int year) {
        arm_load.clear();arm_report.clear();arm_secondary.clear();arms_returned=false;
        arm_fit=type.ArmEm(year,callsign);
        arms=arm_fit.empty()?0:type.arms*count;
    }
    const std::string& ArmFit(const AircraftType& type,int year) const {
        return arm_fit.empty()?type.ArmEm(year,callsign):arm_fit;
    }
    // Its weapons and how it puts them on the target (the planner's weaponeering, docs/air_war/10_WEAPONS.md); no
    // weapon: the flight strikes by its type's strike_power (Delivery::Count: no attack profile).
    std::string weapon;
    int weapons = 0;          // on each aircraft
    Delivery delivery = Delivery::Count;
    std::vector<ZoneEscape> escapes;  // the Pact's counter-SAM programme, one per believed zone crossed (route_planner.hpp)
    // What happened (filled by the resolution).
    int lost = 0;
    int damaged = 0;
    // Stable sortie-local slots. The campaign flies one route for the formation.
    // 0 = flying, 1 = damaged, 2 = lost. No fleet serial number is implied.
    std::vector<unsigned char> members;
    std::map<std::string, std::vector<Vec3>> slot_table;
    // Piecewise linear tracks in east/north metres and height above ground.
    // Apply each phase's right/back/height offset in the incoming leg frame.
    Vec3 MemberPoint(std::size_t i, int slot) const {
        const auto& point = route[i];
        Vec3 dir = route.size() < 2 ? Vec3{} : i ? point.pos - route[i-1].pos : route[1].pos - point.pos;
        dir.z = 0.0;
        dir = dir.LengthSquared() > 1.0 ? dir.Normalized() : Vec3{0,1,0};
        if (point.tag=="takeoff" || point.tag=="land") return {point.pos.x,point.pos.y,0.};
        const auto offset = FormationSlot(slot_table, PhaseOfTag(point.tag), slot - 1);
        return {point.pos.x + dir.y * offset.x - dir.x * offset.y,
                point.pos.y - dir.x * offset.x - dir.y * offset.y, std::max(0.0, point.agl_m + offset.z)};
    }
    Vec3 MemberAt(double h, int slot) const {
        if (route.empty()) return {};
        for (std::size_t i = 1; i < route.size(); ++i) {
            if (h > route[i].t_h) continue;
            const double dt = route[i].t_h - route[i-1].t_h;
            const double u = dt > 0.0 ? std::clamp((h - route[i-1].t_h) / dt, 0.0, 1.0) : 0.0;
            const auto a = MemberPoint(i-1, slot);
            return a + (MemberPoint(i, slot) - a) * u;
        }
        return MemberPoint(route.size()-1, slot);
    }
    // Transient samples are rebuilt by campaign replay. Retain them through leg
    // resolution because a loss can be adjudicated earlier than the latest tick.
    std::map<int,std::vector<std::pair<double,Vec3>>> flown;
    std::set<int> withdrawn;
    bool breakOff=false,splitReturn=false,heldOnce=false;
    double dashUntil=-1.;
    Vec3 recoveryGate{};
    bool hasGate=false;
    // Rebuilt from the manifest on deterministic campaign replay. Slots are
    // one-based and never renumbered after casualties or changes of lead.
    struct GroundStores {
        int antiRadar=0,payload=0;
        int salvo=0; // rocket load units actually released by this member
        unsigned spent=0;
        bool approaching=false;
        Vec3 releasePoint{};
        double aimError=0.;
        Vec3 outbound{};
        bool busy=false,canRetry=false,second=false,extending=false;
        bool late=false,spareFuel=false;
        std::uint64_t draw=0;
        double dangerUntil=-1.;
        void AssessRisk(double h,bool immediate,bool caution,bool occupied,bool reserveForRetry) {
            if (immediate || caution) dangerUntil=h+30./3600.;
            busy=occupied || immediate || (second && h<dangerUntil);
            spareFuel=reserveForRetry;
            canRetry=!busy && h>=dangerUntil && reserveForRetry;
        }
        bool CanDrop(const Vec3& at,bool alternate=false) const {
            return payload>0 && approaching && !busy && !extending && at.z>0. &&
                Dist2d(at,releasePoint)<=1500. && (std::abs(at.z-releasePoint.z)<=150. ||
                (alternate && at.z>=std::min(120.,releasePoint.z) && std::abs(at.z-releasePoint.z)<=1800.));
        }
    };
    std::vector<GroundStores> racks;
    int AssignedArms(int slot) const {
        if (!arm_load.empty()) return slot>0 && static_cast<std::size_t>(slot)<arm_load.size() ?
            static_cast<int>(arm_load[slot].size()):0;
        return slot>0 && slot<=count ? arms/count+(slot<=arms%count?1:0) : 0;
    }
    const std::string& Round(int slot,int station,const std::string& fallback) const {
        return arm_load.empty()?fallback:arm_load[slot][station];
    }
    bool Aboard(int slot,int station) const {
        return station>=0 && station<AssignedArms(slot) && station<32 &&
            (racks.empty() || !(racks[slot].spent & (1u<<station)));
    }
    void IssueStores() {
        racks.assign(static_cast<std::size_t>(std::max(0,count))+1,{});
        for (int slot=1;slot<=count;++slot)
            racks[slot]={AssignedArms(slot),std::max(0,weapons)};
    }
    bool OnTask(int slot) const {
        return slot>0 && slot<=count && !aborted && !withdrawn.count(slot) &&
            (members.empty()?slot>lost:members[slot-1]!=2);
    }
    int AvailableArms() const {
        int total=0;
        for (int slot=1;slot<=count;++slot) if (OnTask(slot))
            total+=racks.empty()?AssignedArms(slot):racks[slot].antiRadar;
        return total;
    }
    // Withdrawal cancels tasking, not self-defence. Only the live receiver
    // path may authorize a shot outside the ordinary mission inventory.
    bool DefensiveArm(int slot) const {
        return (role==FlightRole::Hunter || role==FlightRole::Sead || role==FlightRole::Dead) &&
            slot>0 && slot<=count && static_cast<std::size_t>(slot)<racks.size() && racks[slot].antiRadar>0 &&
            (members.empty()?slot>lost:members[slot-1]!=2);
    }
    bool CanSuppress(int slot,bool objective,bool directThreat) const {
        if (racks.empty() || !OnTask(slot) || racks[slot].antiRadar<=0) return false;
        // Retain a shot for the assignment. A self-defence exception cannot
        // silently empty the last rack before the assigned pass.
        if (objective || released || aim_key.empty()) return true;
        return directThreat && racks[slot].antiRadar>1;
    }
    bool SpendArm(int slot,bool defensive=false,int station=-1) {
        if (defensive) {
            if (!DefensiveArm(slot)) return false;
        } else if (racks.empty() || !OnTask(slot) || racks[slot].antiRadar<=0) return false;
        if (station<0) {
            station=0;
            while (station<AssignedArms(slot) && !Aboard(slot,station)) ++station;
        }
        if (!Aboard(slot,station)) return false;
        racks[slot].spent|=1u<<station;
        --racks[slot].antiRadar;
        return true;
    }
    std::string GroundManifest(int slot,const std::string& arm) const {
        if (racks.empty() || slot<=0 || slot>count) return {};
        std::string text;
        if (!arm_load.empty()) {
            for (int i=0;i<AssignedArms(slot);++i)
                text+=(text.empty()?"":" · ")+arm_load[slot][i]+" × "+(Aboard(slot,i)?"1":"0");
        } else if (AssignedArms(slot)) text=(arm.empty()?"ARM":arm)+" × "+std::to_string(racks[slot].antiRadar);
        if (weapons>0) text+=(text.empty()?"":" · ")+(weapon.empty()?"Payload":weapon)+" × "+std::to_string(racks[slot].payload);
        return text;
    }
    Vec3 FlownAt(double h,int slot) const {
        const auto it=flown.find(slot);
        if (it==flown.end() || it->second.empty()) return MemberAt(h,slot);
        const auto& path=it->second;
        const auto b=std::lower_bound(path.begin(),path.end(),h,[](const auto& pt,double t){return pt.first<t;});
        if (b==path.begin()) return b->second;
        if (b==path.end()) return path.back().second;
        const auto& prior=*(b-1);
        return prior.second+(b->second-prior.second)*((h-prior.first)/(b->first-prior.first));
    }
    int ActingLead() const {
        for (int slot=1;slot<=count;++slot)
            if ((members.empty()?slot>lost:members[static_cast<std::size_t>(slot-1)]!=2) && !withdrawn.count(slot))
                return slot;
        return 0;
    }
    Vec3 FormationFix(double h,Vec3 fallback) const {
        const int lead=ActingLead();
        return flown.count(lead)?FlownAt(h,lead):fallback;
    }
    int RecordAircraft(bool destroyed, bool damaged_first = false,int selected=0) {
        if (count <= 0) return 0;
        if (members.empty()) {
            members.resize(static_cast<std::size_t>(count));
            for (int i = 0; i < count; ++i)
                members[static_cast<std::size_t>(i)] = i < lost ? 2 : i < lost + damaged ? 1 : 0;
        }
        for (int pass = 0; pass < (destroyed ? 2 : 1); ++pass) {
            const int wanted = damaged_first ? 1 - pass : pass;
            for (std::size_t i = 0; i < members.size(); ++i) if ((!selected || selected==static_cast<int>(i+1)) && members[i] == wanted) {
                if (wanted == 1) --damaged;
                members[i] = destroyed ? 2 : 1;
                if (!destroyed) ++damaged;
                return static_cast<int>(i) + 1;
            }
        }
        return 0;
    }
    bool aborted = false;
    bool released = false;
    double tanker_kg = 0.0;  // reserved offload per aircraft, spent once by the route fuel model

    bool radar_photo = false;
    bool image_link = false;
    bool oblique_photo = false;  // mission fit selected at planning, retained through weather changes
};

struct Package {
    int id = 0;
    std::string name;
    MissionKind kind = MissionKind::Strike;
    std::string target_key;     // the intel entry it is planned against
    std::string target_object;  // the real object behind it ("" for a ghost)
    std::string target_label;
    Vec3 target_pos;            // believed
    std::string interdiction; // reported objective of an assigned strike
    bool support_run=false; // set by the mapped ground support desk at planning time
    double support_observed_h=-1e9;  // reject older changes to a reported grid
    double tot_h = 0.0;
    DayPart part = DayPart::Day;
    Profile profile = Profile::Low;
    std::string entry;
    std::string exit;
    std::vector<Flight> flights;
    int planner = -1;
    int commander = -1;
    int leader = -1;            // the officer who leads it in the air (-1: none of the staff)
    double expected_losses = 0.0;
    double expected_value = 0.0;
    double utility = 0.0;
    double coordination = 1.0;  // how well the SEAD, jamming and strike are timed together
    double load_factor = 1.0;   // < 1: wrong or partial loads (a rushed plan)
    int refuelled = 0;          // aircraft that need the tankers to reach the target and back (docs/air_war/11_SUPPORT.md)
    bool received_image = false;  // a ground station received imagery before the debrief
    bool interference = false;  // higher authority set the time on target
    std::string tactic;         // TacticKey
    // The route planner's (docs/air_battle/01_ROUTES.md, route.mode 1): the main flights' corridor ("S2 via
    // settlement:kovar"), the variant flown (0 covered, 1 other flank, 2 direct), the gate's crossing as planned (before
    // the punctuality error) and its window (NATO), and a request for corridor suppression there (jsead_1982).
    double exposure_s=0.,longest_s=0.; // staff estimate at routing time
    std::string corridor;
    int variant = 0;
    double gate_h = -1.0;
    double gate_window_s = 0.0;
    bool corridor_suppression = false;
    // Timed into our fighters' corridor its staff believes in (S1, docs/air_battle/08_OUR_FIGHTERS.md section 9): the
    // corridor's id, and whether the belief found the real one (its defences then hold fire for ours at its hours).
    std::string own_corridor;
    bool own_corridor_found = false;
    std::vector<std::string> rationale;
    bool resolved = false;
    bool played = false;        // flown as the player's mission
    std::string found;          // an armed reconnaissance: the column it found on its stretch ("" nothing)

    // Aircraft in it (a cruise missile salvo has none: Missiles()).
    int Aircraft() const {
        int n = 0;
        for (const Flight& f : flights) n += f.role == FlightRole::Missile ? 0 : f.count;
        return n;
    }
    int Missiles() const {
        int n = 0;
        for (const Flight& f : flights) n += f.role == FlightRole::Missile ? f.count : 0;
        return n;
    }
    int Main() const {
        int n = 0;
        for (const Flight& f : flights) {
            if (f.role == FlightRole::Strike || f.role == FlightRole::Dead || f.role == FlightRole::Helicopter) n += f.count;
        }
        return n;
    }
    double FirstH() const {
        double t = 1e18;
        for (const Flight& f : flights) {
            if (!f.route.empty() && f.route.front().t_h < t) t = f.route.front().t_h;
        }
        return t;
    }
    double LastH() const {
        double t = -1e18;
        for (const Flight& f : flights) {
            if (!f.route.empty() && f.route.back().t_h > t) t = f.route.back().t_h;
        }
        return t;
    }
    bool Has(FlightRole r) const {
        for (const Flight& f : flights) {
            if (f.role == r && f.count > 0) return true;
        }
        return false;
    }
    int Count(FlightRole r) const {
        int n = 0;
        for (const Flight& f : flights) {
            if (f.role == r) n += f.count;
        }
        return n;
    }
    // Its suppression (SEAD and hunters), its escorts (close, sweep and CAP), the ARMs it carries, and its first main
    // flight's route (the strikers', DEAD's or helicopters'; else its first flight's), km.
    int Suppression() const { return Count(FlightRole::Sead) + Count(FlightRole::Hunter); }
    int Escorts() const { return Count(FlightRole::Escort) + Count(FlightRole::Sweep) + Count(FlightRole::Cap); }
    int ArmsCarried() const {
        int n = 0;
        for (const Flight& f : flights) n += f.arms;
        return n;
    }
    double MainRouteKm() const {
        const Flight* main = flights.empty() ? nullptr : &flights.front();
        for (const Flight& f : flights) {
            if (f.role == FlightRole::Strike || f.role == FlightRole::Dead || f.role == FlightRole::Helicopter) {
                main = &f;
                break;
            }
        }
        double m = 0.0;
        for (std::size_t i = 0; main != nullptr && i + 1 < main->route.size(); ++i) {
            const Vec3 d = main->route[i + 1].pos - main->route[i].pos;
            m += std::sqrt(d.x * d.x + d.y * d.y);
        }
        return m / 1000.0;
    }
    // The same cycle planned again without the player's battery in the enemy's picture (roadmap 14.6 and 13.6: what the
    // battery's believed threat cost the enemy), for a package that touches the battery, planned while the battery was
    // in the picture (AirCampaign::PlanWithoutBattery). From the truth's side, for the debrief and the reveal only.
    struct WithoutBattery {
        bool known = false;    // planned again without the battery
        bool planned = false;  // ... and a package of the same kind against the same target came out of it
        int aircraft = 0;
        int suppression = 0;
        int jammers = 0;
        int decoys = 0;
        int escorts = 0;
        int arms = 0;
        double route_km = 0.0;
        Profile profile = Profile::Low;
    };
    WithoutBattery without_battery;
};

// What the player's battery's believed threat cost the enemy in its plans, over the campaign (roadmap 13.6, the ledger of
// freedom of action denied; AirCampaign::CostOfBattery): every cycle planned again without the battery in the picture,
// the packages that touch it compared with their counterparts. From the truth's side, for the reveal only.
struct BatteryCost {
    int cycles = 0;            // planning cycles planned again (the battery in the picture)
    int packages = 0;          // packages touching the battery planned in them
    int only_for_it = 0;       // ... that would not have been planned without it
    int only_aircraft = 0;     // their aircraft
    int denied = 0;            // packages that would have come near it without it, and were not planned
    int denied_aircraft = 0;   // their aircraft
    int routed_clear = 0;      // packages that would have passed near it without it, routed clear of it
    // Net, added by it to the packages planned either way (less where it took away); route_km counts the routed clear too.
    int aircraft = 0;
    int suppression = 0;
    int jammers = 0;
    int decoys = 0;
    int escorts = 0;
    int arms = 0;
    double route_km = 0.0;
    int profile_changed = 0;   // flown at another height for it
    std::vector<std::string> notes;  // a line for each package that differs, the latest kept (at most 40)
};

// What a package did and suffered, as it truly happened (from the abstract resolver or from a played mission).
struct LossRecord {
    int flight = -1;
    std::string by;   // the truth object id of the defence that shot it down; our fighter regiment's id when `fighter`; "": unknown
    Vec3 where;
    bool officer = false;  // a staff officer was in it
    bool captured = false; // the crew came down alive in the player's country
    bool fighter = false;  // shot down by our fighters (roadmap B8, air_fight.hpp): `by` is the regiment
    int slot = 0;
    double when_h = -1.0;
    bool own_fire = false; // shot down by its own side's ground air defence coming home (S1): `by` is its belt
    std::string mount{}; // individual weapon, while by stays the theatre unit for intelligence and scoring
    bool abstract_guns=false; // area attrition only, no simulated weapon
};

// An order a played package's flight was given from outside it (roadmap B1, flights.hpp): retasked, diverted, held.
struct RetaskRecord {
    int flight = -1;     // the package's flight
    std::string kind;    // the order (flights.hpp OrderKindId)
    std::string by;      // who gave it (a ground node's id, "instructor", "session")
    double t_s = 0.0;    // when (the session's seconds)
};

// One call our intercept posts logged of a played package's flights (roadmap B9, docs/air_battle/09 section 5.4): as the
// post wrote it, right or wrong, never the truth. The save keeps it so a loaded campaign rebuilds the intercept facts
// without replaying the session.
struct HeardRecord {
    std::string post;        // the intercept post that logged it
    double t_s = 0.0;        // when it was heard (the session's seconds)
    std::string kind;        // the call's kind (air_radio.hpp CallKindId) when it was read, "traffic" when not
    std::string text;        // what the post wrote
    bool understood = false;
    std::string fact;        // the key of the fact made of it in our side's pipeline ("" none)
    // Roadmap S6: what the campaign's pipeline needs to make the same facts on a load (command/air_war_feed.hpp). A save
    // made before S6 has none of them: the hour is then the package's time over target.
    std::string chain_post;  // the post in data/command/intercept.json it is ("" : `post`)
    double h = -1.0;         // the campaign hour it was heard (< 0: not known)
    double written_h = -1.0; // the campaign hour the form was done (< 0: when heard)
    double bearing_deg = 0.0;
    int precedence = 1;
    bool names_battery = false;  // the written square is the battery's
};

struct PackageOutcome {
    int package_id = 0;
    std::vector<LossRecord> losses;
    int damaged = 0;
    // Only surviving damage belongs in the repair queue. A positive slot denotes
    // a campaign aircraft. Played missions retain the damage level from the world.
    struct DamagedRecord {
        int flight = -1;
        bool heavy = false;
        int slot = 0;
    };
    std::vector<DamagedRecord> damaged_list;
    int DamageAircraft(Flight& flight, int fi) {
        const int slot = flight.RecordAircraft(false);
        if (slot) {
            ++damaged;
            damaged_list.push_back({fi, false, slot});
        }
        return slot;
    }
    int LoseAircraft(Flight& flight, int fi, bool damaged_first = false,int member=0) {
        const int slot = flight.RecordAircraft(true, damaged_first,member);
        for (auto it = damaged_list.begin(); slot && it != damaged_list.end(); ++it) {
            if (it->flight == fi && it->slot == slot) {
                damaged_list.erase(it);
                --damaged;
                break;
            }
        }
        return slot;
    }
    std::vector<std::pair<std::string, double>> damage;   // truth object id -> working share removed
    std::vector<std::string> destroyed;                   // truth object ids wrecked by it
    std::vector<std::string> decoys_hit;
    int vehicle_hits=0, vehicle_passes=0;  // separate from theatre-object damage
    bool hit_nothing = false;                             // the aim point was empty (stale or a ghost)
    // Exact component casualties returned by a played raid, including non-radars.
    std::vector<std::string> equipment_disabled;
    std::vector<std::string> equipment_minor, equipment_heavy;
    std::vector<std::string> radars_killed;
    std::vector<std::string> radars_suppressed;           // switched off under ARM attack
    std::vector<std::pair<std::string, double>> emissions;  // truth object id -> seconds it radiated during the raid
    std::vector<std::string> fired;                       // defences seen to launch
    // What the raid's pilots made of our launches (roadmap B3): each is one pilot's first sight of one (the dust and flash,
    // or the smoke trail), where he believed it to be and how far off that may be, never the truth. A launch no pilot saw
    // (night, cloud, behind the beam, a ridge) leaves none, and `fired` does not hold the battery.
    struct LaunchSighting {
        double time_s = 0.0;
        double east_m = 0.0;     // where he believed the launch was (ENU, the scenario's)
        double north_m = 0.0;
        double sigma_m = 0.0;    // his error
        double confidence = 0.0;
        std::string by;          // the aircraft
    };
    std::vector<LaunchSighting> sightings;
    std::vector<std::string> image_reports;  // received in flight, never lost with the film
    std::vector<std::string> recce_seen;                  // objects the reconnaissance photographed (and brought home: 16.1)
    std::vector<std::string> photos_lost_by;              // per recce aircraft shot down with photographs aboard: who shot it
    int missiles_spent = 0;                               // the player's side's missiles, all defences
    std::vector<std::string> missiles_downed;             // the enemy's cruise missiles shot down: by which defence, one each
    std::vector<std::pair<std::string, int>> missiles_by;  // (a played mission) rounds our other defences spent: the neighbours
    int arms_fired = 0;
    struct ArmUse {int flight,slot,station;std::string weapon;};
    std::vector<ArmUse> arm_use;
    // The air battle (roadmap B8, air_fight.hpp): our fighters that met it, one entry per our fighter it shot down (the
    // regiment's id), and the fights it had with them.
    std::vector<std::string> our_fighters_lost;
    int air_fights = 0;
    // The strikers' answer in those fights (bookkeeping for the balance tool, roadmap B14; not saved): strike flights our
    // fighters reached, of them those that drew a jettison (whether they then aborted or not) and those that turned home.
    int fight_attacked_flights = 0;
    int fight_jettison_drawn = 0;
    int fight_aborted = 0;
    bool aborted = false;
    bool delivered = false;
    double collateral = 0.0;
    std::vector<std::string> notes;
    // Each flight that left a played session, where it was last seen (the theatre's frame) and when (roadmap S7: the
    // rest of the raid flies on from there under route.mode 2; empty before, and the rest flew the plan).
    struct FlownRecord {
        int flight = -1;
        Vec3 at;
        double t_h = 0.0;
    };
    std::vector<FlownRecord> flown;
    std::vector<int> released_flights;  // flights that released their weapons (a played mission)
    std::vector<int> aborted_flights;   // flights that broke away before their release point (a played mission)
    // Under fire (roadmap B4, reaction_chain.hpp): flights that threw their stores off before their release point, and
    // the drop tanks and loads that fell (a played mission).
    std::vector<int> jettisoned_flights;
    int tanks_dropped = 0;
    int stores_dropped = 0;
    std::vector<RetaskRecord> retasks;  // orders its flights were given from outside them (a played mission, roadmap B1)
    std::vector<HeardRecord> heard;     // what our intercept posts logged of its calls (a played mission, roadmap B9)
    // Command in the air (roadmap B5, c2.hpp): each message sent about it (its kind, the hour, the net, from and to; lost
    // to jamming; heard by our listeners) and each in-flight report its aircraft made (the place, its sigma, the hour it
    // was seen: every position has an age).
    struct CallRecord {
        std::string kind;
        std::string from;
        std::string to;
        std::string net;
        double t_h = 0.0;
        bool lost = false;
        bool heard = false;
    };
    std::vector<CallRecord> calls;
    struct ReportRecord {
        int flight = -1;
        std::string what;  // "launch", "column"
        double east_m = 0.0;
        double north_m = 0.0;
        double sigma_m = 0.0;
        double observed_h = 0.0;
    };
    std::vector<ReportRecord> reports;
    // Targets of opportunity (roadmap B6, opportunity.hpp): each thing a flight leader acted on or stopped at, as his
    // flight knew it (what he believed it was and where, what he did, where the chain stopped, his passes and his pilots'
    // claims), and beside it what was really there and what the passes did (the truth: the debrief's and the balance's,
    // never the enemy's records, which hold the claims).
    struct OpportunityRecord {
        int flight = -1;
        double t_h = 0.0;
        std::string believed;     // OppTargetName: what he believed it was
        double east_m = 0.0;      // where he believed it (the scenario's ENU, or the theatre's for the abstract level)
        double north_m = 0.0;
        std::string act;          // OppActName
        std::string stopped;      // OppStepName: where the chain stopped ("act": it acted)
        std::string why;
        bool reported_in_flight = false;
        int passes = 0;
        int claimed = 0;          // kills his pilots claim
        std::string object;       // the theatre object his report or claim is taken to be about ("" none: the debrief only)
        std::string truth;        // what was really there ("" nothing; a theatre or scenario id, "mover:<id>", "dummy:<n>")
        int kills = 0;            // what the passes really did
        bool misidentified = false;
    };
    std::vector<OpportunityRecord> opportunities;
    bool truth_applied = false;  // the damage is already in the truth (the abstract resolver); else the campaign applies it
    bool played = false;         // from a played mission (the mission bridge)
    // What the battery reported of it from its records (roadmap 18.1, campaign/report.hpp): our side's journal states
    // these for a played mission, never the truth. Not `reported`: no records kept (the Osa's crew writes no journal),
    // and our side's journal takes the truth.
    bool reported = false;
    int reported_destroyed = 0;  // kills its launchers reported and did not take back
    int reported_missiles = 0;   // launches reported
    int reported_targets = 0;    // the hostile and unidentified targets the post wrote down, by number
    int reported_arms = 0;       // ARM launches its launchers reported (roadmap 18.5)
    // The battery's report of it is due but had not reached the regiment when the package came back: it comes as its own
    // action once the post sends it (AirCampaign::NoteBatteryReport); till then our side counts the neighbours' kills only.
    bool report_due = false;

    void AddEmission(const std::string& id, double s) {
        for (auto& e : emissions) {
            if (e.first == id) {
                e.second += s;
                return;
            }
        }
        emissions.push_back({id, s});
    }
    double last_target_impact_h = -1.0;  // keep pilot claims at or after the strike
    void AddDamage(const std::string& id, double d) {
        for (auto& e : damage) {
            if (e.first == id) {
                e.second += d;
                return;
            }
        }
        damage.push_back({id, d});
    }
    int Lost() const { return static_cast<int>(losses.size()); }
};

struct SquadronState {
    std::string id;
    std::string aircraft;
    int total = 0;
    int lost = 0;
    std::vector<double> damaged_until;  // campaign hour each damaged aircraft returns
    double sorties_left = 0.0;          // this cycle
    // Combat sorties its pilots flew and came back from (roadmap S5, 10_FACTIONS.md §8.3: a pilot's experience is his
    // sorties survived; hot_phase.hpp HotPilotOf reads them per pilot). Rebuilt by the replay; read only under
    // hot_phase.mode 2.
    int combat_sorties = 0;

    int Damaged(double now_h) const {
        int n = 0;
        for (double t : damaged_until) {
            if (t > now_h) ++n;
        }
        return n;
    }
    int Serviceable(double now_h, double serviceability) const {
        const int whole = total - lost - Damaged(now_h);
        return whole <= 0 ? 0 : static_cast<int>(whole * serviceability + 0.5);
    }
};

// The player's side as it really is.
// Fictional game access classes. Rotary traffic uses pads independent of the strip.
enum class RunwayClass { Light, Standard, Rotary };
inline RunwayClass RunwayFor(const std::string& type) {
    if (type == "mig21mf" || type == "mig21bis") return RunwayClass::Light;
    if (type == "mi8" || type == "mi24" || type == "mi24d" || type == "mi2" || type == "helicopters") return RunwayClass::Rotary;
    return RunwayClass::Standard;
}
inline bool Accepts(double condition, bool overrun, RunwayClass aircraft) {
    if (overrun) return false;
    return aircraft == RunwayClass::Rotary || condition >= (aircraft == RunwayClass::Light ? .5 : 1.);
}
inline double RunwayHours(double condition) {
    return std::max(4., std::min(48., 48.*(1.-condition)));
}

struct ObjectState {
    std::string id;
    Vec3 pos;
    double function = 1.0;
    int missiles = -1;
    double last_moved_h = 0.0;
    double wrecked_h = -1.0;  // when it was wrecked (function 0)
    // Logistics (docs/air_war/14_LOGISTICS.md, logistics.hpp). Troops: their stocks (1 full). A supply line's column:
    // where it is on its round (0 loading at the depot, 1 on its way, 2 unloading, 3 coming back, -1 destroyed), how
    // far along the line, and how long it has waited.
    double supply = 1.0;
    int leg = 0;
    double along_m = 0.0;
    double wait_h = 0.0;
    // Behind the enemy's line of contact: the enemy holds it (track F, F3.7; only with the ground war on). Out of the air
    // war's targets and ours: no function, no repair, until our side takes it back.
    bool overrun = false;
    // On a move on orders (track F, F4.2; unit_moves.hpp): 1 packing, or setting up and checking at its new place (off the
    // air, still there); 2 on the road (off the air, at no place: `pos` is the place it left until it arrives). 0 otherwise.
    int march = 0;
    // Cached only for the occupied point. Moving cannot take the works along.
    Vec3 works_at;
    double cover = 0., screen = 0.;
    FireUnit equipment;
    SiteRepair site_work{};
    double assessed_function=1.;
    double travelling_until_h=0.; // continuous local road movement
    bool InWorks() const { return march==0 && (cover>0. || screen>0.) && (pos-works_at).HorizontalLength()<=15.; }
    double SeenShare() const { return InWorks() ? 1.-screen : 1.; }
    double LossShare() const { return InWorks() ? 1.-cover : 1.; }
};

// Sim-only border sites keep the previous twelve-round budget. Role counts
// are game complements. They have no depot or combat service outside the map.
inline ObjectState BorderStation(const AirWarData::OuterSite& station,bool nato) {
    ObjectState site;
    site.id=station.id;site.pos=station.pos;site.missiles=station.battery?12:-1;
    if (station.field) return site;
    command::OobUnit manifest;
    if (!station.battery) {
        manifest.equipment={{nato?"tps43":"p18",1},{"diesel_generator",1}};
        site.equipment.Muster(manifest,site.id,"outer_watch",-1);
    } else if (nato) {
        manifest.equipment={{"hawk_search",1},{"hawk_director",1},{"hawk_launcher",4},{"diesel_generator",1}};
        site.equipment.Muster(manifest,site.id,"ihawk",site.missiles);
    } else site.equipment.Scenario(site.id,"kub",site.missiles,1);
    return site;
}

// How the player's battery behaves between and during fights: the commander's choices the enemy reacts to.
// What the enemy's support squadrons keep up (docs/air_war/11_SUPPORT.md).
struct SupportLevel {
    double awacs = 0.0;             // share of the day an AWACS is on station
    double elint = 0.0;             // share of the day a stand-off ELINT aircraft is
    double tanker_receivers = 0.0;  // aircraft the tankers can refuel a day
    bool has_elint_aircraft = false;
    bool has_tankers = false;
    int sorties = 0;                // support sorties a day
};

struct BatteryPosture {
    double emission = 0.3;           // share of each hour its radars radiate when not fighting (0: strict EMCON)
    double emcon_discipline = 0.5;   // switching off when ARMs come, brief bursts: 0..1
    double radio_discipline = 0.5;   // little voice traffic: 0..1
    bool dummy_traffic = false;      // empty messages on the net (em/deception.hpp)
    int dummies = 2;                 // dummy positions
    std::string decoy_mode = "when_radar_off";  // their decoy emitters: always, with_radar, when_radar_off, "" none
    bool nets = true;
    bool emplacement = true;
    // Recorded with each advance for deterministic reconstruction and pre-works saves.
    bool field_program = false;
    int field_order = 0;  // 0 on the road, 1 inspect only, 2..5 the authorised design
    bool field_labour = false;
    bool field_supply = false;
    int field_used = 0;
    double relocate_every_h = 0.0;   // 0: stays where it is
    bool fight_silent = false;       // the battery's radars stay silent; fights by the TV on the PU-12's designations
};

struct PoliticsState {
    double support = 0.7;
    double pressure = 0.3;
    std::vector<ObjectKind> banned;
    double city_radius_m = 0.0;
    double max_depth_m = 0.0;  // 0: no limit
    double paused_until_h = -1e18;
    double sortie_factor = 1.0;
    int min_profile = 0;  // 0 any, 1 medium or higher (loss avoidance ordered from above)
    std::set<std::string> fired_events;
    double losses_today = 0.0;
    double losses_total = 0.0;
    double damage_today = 0.0;
    int pows = 0;

    bool Banned(ObjectKind k) const {
        for (ObjectKind b : banned) {
            if (b == k) return true;
        }
        return false;
    }
};

// The journal: the enemy's mind (hidden from the player until the debrief) and what the player's side learns.
struct JournalEntry {
    double h = 0.0;
    std::string kind;   // "plan", "decision", "result", "intel", "career", "politics", "own_intel", "player_mission"
    std::string who;    // an officer's title, "intelligence", "politics" ...
    std::string text;
    bool visible = false;  // the player's side knows this (an intelligence summary, a POW's interrogation)
};

}  // namespace airwar
}  // namespace simcore
