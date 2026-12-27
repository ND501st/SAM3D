// Offline diagnostics only. Never consulted by an officer or the player's instruments.
#pragma once
#include "simcore/review_awareness.hpp"

namespace simcore {
namespace review {

class Recorder final : public Awareness {
    using Plane = airwar::Airframe;
    using Duty = Plane::Duty;
    using Loss = Plane::Loss;
    struct Site {
        double condition = -1.0;
        double sample_h = -1.;
        std::vector<airwar::FireEquipment> roster;
        int leg = -2, march = -1;
        std::string reason;
        bool held = false, active = false;
        airwar::Freight stock{};
    };
    struct AircraftRecord {
        int duty = -1;
        std::size_t field = 0;
        bool lost = false;
    };
    bool continuous_ = false,bis_l_ = false;
    bool live_line_ = false;
    double next_line_h_ = -1.;
    std::map<int, std::string> line_phase_;
    struct LiveOrder {
        Vec3 goal{};
        double last=-1.;
        std::string reason;
        std::size_t leg=0;
        bool Changed(double h,const Vec3& point,const std::string& text,std::size_t index) {
            if (last>=0. && leg==index && text==reason &&
                (h-last<1./3600. || (goal-point).Length()<100.)) return false;
            last=h;goal=point;reason=text;leg=index;
            return true;
        }
    };
    std::map<std::string,LiveOrder> live_orders_;
    struct Scene {
        std::size_t calls = 0, heard = 0, enemy = 0;
        std::uint64_t fx_cursor = 0;
        std::map<int, std::string> speakers;
        std::map<std::string, int> links;
        std::map<std::pair<int, int>, double> pulses;
        std::size_t logs = 0, events = 0, radio = 0, shots = 0, kills = 0;
        std::map<std::string, int> launches;
        std::map<int, std::string> targets;
        std::map<int, DamageLevel> severity;
        double next = -1.0, event_t = -1.0;
        std::set<std::string> active, down;
        std::map<std::string, std::pair<int, std::string>> inflight;
    };
    std::ofstream out_;
    std::map<std::string,std::string> armLedger_;
    bool begun_ = false;
    std::string mode_;
    std::map<std::string, std::string> last_;
    std::map<std::string, Vec3> pos_;
    std::map<std::string, Scene> scenes_;
    std::set<std::string> defined_;
    std::vector<Site> sites_;
    std::vector<AircraftRecord> wings_;
    std::vector<std::string> names_;
    std::map<std::string, std::string> site_labels_;
    std::vector<Vec3> places_;
    std::map<std::string, std::string> manoeuvres_;
    std::size_t journal_ = 0, plans_ = 0;
    double end_ = 0.0, next_h_ = -1.0, flushed_ = -1.0;
    GeoPoint origin_{};
    std::string line_;
    std::size_t calls_ = 0, desk_ = 0;
    std::map<std::string, std::string> systems_, cause_, attacker_, shot_;
    std::map<std::string,std::string> air_killer_;
    using Endpoint = std::pair<std::string, const Vec3*>;
    static std::string End(const Endpoint& e) {
        return "[" + Quote(e.first) + "," + (e.second ? XYZ(*e.second) : "null,null,null") + "]";
    }
    void Signal(double h, const std::string& layer, const std::string& id, const std::string& other,
                const std::string& title, const std::string& detail, Endpoint source, Endpoint destination,
                Endpoint listener = {}, double seconds = 4.0) {
        const Vec3* at = source.second ? source.second : destination.second ? destination.second : listener.second;
        Row("\"e\"," + Ms(h) + "," + Quote(layer) + "," + Quote(id) + "," + Quote(title) + "," + Quote(detail) + "," +
            Quote(other) + "," + (at ? XYZ(*at) : "null,null,null") + ",\"\",[" + End(source) + "," + End(destination) +
            "," + End(listener) + "," + N(seconds * 1000) + "]");
    }
    void Traffic(const War& game, double h) {
        const auto& control = game.C2();
        const auto& posts = control.Posts();
        for (const auto& p : posts) {
            const auto id = "post/" + p.id;
            Name(id, "command", "enemy", p.id, p.kind);
            if (!p.alive && last_.count(id) && !down_.count(id)) {
                Event(h, "kills", id, "Command post lost · " + p.id, "Counter-command strike", {}, &p.at, "asset");
                down_.insert(id);
            }
            State(h, id, p.at, p.alive ? "Operating" : "Destroyed", p.alive ? 1.0 : 0.0, p.kind);
        }
        for (; calls_ < control.Log().size(); ++calls_) {
            const auto& m = control.Log()[calls_];
            const auto post = [&](const std::string& key) -> const Vec3* {
                for (const auto& p : posts) if (p.id == key) return &p.at;
                return nullptr;
            };
            const Vec3* from = m.source_known ? &m.source_at : post(m.from);
            const Vec3* to = post(m.to);
            if (!to && m.post >= 0 && static_cast<std::size_t>(m.post) < posts.size()) to = &posts[static_cast<std::size_t>(m.post)].at;
            const std::string group = m.package_id >= 0 ? Raid(m.package_id) : "";
            const auto id = post(m.from) ? "post/" + m.from : group;
            const auto dest = post(m.to) ? "post/" + m.to : group;
            const std::string kind = airwar::C2KindName(m.kind);
            const std::string route = m.from + " → " + m.to;
            const std::string info = m.net + " · " + m.language + " · " + kind + " · call " + N(m.id) + "\n" +
                (m.text.empty() ? m.what + " " + m.mission : m.text);
            const Endpoint src{m.from, from}, dst{m.to, to};
            Signal(m.sent_h, "radio", id, dest, route, info, src, dst, {}, m.length_s);
            if (m.heard) Signal(m.sent_h, "intercepts", id, dest, "Intercept · " + route,
                "Our listening service near the battery · " + std::string(airwar::C2CallKind(m.kind)) +
                "\nOriginal traffic · " + info, src, dst, {"Battery area (approx.)", &m.listen_area}, m.length_s);
            if (m.tries > 1 || m.lost) {
                const std::string jammer = m.jammer.empty() ? "Unidentified source" : m.jammer;
                Signal(m.arrive_h, "jamming", id, dest, jammer + " → " + m.to,
                    (m.lost ? "Message lost" : "Retried") + std::string(" · ") + N(m.tries) + " attempts\n" + route + "\n" + info,
                    {jammer, m.jammer.empty() ? nullptr : &m.jammer_at}, dst);
            }
        }
    }
    std::set<std::string> down_;
    void Row(const std::string& v) override { if (!closed_) out_ << '[' << v << "]\n"; }
    void Header(const std::string& enemy, unsigned seed, double offset, const GeoPoint& origin, double h) {
        if (begun_) return;
        begun_ = true;
        start_h_ = h;
        origin_ = origin;
        Row("\"m\",1," + Quote(enemy) + "," + std::to_string(seed) + "," + Ms(offset) + "," + Quote(mode_) + "," + Ms(h));
    }
    void Name(const std::string& id, const std::string& layer, const char* side, const std::string& label,
              const std::string& type, const std::string& parent = {}, const std::string& system = {},
              double radius_m = 0.0, const EngagementTuning* tuning = nullptr) {
        if (!defined_.insert(id).second) return;
        // Static map references only. The presence of a range is not evidence of a detection.
        std::string ranges;
        if (tuning && tuning->zone_max_range_m > 0.0) {
            ranges = "," + Quote(tuning->system_id) + "," + N(tuning->zone_max_range_m) + ",[";
            for (const auto& point : tuning->search_detection_m) {
                if (ranges.back() != '[') ranges += ',';
                ranges += "[" + N(point.first) + "," + N(point.second) + "]";
            }
            ranges += "]";
        } else if (!system.empty()) {
            ranges = "," + Quote(system) + "," + N(radius_m);
            const auto radar=airwar::WarningRadar::Type(system);
            if (radar.period) {
                ranges+=",[";
                for (double z:{25.,100.,500.,1000.,3000.,5000.,10000.,12000.,20000.}) {
                    if (ranges.back()!='[') ranges+=',';
                    ranges+="["+N(z)+","+N(radar.Reach(z,3.))+"]";
                }
                ranges+="]";
            }
        }
        Row("\"n\"," + Quote(id) + "," + Quote(layer) + "," + Quote(side) + "," +
            Quote(label) + "," + Quote(type) + "," + Quote(parent) + ranges);
    }
    void State(double h, const std::string& id, const Vec3& p, const std::string& status, double health,
               const std::string& detail = {}, const std::string& host = {}, int interpolate = 0) {
        const bool precise = id.rfind("tail/",0)==0 || id.find("/member/") != std::string::npos || id.find("/a/") != std::string::npos;
        const auto position = precise ? std::to_string(p.x) + "," + std::to_string(p.y) + "," + std::to_string(p.z) : XYZ(p);
        const auto value = position + "," + Quote(status) + "," + N(health * 1000.0) + "," + Quote(detail) + "," +
                           Quote(host) + "," + std::to_string(interpolate);
        pos_[id] = p;
        if (last_[id] == value && id.find("/member/") == std::string::npos) return;
        last_[id] = value;
        Row("\"s\"," + Ms(h) + "," + Quote(id) + "," + value);
    }
    void Event(double h, const std::string& layer, const std::string& id, const std::string& title,
               const std::string& detail = {}, const std::string& other = {}, const Vec3* at = nullptr,
               const std::string& cause = {}, const std::string& path = {}) {
        const auto it = pos_.find(id);
        if (!at && it != pos_.end()) at = &it->second;
        Row("\"e\"," + Ms(h) + "," + Quote(layer) + "," + Quote(id) + "," + Quote(title) + "," + Quote(detail) + "," +
            Quote(other) + "," + (at ? XYZ(*at) : "null,null,null") + "," + Quote(cause) +
            (path.empty() ? "" : ",null,[" + path + "]"));
    }
    void Mark(double h) {
        end_ = std::max(h, end_);
        if (h >= flushed_ + 1.0 / 60.0) {
            Row("\"t\"," + Ms(h));
            out_.flush();
            flushed_ = h;
        }
    }
    static std::string Cargo(const airwar::Freight& load) {
        std::string s;
        for (int j = 0; j < airwar::GoodsCount; ++j) if (load[j]) {
            if (!s.empty()) s += "  ·  ";
            s += std::to_string(load[j]) + " " + airwar::GoodsNames[j];
        }
        return s;
    }
    void Objects(const War& game, double h) {
        const auto& th = game.Data().theatre;
        const auto& supply = game.Supply();
        const auto& rear = supply.Rear();
        if (sites_.empty()) for (const auto& station:game.Data().OuterSites()) {
            const auto kind=station.field?airwar::ObjectKind::Airfield:
                station.battery?airwar::ObjectKind::SamSite:airwar::ObjectKind::EwRadar;
            Name(station.id,Layer(kind),"enemy",station.name,airwar::ObjectKindName(kind),{},
                station.field?"":station.name,station.radius);
            State(h,station.id,station.pos,"Operating",1.,station.field?"Campaign air station":
                station.battery?"Area air defence":"Early warning");
            if (!station.field) {
                const auto post=airwar::BorderStation(station,game.Data().faction.id=="nato");
                engagement_[station.id]=station.battery?station.radius:0.;
                for (const auto& part:post.equipment.parts) Equipment(post,part,h,nullptr,true);
            }
        }
        sites_.resize(th.objects.size());
        names_.resize(sites_.size());
        places_.resize(sites_.size());
        for (std::size_t i = 0; i < sites_.size(); ++i) {
            const auto& ob = th.objects[i];
            const auto& st = game.Truth()[i];
            const auto& id = ob.id;
            names_[i] = id;
            site_labels_[id] = ob.name;
            systems_[id] = ob.defence.system;
            engagement_[id]=ob.defence.radius_m;
            places_[i] = st.pos;
            auto& old = sites_[i];
            const bool known = old.condition >= 0.0;
            const auto* node = rear.On() ? &rear.Node(i) : nullptr;
            const bool active = !node || node->active;
            const auto* store = node && node->def >= 0 ? &th.stores[static_cast<std::size_t>(node->def)] : nullptr;
            const bool column = ob.supply_line >= 0;
            const auto li = static_cast<std::size_t>(std::max(0, ob.supply_line));
            const auto* line = column ? &th.supply_lines[li] : nullptr;
            const std::string layer = Layer(ob.kind);
            const std::string type = line && line->net == "river" ? "ship" : airwar::ObjectKindName(ob.kind);
            if (ob.defence.present && !ob.decoy)
                Name(id, layer, "own", ob.name, type, {}, ob.defence.system, ob.defence.radius_m);
            else
                Name(id, layer, "own", ob.name, type, line ? line->from : "", ob.regiment_radar);
            std::string info = "Protection " + Pct(ob.hardness);
            if (const auto* duty=game.CurrentDuty(id)) info+="\nBattery duty · "+duty->title+"\n"+duty->detail;
            std::string status = "Operating";
            if (line) {
                info = line->from + " → " + line->to + "\n" + line->net + " · " + std::to_string(line->vehicles) + " vehicles / wagons";
                status = st.leg == 1 ? "Outbound" : st.leg == 2 ? "Unloading" : st.leg == 3 ? "Returning" : "Loading";
                const auto& path = supply.Path(li);
                if (path.cut) status = "Route cut";
                if (known && st.leg != old.leg && st.leg >= 0)
                    Event(h, "freight", id, status, info + "\n" + (node ? Cargo(st.leg == 2 ? old.stock : node->stock) : line->carries),
                          st.leg == 2 ? line->to : line->from, &st.pos);
                if (!known || old.held != path.cut)
                    if (known || path.cut) Event(h, "freight", id, path.cut ? "Route interrupted" : "Route reopened", info, line->to, &st.pos);
                old.held = path.cut;
                if (!known || old.leg != st.leg || path.cut || (path.checked && old.sample_h<h)) {
                    std::string route;
                    for (const auto& p : path.pts) {
                        if (!route.empty()) route += ',';
                        route += N(p.x) + "," + N(p.y);
                    }
                    if (paths_[line->id] != route) {
                        paths_[line->id] = route;
                        Row("\"r\"," + Ms(h) + "," + Quote(line->id) + ",[" + route + "]");
                    }
                }
                if (node && old.reason != node->hold) {
                    if (known) Event(h, "freight", id, node->hold.empty() ? "Hold lifted" : "Transport held",
                                     ob.name + "\n" + node->hold, line->from, &st.pos);
                    old.reason = node->hold;
                }
                if (node && !node->hold.empty()) info += "\nHeld · " + node->hold;
                info += "\nRoute " + line->id;
            }
            if (store && store->stands) info += "\n" + std::to_string(store->stands) + " stands · " + std::to_string(store->shelters) + " protected";
            if (node && (store || line)) {
                const auto cargo = Cargo(node->stock);
                if (!cargo.empty()) info += "\n" + cargo;
                const auto incoming = Cargo(node->incoming);
                if (!incoming.empty()) info += "\nInbound · " + incoming;
                if (known && !line && old.active != active) Event(h, "depots", id, active ? "Site established" : "Site closed", info);
                old.stock = node->stock;
            }
            if (rear.LimitedSpares()) {
                const auto bin=rear.BatteryStores().find(i);
                if (bin!=rear.BatteryStores().end()) {
                    info+="\nAir defence reserve · remaining / initial";
                    for (const auto& row:bin->second) {
                        const auto& item=row.second;
                        const auto label=row.first=="lots"?std::string("Repair lots"):
                            row.first.rfind("unit_",0)==0?"Whole "+row.first.substr(5):row.first+" modules";
                        info+="\n"+label+" "+std::to_string(item.left)+"/"+std::to_string(item.opening);
                        if (item.issued) info+=" · issued "+std::to_string(item.issued);
                        if (item.lost) info+=" · lost in store "+std::to_string(item.lost);
                    }
                }
                if (airwar::IsAirDefence(ob.kind) || ob.kind==airwar::ObjectKind::EwRadar) {
                    std::set<std::string> shortages;
                    const auto checkReserve=[&](const airwar::SiteRepair& work,const std::string& model,const std::string& key) {
                        if (!work.Waiting()) return;
                        for (const auto& job:game.Rebuilding().Teams())
                            if (job.site==static_cast<int>(i) && job.battery.Covers(key,work.grade)) return;
                        if (rear.Remaining("lots")<work.Lots()+airwar::BatteryLoad::FieldKits(st.equipment))
                            shortages.insert("repair lots");
                        if (airwar::BatteryModule(model) && !rear.Remaining(model)) shortages.insert(model+" module");
                    };
                    checkReserve(st.site_work,"",id);
                    for (const auto& part:st.equipment.parts) if (part.disabled && !part.vacant)
                        checkReserve(part.repair,part.model,part.id);
                    for (const auto& item:shortages) info+="\nInsufficient national reserve · "+item;
                }
            }
            if (st.missiles >= 0) info += "\nLauncher stock " + std::to_string(st.missiles);
            if (layer == "army" || layer == "defence") info += "\nSupply " + Pct(st.supply);
            info+=RepairInfo(st.site_work,h);
            if (st.function<1.) {
                for (const auto& job:game.Rebuilding().Teams()) if (job.site==static_cast<int>(i) && job.cargo>0)
                    info+="\nRepair shipment · "+std::to_string(job.cargo)+(job.goods==airwar::Parts?" parts":" stores")+
                        " from "+th.objects[static_cast<std::size_t>(job.materials)].name;
            }
            if (ob.player && game.Marching()) status="On the road";
            if (st.march) status = st.march == 2 ? "On the road" : "Changing position";
            if (!active) status = node && node->requested ? "Under construction" : "Dormant";
            if (st.function < 0.999 && !column && active) status = "Damaged";
            if (st.function <= 0.0) status = "Destroyed";
            if (st.overrun) status = "Overrun";
            if (known && old.condition > 0.0 && st.function <= 0.0)
                Event(h, "kills", id, status + " · " + ob.name,
                      (st.overrun ? "Captured by advancing forces" : cause_.count(id) ? "Strike evidence" + cause_[id] : "Source unresolved") + "\n" + info,
                      st.overrun ? "" : attacker_[id], &st.pos, st.overrun ? "overrun" : "asset");
            else if (known && old.condition <= 0.0 && st.function > 0.0)
                Event(h, "repairs", id, "Restored · " + ob.name, Pct(st.function) + " operational", {}, &st.pos);
            else if (known && st.function + 0.0001 < old.condition)
                Event(h, "condition", id, "Function reduced · " + ob.name, Pct(old.condition) + " → " + Pct(st.function), {}, &st.pos);
            else if (known && old.condition < 0.999 && st.function >= 0.999)
                Event(h, "repairs", id, "Repairs complete", ob.name, {}, &st.pos);
            if (known && st.march != old.march) Event(h, layer, id, status, ob.name, {}, &st.pos);
            const auto* trip=game.RoadTrip(i,h);
            // Campaign frames may be an hour apart. Fill only elapsed road
            // segments, using the previous roster until a new state is known.
            if (trip && old.sample_h>=0. && trip->arrive_h>old.sample_h && trip->depart_h<h) {
                const double start=std::max(old.sample_h,trip->depart_h);
                const double end=std::min(h,trip->arrive_h);
                const auto point=[&](double when) {
                    double angle=0.;
                    State(when,id,trip->AtHour(when,angle),"On the road",old.condition,"Road march",{},true);
                    for (const auto& part:old.roster) Equipment(st,part,when,trip);
                };
                if (start<end) {
                    for (double when=start;when<end-1.e-8;when+=10./3600.) point(when);
                    if (end==trip->arrive_h) point(end);
                }
            }
            old.sample_h=h;
            if (!st.equipment.Segmented()) old.roster=st.equipment.parts;
            const bool moving=trip && h<trip->arrive_h;
            double heading=0.;
            State(h,id,moving?trip->AtHour(h,heading):st.pos,status,st.function,info,{},moving);
            for (const auto& part : st.equipment.parts) Equipment(st,part,h,moving?trip:nullptr);
            old.condition = st.function;
            old.active = active;
            old.leg = st.leg;
            old.march = st.march;
        }
    }

    static std::string RepairInfo(const airwar::SiteRepair& repair,double h) {
        using G=airwar::RepairGrade;
        if (repair.grade==G::None) return {};
        if (repair.grade==G::Heavy) return "\nHeavy damage · beyond repair";
        const std::string label=repair.grade==G::Minor?"\nMinor damage":"\nModerate damage";
        if (repair.Waiting()) return label+" · awaiting repair delivery";
        return label+" · supplies received · "+std::to_string(static_cast<int>(std::ceil(std::max(0.,repair.due_h-h))))+" h left";
    }
    void Equipment(const airwar::ObjectState& st, const airwar::FireEquipment& part, double h,const airwar::UnitMove* trip=nullptr,bool enemy=false) {
        if (part.vacant) return;
        const auto profile=airwar::WarningRadar::Type(part.model);
        Name(part.id, "equipment", enemy?"enemy":"own", part.model + " " + part.id.substr(part.id.rfind('/') + 1), part.model, st.id,
             profile.period?part.model:"",profile.period && part.role!="search" && !profile.height?engagement_[st.id]:0.);
        const char* state = st.overrun ? "Overrun" : part.disabled ? "Disabled" : st.function <= 0.0 ? "Site inactive" :
                            trip || st.march ? "Redeploying" : part.capacity && !part.loaded ? "Empty" : "In position";
        if (part.reserve && !part.disabled && !st.overrun) state="Local reserve";
        std::string info = part.role+RepairInfo(part.repair,h);
        if (part.id.rfind(st.id+"/",0)!=0) info+="\nAttached from "+part.id.substr(0,part.id.find('/'));
        const auto& eq=st.equipment;
        if (!part.disabled && !part.reserve && !st.overrun && !trip && !st.march && eq.Detailed()) {
            if (!eq.generator_fed && (part.role=="power" || profile.period)) state="No diesel";
            else if (profile.period && !eq.Powered()) state="No power";
            else if (profile.height && !eq.CanSearch()) state="No search cue";
            else if (part.role=="gun" && eq.LocalGuns()) state="Local sights";
            else if (part.capacity && !eq.CanFire()) state=eq.Powered()?"No fire control":"No power";
            if ((part.role=="gun" || part.role=="telar") && !eq.Linked()) info+="\nCommand link down · local control";
            if (part.capacity && !eq.Supplied("reload")) info+="\nReload blocked · transloaders offline";
            if (part.role=="power") info+="\nGenerators online "+N(eq.Count("power",true))+"/"+N(eq.Count("power"));
            if (part.role=="search" && eq.RadarCompany() && !eq.CanMeasureHeight()) info+="\nHeight unavailable";
            if (part.role=="search" && !eq.RadarCompany() && !eq.CanFire()) info+="\nSurveillance only";
            if (!eq.CanMove()) info+="\nTransport unavailable";
            else if (eq.MarchFactor()>1.) info+="\nReduced mobility";
        }
        if (profile.period) info+="\n"+std::string(profile.height?"Cued height finder":part.role=="guidance"?"Fire control":part.model=="tps43"?"3D search":part.role=="search"?"2D search":"Search and track")+" · "+
            N(profile.period)+" s cycle · "+N(profile.mast)+" m antenna";
        if (profile.period && eq.watch.mode!=airwar::WatchOrder::Routine)
            info+="\n"+std::string(eq.watch.Label())+" · received "+N(eq.watch.issued_h)+" h";
        if (part.role=="gun" || (part.role=="section" && part.model=="aaa")) info+="\nBursts fired "+N(part.fired);
        if (part.capacity) info += "\nReady " + N(part.loaded) + "/" + N(part.capacity) + " · fired " + N(part.fired);
        Vec3 at=st.pos;
        if (part.role!="section") {
            const auto& parts=st.equipment.parts;
            const auto it=std::find_if(parts.begin(),parts.end(),[&](const auto& x){return x.id==part.id;});
            const auto index=static_cast<std::size_t>(it-parts.begin());
            at=st.equipment.Place(st.pos,index,trip,h);
            info+="\nFormation position · estimated";
            if (part.disabled) at=disabled_at_.emplace(part.id,at).first->second;
            else disabled_at_.erase(part.id);
        }
        State(h,part.id,at,state,part.disabled?0.:1.,info,st.id,trip && !part.disabled);
    }
    std::map<std::string,double> engagement_;
    std::map<std::string,Vec3> disabled_at_;
    // Hold corners until the next observation confirms travel. A strike
    // closes only the part actually driven. No future orders in a recording.
    struct Driven {
        struct Corner {Vec3 at;double hour;};
        std::vector<Corner> turns;
        std::string status;
        std::string info;
        double health=0.;
    };
    std::map<std::string,Driven> driven_;
    double vehicle_hour_=-1.;
    std::map<std::string,groundwar::HullState> vehicle_state_;
    void Vehicle(const groundwar::GroundWar& g,const groundwar::Hull& v,const std::string& parent,double h) {
        using H=groundwar::HullState;
        const auto prior=vehicle_state_.find(v.id);
        const bool first=prior==vehicle_state_.end();
        if (!first && prior->second==H::Lost) return;
        if (first) Name(v.id,"vehicles",v.enemy?"enemy":"own",v.type+" · "+v.id.substr(v.id.rfind('/')+1)+" · "+v.owner,v.type,parent);
        const bool changed=first || prior->second!=v.state;
        const auto time=changed && !first?std::max(start_h_,v.changed):h;
        auto info=v.owner+" · "+v.type+"\nFuel "+N(v.fuel)+"% · Ammunition "+N(v.ammo)+"%"+(v.cause.empty()?"":"\n"+v.cause);
        const double hp=(v.state==H::Lost || v.abandoned)?0.:v.state==H::Ready?1.:v.state==H::Damaged?.65:.25;
        // A 2 denotes an outgoing ground leg, including its last interval
        // before a halt or a hit. Legacy motion requires two moving samples.
        if (g.TerrainMovement()) {
            const auto old=driven_.find(v.id);
            if (old!=driven_.end()) {
                for (const auto& turn:old->second.turns) {
                    if (turn.hour>=time) break;
                    State(turn.hour,v.id,turn.at,old->second.status,
                          old->second.health,old->second.info,parent,2);
                }
                driven_.erase(old);
            }
            if (v.Operational()) {
                if (v.isolated_h) info+="\nCut off · "+N(v.isolated_h)+" h without service";
                else if (v.blocked) info+=g.FieldCycle()?"\nRoute blocked":"\nCrossing blocked";
                if (v.joining) info+="\nReplacement en route";
                if (v.moving && v.road_m>0.) info+=std::string("\n")+(v.bridge?"Bridge crossing":"Road march");
                if (!v.moving && v.shelter==groundwar::Shelter::Town) info+="\nTown cover";
                if (!v.moving && v.shelter==groundwar::Shelter::Woods) info+="\nForest cover";
            }
            if (v.moving && !v.bends.empty()) {
                auto& path=driven_[v.id];
                path.info=info;path.health=hp;path.status=v.Status();
                for (const auto& bend:v.bends)
                    if (g.Now()+bend.fraction>time) path.turns.push_back({bend.at,g.Now()+bend.fraction});
            }
        }
        const auto point=g.VehiclePosition(v,time);
        State(time,v.id,point,v.Status(),hp,info,parent,v.moving?(g.Manoeuvre()?2:1):0);
        if (changed && (!first || v.changed>=start_h_) && v.state!=H::Ready) {
            const bool lost=v.state==H::Lost || v.abandoned;
            const bool service=v.state==H::Workshop;
            Event(time,lost?"kills":service?"service":"damage",v.id,std::string(v.Status())+" · "+v.type,
                  info,v.attacker,&point,lost?"ground vehicle":"");
        } else if (changed && !first) Event(time,"service",v.id,"Returned to service",info,parent,&point);
        vehicle_state_[v.id]=v.state;
    }
    void VehicleChanged(const groundwar::GroundWar& g,const std::string& id,double h) override {
        if (closed_) return;
        for (const auto& fleet:g.MotorPool()) for (const auto& v:fleet) if (v.id==id) {
            const auto& owner=g.Formations()[v.formation].unit.id;
            Vehicle(g,v,v.regiment.empty()?"force/"+owner:"reg/"+owner+"/"+v.regiment,h);
            return;
        }
    }
    void Ground(const groundwar::GroundWar* g, const airwar::LineOfContact& front, double h) {
        std::string line;
        for (std::size_t i = 0; i < front.StationCount(); ++i) {
            const auto p = front.ContactPoint(i);
            if (!line.empty()) line += ',';
            line += N(p.x) + "," + N(p.y);
        }
        if (line_ != line) {
            line_ = line;
            Row("\"f\"," + Ms(h) + ",[" + line + "]");
        }
        if (!g) return;
        const auto& forms = g->Formations();
        if (vehicle_hour_!=g->Now()) {
            vehicle_hour_=g->Now();
            for (const auto& fleet:g->MotorPool()) for (const auto& v:fleet) {
                const auto& owner=forms[v.formation].unit.id;
                Vehicle(*g,v,v.regiment.empty()?"force/"+owner:"reg/"+owner+"/"+v.regiment,
                        g->Manoeuvre()?std::max(start_h_,g->Now()):h);
            }
        }
        const auto record = [&](const std::string& id, const std::string& label, const std::string& type,
                                const std::string& parent, const groundwar::GroundWar::Track& track, std::size_t fi,
                                groundwar::UnitState state, groundwar::Posture posture, double strength,
                                const std::string& more, const char* duty=nullptr) {
            const auto& f=forms[fi];
            const auto p=track.At(h-g->Now());
            const bool friendly = f.unit.side == groundwar::Side::Ours;
            Name(id, parent.empty() ? "formations" : "regiments", friendly ? "own" : "enemy", label, type, parent);
            const char* states[] = {"In line", "Reserve", "March", "Dispersed", "Reforming"};
            std::string status = states[static_cast<int>(state)] + std::string(" · ") + groundwar::PostureName(posture);
            if (g->Manoeuvre() && parent.empty())
                status=g->Movement(fi);
            if (duty) status=duty;
            const std::string info = "Supply " + Pct(f.unit.supply) + " · cohesion " + Pct(f.unit.cohesion) + more;
            auto& was = manoeuvres_[id];
            if (!was.empty() && was != status) Event(h, "operations", id, status, was + " → " + status + "\n" + info, parent, &p);
            was = status;
            State(h, id, p, status, strength, info, parent, g->Manoeuvre() && track.Velocity().HorizontalLength()>0.?2:0);
        };
        for (std::size_t j = 0; j < forms.size(); ++j) {
            const auto& f = forms[j];
            const double est = std::max(0.001, f.unit.establishment);
            const auto track=g->FormationTrack(j);
            std::string movement;
            if (g->Manoeuvre()) {
                movement="\nMoving body · "+N(track.Velocity().HorizontalLength()*3.6)+" km/h";
                if (g->TerrainMovement() && f.approach && (f.task==groundwar::Task::Counter ||
                    (f.unit.side==groundwar::Side::Enemy && f.unit.posture==groundwar::Posture::Attack)))
                    movement+=std::string("\nApproach via flank ")+(f.approach<0?"A":"B");
                if (g->CombinedArms() && f.flank!=groundwar::Formation::Flank::Hold)
                    movement+=std::string(" · ")+g->FlankOrder(f);
                if (g->FieldCycle()) {
                    const auto& r=g->Field(j);
                    movement+="\nStrength vs establishment "+Pct(f.unit.strength/std::max(.001,f.base_establishment))+
                        " · ground kills "+N(r.victories)+" · cut off "+N(r.separated)+
                        (g->LocalRelief()?" · surrendered "+N(r.surrendered):" · abandoned "+N(r.abandoned));
                    movement+="\nAssembly · "+(r.anchor.empty()?std::string("rear area"):r.anchor)+
                        " · "+N(r.located)+"/"+N(r.present)+" present · muster "+Pct(r.muster);
                    movement+="\nHandovers "+N(r.handovers)+" · refits "+N(r.tours)+
                        " · replacements left "+Pct(r.replacements)+" of establishment";
                    if (f.relief_for>=0) movement+="\nRelieving "+forms[static_cast<std::size_t>(f.relief_for)].name;
                    if (f.unit.side==groundwar::Side::Ours) {
                        movement+="\nCommand "+Pct(r.command)+" · freight "+Pct(r.flow)+" · industry "+Pct(r.industry)+
                            "\nBarracks "+Pct(r.camp)+" · refit capacity "+Pct(r.work)+" · assembly losses "+Pct(r.damage);
                    }
                }
                const auto order=g->Assignment(j,front);
                if (order.name) movement+="\n"+std::string(order.name)+" · assigned width "+N(order.width_m*.001)+" km";
                for (const auto& x:g->Axes()) {
                    if (!x.shaped) continue;
                    const auto member=[j](const std::vector<int>& list) {
                        return std::find(list.begin(),list.end(),static_cast<int>(j))!=list.end();
                    };
                    if (!member(x.first) && !member(x.defenders) && !member(x.counter) && !member(x.depth_defenders)) continue;
                    movement+="\n"+x.name+" · flank / centre / flank (m) "+N(x.wing_m[0])+" / "+N(x.depth_m)+" / "+N(x.wing_m[1]);
                }
            }
            record("force/" + f.unit.id, f.name, f.kind, {}, track, j, f.unit.state, f.unit.posture,
                   g->StrengthAt(j, h) / est, "\nTanks lost " + N(f.tanks_lost) + " · returned " + N(f.tanks_returned) +
                   "\nWithdrawals " + std::to_string(f.withdrawals) + " · " + groundwar::UnitLevelName(f.level) + movement);
        }
        for (std::size_t k=0;k<g->Regiments().size();++k) {
            const auto& r=g->Regiments()[k];
            if (r.formation < 0 || static_cast<std::size_t>(r.formation) >= forms.size()) continue;
            const auto& f = forms[static_cast<std::size_t>(r.formation)];
            const auto* duty=g->LocalStatus(k);
            std::string detail="\n" + f.name;
            double health=f.unit.Fraction() * r.part / std::max(0.0001, r.est_part);
            if (duty) {
                const auto& s=g->Local(k);
                health=static_cast<double>(s.present)/s.establishment;
                detail+="\nDivisional rotation · "+N(s.present)+"/"+N(s.establishment)+" operational · "+
                    N(s.supported)+" connected\nLine duty "+N(s.duty)+" h · completed reliefs "+N(r.rotations)+
                    " · replacements "+N(s.issued);
                if (s.returning || r.relief_for>=0)
                    detail+="\nArrived "+N(s.arrived)+" · refit "+N(s.rest)+" effective h";
                const int other=r.relief_for>=0?r.relief_for:r.relieved_by;
                if (other>=0) detail+="\nPaired with "+g->Regiments()[static_cast<std::size_t>(other)].name;
            } else detail+=f.level==groundwar::UnitLevel::U0?" · aggregate strength":" · active regiment";
            record("reg/" + f.unit.id + "/" + r.id, r.name, r.kind, "force/" + f.unit.id,
                   g->RegimentTrack(k), static_cast<std::size_t>(r.formation),
                   g->Manoeuvre() && (f.spent || f.unit.state==groundwar::UnitState::March) ? f.unit.state:r.state,
                   g->Manoeuvre() && f.spent?f.unit.posture:r.posture,
                   health,detail,duty);
        }
    }
    void Aircraft(std::size_t i, const Plane& f, double h, const Vec3* at = nullptr, const std::string& raid = {}) {
        auto& old = wings_[i];
        if (old.lost || f.field >= names_.size()) return;
        const bool known = old.duty >= 0;
        const int d = static_cast<int>(f.duty);
        const auto& base = names_[f.field];
        const auto id = Wing(i);
        const auto label = (bis_l_ && f.type=="mig21bis" ? "MiG-21bis-L" : f.type) + " · " + std::to_string(i + 1);
        const char* states[] = {"Ready", "Ferry", "Intercept", "Support", "Servicing", "Lost"};
        const char* causes[] = {"unclassified", "air combat", "open parking", "sheltered parking", "overrun", "no alternate", "diversion fuel"};
        const bool vehicle=f.loss==Loss::Combat && air_killer_.count(id) && air_killer_.at(id).rfind("gv/",0)==0;
        const std::string cause = vehicle?"vehicle fire":causes[static_cast<int>(f.loss)];
        Name(id, "fleet", "own", label, f.type, f.regiment);
        std::string info = f.regiment + "\n" + base + "\n" + std::to_string(f.fuel_kg) + " kg fuel" + (f.armed ? " · armed" : "");
        Vec3 position = at ? *at : places_[f.field];
        // Never project a future abstract arrival over continuous flight-line poses.
        if ((continuous_ || live_line_) && (f.Flying() || f.local || f.guided) && f.duty != Duty::Lost) return;
        if (f.duty == Duty::Lost) {
            if (f.loss_h >= 0.0) h = f.loss_h;
            if (live_line_ && line_phase_.count(static_cast<int>(i)))
                h=std::max(h,next_line_h_-1./3600.);
            if ((f.loss == Loss::Combat || line_phase_.count(static_cast<int>(i))) && !at && pos_.count(id)) position = pos_.at(id);
            info = f.regiment + "\n" + base + " · " + cause;
            if (f.loss_fraction > 0) info += "\nField lost " + Pct(f.loss_fraction) + " of remaining function";
            if (f.loss == Loss::Combat && shot_.count(id)) info += "\nShot down by " + shot_[id];
            if ((f.loss == Loss::Exposed || f.loss == Loss::Covered) && cause_.count(base))
                info += "\nContributing strikes on field" + cause_[base];
            const auto linked=f.loss==Loss::Combat && air_killer_.count(id)?air_killer_.at(id):raid.empty()?base:raid;
            if (known) Event(h, "kills", id, label + " lost · " + cause, info, linked, &position, cause);
            old.lost = true;
        } else if (f.Flying()) {
            if (f.duty == Duty::Intercept && !at && old.duty == d) return;
            if (f.duty == Duty::Support && f.receiver < places_.size()) {
                info += "\nSupporting " + names_[f.receiver] + " · " + std::to_string(f.cargo) + " rations";
                position = places_[f.receiver];
            }
            if (f.duty == Duty::Ferry && known) info += "\nFrom " + names_[old.field];
            // The hourly snapshot can be later than the entire assignment.
            // Preserve the rear service clock. Intercept combat resolves at h,
            // so only a survivor's return leg can be projected from that point.
            if (!at && known && f.departed_h >= 0.) h = std::min(h,f.departed_h);
            info += "\nStrategic estimate · altitude unknown";
            if (old.duty != d || old.field != f.field) {
                Event(h, "sorties", id, std::string(states[d]) + " · " + label, info, raid.empty() ? base : raid, &position);
                if (at && f.duty==Duty::Intercept && f.until_h>h) {
                    State(h,id,position,"Intercept",1.,info,base,true);
                    State(f.until_h,id,places_[f.field],"Recovery",1.,info,base,true);
                    old.duty=d;
                    old.field=f.field;
                    return;
                }
                if (!at && known) {
                    const auto& from = places_[f.origin<places_.size()?f.origin:old.field];
                    State(h, id, from, states[d], 1.0, info + "\nAssigned leg", base, true);
                    const double arrival = std::max(h, f.until_h);
                    State(f.duty == Duty::Support ? (h + arrival) * 0.5 : arrival, id, position, states[d], 1.0,
                          info + "\nAssigned leg", base, true);
                    if (f.duty == Duty::Support) State(arrival, id, from, "Recovery", 1.0, info, base, true);
                    old.duty = d;
                    old.field = f.field;
                    return;
                }
            } else return;
        } else if (known && old.duty != d) {
            Event(h, "service", id, label + " · " + states[d], info, base, &position);
        }
        State(h, id, position, states[d], old.lost ? 0.0 : 1.0, info, base);
        old.duty = d;
        old.field = f.field;
    }
    std::set<int> filed_packages_;
    void Filed(const Package& p,double h) override {
        if (closed_ || !filed_packages_.insert(p.id).second) return;
        for (std::size_t i=0;i<p.flights.size();++i) {
            const auto& f=p.flights[i];
            const auto fid=Element(p.id,i);
            if (f.role!=airwar::FlightRole::Missile) for (int slot=1;slot<=f.count;++slot) {
                std::vector<Vec3> path;
                for (std::size_t j=0;j<f.route.size();++j) path.push_back(f.MemberPoint(j,slot));
                Navigation(h,fid+"/member/"+std::to_string(slot),"Filed",fid+"/member/1",path);
            }
        }
    }
    void Plans(const War& game, double h) {
        const auto& packages = game.Packages();
        while (plans_ < packages.size()) {
            const auto& p = packages[plans_++];
            Filed(p,h);
            const auto id = Raid(p.id);
            const auto mission=p.tactic=="Station" && !p.flights.empty()?airwar::FlightRoleName(p.flights.front().role):airwar::MissionKindName(p.kind);
            Name(id, "plans", "enemy", p.name, mission, p.target_object);
            std::string info = std::string(mission) + " · " + p.target_label + "\n" + p.tactic +
                               "\nExpected losses " + N(p.expected_losses * 100) + " per 100 equivalent packages";
            for (const auto& why : p.rationale) info += "\n" + why;
            Event(h, "plans", id, p.name, info, p.target_object, &p.target_pos);
            for (std::size_t i = 0; i < p.flights.size(); ++i) {
                const auto& f = p.flights[i];
                const auto fid = Element(p.id, i);
                Name(fid, f.role == airwar::FlightRole::Missile ? "missiles" : "air", "enemy",
                     f.callsign + " · " + f.aircraft, airwar::FlightRoleName(f.role), id);
            }
        }
        const auto& log = game.Journal();
        while (journal_ < log.size()) {
            const auto& entry = log[journal_++];
            const std::string layer = entry.kind == "ground" ? "operations" : entry.kind == "logistics" ? "freight" :
                                      entry.kind == "intel" || entry.kind == "own_intel" ? "reports" : "orders";
            if (entry.visible) Row("\"d\"," + Ms(entry.h) + ",\"own\"," + Quote(layer) + "," + Quote(entry.who) + "," + Quote(entry.text));
            Event(entry.h, layer, {}, entry.who + " · " + entry.kind, entry.text + (entry.visible ? "\nReported to our side" : ""));
        }
    }
    void Hit(const Package& p, const std::pair<std::string, double>& hit, double h, const std::string& attacker) {
        if (hit.second > 0.0) {
            cause_[hit.first] += "\n" + p.name + " · package report, weapon unresolved";
            attacker_[hit.first] = attacker;
        }
        Event(h, "reports", hit.first, "Strike · " + p.name, "Reported function loss " + Pct(hit.second), attacker);
    }
    void Member(const Package& p, std::size_t fi, int slot, double h, const Vec3& at,
                const std::string& status, const std::string& note = {}) {
        const auto& flight = p.flights[fi];
        if (slot < 1 || flight.role == airwar::FlightRole::Missile) return;
        const auto parent = Element(p.id, fi);
        const auto id = parent + "/member/" + std::to_string(slot);
        if (!precise_air_ && p.support_run && (flight.role==airwar::FlightRole::Strike || flight.role==airwar::FlightRole::Helicopter))
            support_motion_.insert(id);
        if (status=="Lost") FlushMotion(id,h);
        Name(id, "air", "enemy", flight.callsign + "-" + std::to_string(slot) + " · " + flight.aircraft, "member", parent);
        State(h, id, at, status, status == "Lost" ? 0.0 : 1.0, note, parent, true);
    }
    void Wounded(const Package& p, std::size_t fi, int slot, double h, const Vec3& pos, const std::string& by) override {
        Member(p, fi, slot, h, pos, "Damaged", "Hit by " + by);
        Event(h, "damage", Element(p.id, fi), "Aircraft damaged · " + p.flights[fi].aircraft,
              "Flight member " + std::to_string(slot) + "\nCredited to " + by, by, &pos, "aircraft");
    }
    void Down(const Package& p, const airwar::LossRecord& loss, double h) {
        const auto j = static_cast<std::size_t>(std::max(0, loss.flight));
        const auto id = Element(p.id, j);
        if (loss.when_h >= 0.0) h = loss.when_h;
        const auto& credited=loss.mount.empty()?loss.by:loss.mount;
        if (j < p.flights.size() && loss.slot > 0)
            Member(p, j, loss.slot, h, loss.where, "Lost", credited + (loss.captured ? "\nCrew captured" : ""));
        const auto member=id+"/member/"+std::to_string(loss.slot);
        const auto& source=loss.fighter && air_killer_.count(member)?air_killer_.at(member):credited;
        Event(h, "kills", id, "Aircraft lost · " + (j < p.flights.size() ? p.flights[j].aircraft : p.name),
              (loss.slot ? "Flight member " + std::to_string(loss.slot) + "\n" : "") +
              (loss.abstract_guns ? "Abstract local gunfire near " + credited : credited.empty() ? "Unknown cause" : "Credited to " + credited) +
              (loss.fighter && shot_.count(member) ? " · " + shot_[member] : loss.fighter && shot_.count(id) ? " · " + shot_[id] : systems_[loss.by].empty() ? "" : " · " + systems_[loss.by]) + std::string(loss.captured ? "\nCrew captured" : ""),
              source, &loss.where, loss.abstract_guns ? "abstract guns" : loss.own_fire ? "friendly fire" : loss.fighter ? "fighter" : "air defence");
    }

public:
    void Attachment(double h,const std::string& unit,const Vec3& from,const std::string& task,const std::string& formation) {
        Event(h,"defence",unit,"Battery orders",task,"force/"+formation,&from);
    }
    explicit Recorder(const std::filesystem::path& file, std::string mode = "Campaign") :
        out_(file, std::ios::binary | std::ios::trunc), mode_(std::move(mode)) {}
    Recorder(const Recorder&) = delete;
    Recorder& operator=(const Recorder&) = delete;
    ~Recorder() override { Close(); }
    bool Good() const { return out_.good(); }
    void Close() {
        if (closed_) return;
        for (const auto& track:legMotion_) for (const auto& row:track.second)
            if (row.first<=end_) Row(row.second);
        legMotion_.clear();
        if (begun_) Row("\"end\"," + Ms(end_));
        out_.flush();
        closed_ = true;
        out_.close();
    }
    // A ground-only balance run uses the same observer as the full war.
    void GroundFrame(const groundwar::GroundWar& ground,const airwar::LineOfContact& front,
                     const airwar::AirWarData& data,unsigned seed) {
        if (closed_) return;
        const double h=ground.Now();
        Header(data.faction.id,seed,data.theatre.start_hour,data.theatre.origin,h);
        Ground(&ground,front,h);
        Mark(h);
    }
    // Hourly offline comparison. Keep ground legs, actual sites and
    // orders without recording every aircraft position for a whole week.
    void FrontFrame(const War& game) {
        if (closed_) return;
        const double h=game.Now();
        Header(game.Data().faction.id,game.Seed(),game.Data().theatre.start_hour,game.Data().theatre.origin,h);
        Objects(game,h);
        Ground(game.Ground(),game.FrontLine(),h);
        Plans(game,h);
        cause_.clear();attacker_.clear();
        Mark(h);
    }
    void Frame(const War& game, bool force) override {
        if (closed_) return;
        const double h = game.Now();
        continuous_=game.Data().continuous_duty;
        bis_l_=game.Data().fishbed_upgrade;
        Header(game.Data().faction.id, game.Seed(), game.Data().theatre.start_hour, game.Data().theatre.origin, h);
        if (!force && h + 1e-9 < next_h_) return;
        next_h_ = h + 1.0 / 60.0;
        if (!staff_started_) Staff(game, h, {});
        for (const auto& row:game.ArmStores().stock) {
            const auto& v=row.second;
            const auto line=row.first+" · delivered "+std::to_string(v.delivered)+" · free "+std::to_string(v.free)+
                " · outstanding "+std::to_string(v.issued)+" · fired "+std::to_string(v.fired)+
                " · lost "+std::to_string(v.lost)+" · returned "+std::to_string(v.returned);
            if (armLedger_[row.first]!=line) {
                Event(h,"freight","","ARM inventory",line,{});
                armLedger_[row.first]=line;
            }
        }
        Objects(game, h);
        Traffic(game, h);
        Ground(game.Ground(), game.FrontLine(), h);
        Plans(game, h);
        const auto& rear = game.Supply().Rear();
        if (rear.On()) {
            const auto& fleet = rear.Fleet();
            wings_.resize(fleet.size());
            for (std::size_t i = 0; i < fleet.size(); ++i) Aircraft(i, fleet[i], h);
            const auto& book = rear.Account();
            const auto inventory = Cargo(book.used) + "\nProduced · " + Cargo(book.produced) + "\nLost · " + Cargo(book.lost);
            Name("stores", "depots", "own", "National accounts", "audit");
            State(h, "stores", {}, "Issued", 1.0, inventory);
        }
        cause_.clear();
        attacker_.clear();
        Mark(h);
    }
    void Strike(const Package& p, std::size_t fi, const airwar::ObjectState& target, double h,
                const std::string& weapon, double before) override {
        const auto& f = p.flights[fi];
        const auto id = Element(p.id, fi);
        const std::string detail = f.callsign + " · " + f.aircraft + " · " +
            (weapon.empty() ? (f.role == airwar::FlightRole::Missile ? "missile" : "munition unspecified") : weapon) +
            " · " + Pct(before) + " → " + Pct(target.function);
        if (!p.interdiction.empty() && p.target_object==target.id && target.function<before)
            Event(h,"operations",target.id,"Interdiction hit · "+p.interdiction,
                  p.target_label+"\n"+detail,id,&target.pos);
        if (target.function > 0.0 && target.function < before)
            Event(h, "damage", target.id, "Hit · " + p.name, detail, id, &target.pos);
        // Commit the objective transition here. The next snapshot compares against this
        // condition, including when repairs begin before the next campaign tick.
        const auto it = std::find(names_.begin(), names_.end(), target.id);
        if (it != names_.end() && target.function < before) {
            auto& prior = sites_[static_cast<std::size_t>(it - names_.begin())];
            prior.condition = target.function;
            const bool dead = target.function <= 0.0;
            State(h, target.id, target.pos, dead ? "Destroyed" : "Damaged", target.function,
                  "Impact · " + Pct(target.function) + " operational");
            if (dead) Event(h, "kills", target.id, "Destroyed · " + site_labels_[target.id],
                            "Strike evidence\n" + detail, id, &target.pos, "asset");
        }
        for (const auto& part : target.equipment.parts) Equipment(target, part, h);
        cause_[target.id] += "\n" + detail;
        attacker_[target.id] = id;
    }
    void Collection(const airwar::ObjectState& target, double h, bool radar, double sigma) override {
        Signal(h, radar ? "elint" : "intercepts", target.id, {}, radar ? "Radar emission located" : "Battery traffic intercepted",
               "Enemy collection service · fix uncertainty " + N(sigma) + " m\nNo individual receiver or transcript modelled",
               {target.id, &target.pos}, {}, {radar ? "Enemy ELINT" : "Enemy COMINT", nullptr});
    }
    void Jam(const Package& p, const airwar::ObjectState& site, double h, const airwar::RadarInterference& effect) override {
        SensorJam(p,site,site.id,site.pos,h,effect);
    }
    void SensorJam(const Package& p,const airwar::ObjectState&,const std::string& sensor,const Vec3& origin,
                   double h,const airwar::RadarInterference& effect) override {
        // Display precision is one percentage point. Never invent an origin for a legacy package bonus.
        if (effect.flight < 0 || effect.loss < 0.005) return;
        const auto j = static_cast<std::size_t>(effect.flight);
        if (j >= p.flights.size()) return;
        const auto& f = p.flights[j];
        const auto at = airwar::PackageRun::PlaceOf(f, h);
        const auto kind = f.role == airwar::FlightRole::Jammer ? "Support" : "Self-protection";
        Signal(h, "jamming", Element(p.id, j), sensor, f.callsign + " → " + sensor,
               p.name + " · " + f.aircraft + "\n" + kind + " · " + N(effect.range_m) + " m slant range" +
               "\nEstimated detection loss " + N(effect.loss * 100.0) + " percentage points · " +
               N(10.0 * std::log10(effect.jn)) + " dB J/N" +
               (effect.jn > effect.strongest_jn ? " · strongest source shown" : ""),
               {f.callsign, &at}, {sensor, &origin});
    }
    std::map<std::string,double> air_expiry_;
    std::map<std::string,command::SectorReport> radar_course_;
    void AirGroundCall(const command::AirGroundMessage& m) override {
        if (closed_) return;
        Signal(m.time,"radio",m.from,m.to,m.received?m.title:"No copy · "+m.title,m.text,
               {m.from,&m.origin},{m.to,&m.destination});
        if (!m.listener.empty())
            Signal(m.time,"intercepts",m.from,m.to,"Voice intercept · "+m.title,m.fragment,
                   {m.from,&m.origin},{m.to,&m.destination},{m.listener,&m.receiver});
    }
    void SupportDecision(double h,const std::string& pilot,const std::string& target,
                         double chance,bool engage,const Vec3& at) override {
        if (!closed_) Event(h,"sightings",pilot,engage?"Uncertain CAS · Engage":"Uncertain CAS · Hold",
            "Ground movement · affiliation unknown\nEngagement probability "+N(100.*chance)+"%",target,&at);
    }
    void SupportImpact(double h,const std::string& pilot,const std::string& target,const Vec3& at,bool friendly) override {
        if (closed_) return;
        Event(h,"operations",pilot,friendly?"Friendly fire · CAS":"Ground support · CAS",
              "Forward elements · "+target+"\nCohesion reduced · see target history for damage",target,&at);
    }
    // Independent of state changes. Keep turn points and at least one
    // anchor per ten seconds even on a perfectly linear segment.
    struct Motion { double h=-1.; Vec3 pos,velocity; double anchor=-1.,angle=0.,fuel=0.,capacity=0.; };
    std::map<std::string,Motion> motion_;
    // A leg can report a SAM casualty between its endpoints. Commit the
    // member's motion only through that instant, even on the final leg.
    std::map<std::string,std::vector<std::pair<double,std::string>>> legMotion_;
    void FlushMotion(const std::string& key,double until) {
        auto it=legMotion_.find(key);
        if (it==legMotion_.end()) return;
        for (const auto& row:it->second) if (row.first<=until) Row(row.second);
        legMotion_.erase(it);
    }
    // Even compact ground chapters need real pass heights and movement.
    // A filed leg cannot show an evasion, a late arrival or a pop-up.
    std::set<std::string> support_motion_;
    bool precise_air_=true;
    void RecordAirMotion(bool enabled) {precise_air_=enabled;}
    void Navigation(double h,const std::string& id,const std::string& action,const std::string& lead,
                    const std::vector<Vec3>& path) override {
        if (closed_ || path.empty()) return;
        std::string points;
        for (const auto& point:path) {
            if (!points.empty()) points+=',';
            points+="["+std::to_string(point.x)+","+std::to_string(point.y)+","+std::to_string(point.z)+"]";
        }
        Row("\"j\","+Ms(h)+","+Quote(id)+","+Quote(action)+","+Quote(lead)+",["+points+"]");
    }
    void AirMotion(double h,const std::string& key,const Vec3& pos,const Vec3& nose,double fuel=0.,double capacity=0.) override {
        if (closed_ || (!precise_air_ && !support_motion_.count(key))) return;
        auto& old=motion_[key];
        const double dt=(h-old.h)*3600.;
        const auto velocity=dt>0.?(pos-old.pos)/dt:Vec3{};
        const double angle=std::atan2(-nose.y,nose.x);
        if (old.h>=0. && dt<2.001 && (velocity-old.velocity).LengthSquared()<1.e-10 &&
            h-old.anchor<9.99/3600. && std::abs(angle-old.angle)<1.e-6 && key.rfind("aam/",0)!=0) {
            old.h=h;old.pos=pos;old.fuel=fuel;old.capacity=capacity;
            return;
        }
        const auto emit=[&](double at,const Vec3& point,double yaw,double kg,double tank) {
            auto row="\"a\","+Ms(at)+","+Quote(key)+","+std::to_string(point.x)+","+std::to_string(point.y)+","+
                std::to_string(point.z)+","+std::to_string(yaw);
            // Optional motion suffix, in kg. Retain the fuel of each buffered point.
            if (tank>0.) row+=","+std::to_string(std::lround(kg))+","+std::to_string(std::lround(tank));
            if (key.rfind("raid/",0)==0) legMotion_[key].emplace_back(at,std::move(row));
            else Row(row);
        };
        if (old.h>old.anchor) emit(old.h,old.pos,old.angle,old.fuel,old.capacity);
        emit(h,pos,angle,fuel,capacity);
        old={h,pos,velocity,h,angle,fuel,capacity};
    }
    void CampaignArm(double h,const std::string& serial,const std::string& source,const std::string& target,
                     const std::string& weapon,const Vec3& from,const Vec3& to,const std::string& result) override {
        const bool launch=result.empty();
        const auto path=Quote(launch?"launch":"end")+","+XYZ(from)+","+XYZ(to)+","+Quote(weapon)+","+
            Ms(launch?h+airwar::FlightHours(from,to,600.):h)+","+Quote(serial)+","+Quote(source)+",1,"+Quote(result);
        Event(h,"missiles",source,launch?"1 anti-radar missile":weapon+" · "+result,weapon+" · "+target,target,&to,"ARM",path);
    }
    void Cruise(const Package& p,std::size_t fi,int slot,double h,const Vec3& pos,const std::string& by) override {
        const auto parent=Element(p.id,fi);
        const auto id=parent+"/member/"+std::to_string(slot);
        const auto& f=p.flights[fi];
        Name(id,"missiles","enemy",f.aircraft+" · "+std::to_string(slot),"missile",parent);
        State(h,id,pos,by.empty()?"Airborne":"Destroyed",by.empty()?1.:0.,by,parent,true);
        if (by.empty()) return;
        Event(h,"kills",id,"Missile intercepted",p.name,by,&pos,"missile");
        if (f.lost==f.count) State(h,parent,pos,"Destroyed",0.,by,Raid(p.id),true);
    }
    void SurfaceRound(double h,unsigned serial,const airwar::ObjectState& site,std::size_t mount,
                      const std::string& target,const std::string& weapon,const Vec3& start,const Vec3& pos,
                      const std::string& director,const std::string& result) override {
        const auto& eq=site.equipment;
        const auto& id=mount<eq.parts.size()?eq.parts[mount].id:site.id;
        const bool launch=result.empty(),gun=site.missiles<0;
        if (result=="Destroyed" && target.rfind("tail/",0)==0) {
            air_killer_[target]=id;shot_[target]=id+" · "+weapon;
        }
        if (launch && mount<eq.parts.size()) Equipment(site,eq.parts[mount],h,nullptr,target.rfind("tail/",0)==0);
        const auto detail="Fired by "+id+"\nTarget "+target+"\nFire control "+director+"\nRound "+N(serial);
        const auto path=Quote(launch?"launch":"end")+","+XYZ(start)+","+XYZ(pos)+","+Quote(weapon)+","+
            Ms(launch?h+(pos-start).Length()/700./3600.:h)+","+Quote("surface/"+std::to_string(serial))+","+
            Quote(id)+","+std::to_string(serial)+","+Quote(result);
        Event(h,gun?"weapons":"missiles",id,launch?(gun?"Gun burst":"1 SAM round"):weapon+" · "+result,
              detail,target,launch?&start:&pos,gun?"AAA":"SAM",gun?"":path);
    }
    void AirRound(double h,unsigned number,const std::string& source,const std::string& target,
                  const std::string& weapon,const Vec3& from,const Vec3& to,double speed,const std::string& outcome) override {
        const bool launch=outcome.empty();
        if (outcome=="lethal") {
            air_killer_[target]=source;
            shot_[target]=source+" · "+weapon;
        }
        const auto id="aam/"+std::to_string(number);
        const std::string detail="Fired by "+source+"\nTarget "+target+"\nRound "+std::to_string(number);
        const auto path=speed>0.?Quote(launch?"launch":"end")+","+XYZ(from)+","+XYZ(to)+","+Quote(weapon)+","+
            Ms(launch?h+(to-from).Length()/speed/3600.:h)+","+Quote(id)+","+Quote(source)+","+
            std::to_string(number)+","+Quote(outcome):"";
        Event(h,speed>0.?"missiles":"weapons",source,weapon+" · "+(launch?"fired":outcome),detail,target,
              launch?&from:&to,speed>0.?"AAM":"gun",path);
    }
    void GroundBurst(double h,const groundwar::VehicleFire& shot,const std::string& target,const Vec3& at) override {
        if (shot.effect==groundwar::VehicleFire::Effect::Down) {
            air_killer_[target]=shot.shooter;shot_[target]=shot.shooter+" · "+shot.Weapon();
        }
        Event(h,"weapons",shot.shooter,std::string("Vehicle AA · ")+shot.Result(),
              shot.type+" · "+shot.Weapon()+"\n"+target+" · "+N(at.z)+" m AGL",target,&shot.from,"gun");
    }
    void AirCasualty(const Package& p,const airwar::LossRecord& loss) override {
        Down(p,loss,loss.when_h);
        const auto fi=static_cast<std::size_t>(loss.flight);
        const auto& f=p.flights[fi];
        if (f.count==f.lost && last_.count(Element(p.id,fi)))
            State(loss.when_h,Element(p.id,fi),loss.where,"Lost",0.,"No survivors",Raid(p.id),true);
    }
    void AirBreak(double h,const std::string& id,const Vec3& pos,const std::string& weapon,bool infrared) override {
        Event(h,"countermeasures",id,infrared?"Flares":"Chaff","Responding to "+weapon,{},&pos,infrared?"flares":"chaff");
    }
    void RadarWarning(double h,const std::string& id,bool enemy,const std::string& set,
                      const airwar::WarningIndication& w) override {
        const auto key="rwr/"+id+"|"+w.emitter;
        if (w.state==airwar::RwrState::None) {
            if (contacts_.count(key)) Lose(h,key);
            return;
        }
        const auto mode=w.state==airwar::RwrState::Launch?"Guidance":w.state==airwar::RwrState::Lock?"Lock":"Search";
        const auto direction=std::fmod(360.+w.bearing*57.29577951308232,360.);
        const auto detail=set+" · "+mode+" · "+w.label+(w.range.empty()?"":" · "+w.range)+
            // The stores check also drives the objective decision journal.
            // A generic warning display cannot present its result to a pilot.
            (w.label=="Radar" || w.compatibility.empty()?"":" · "+w.compatibility);
        ContactAt(h,key,enemy?"enemy":"own",w.emitter,"elint","scene","RWR",set,h,mode,nullptr,
                  0.,.5,detail,"local",id,"rwr",direction);
    }
    void EquipmentTransit(double h,const std::string& origin,const airwar::FireEquipment& item,
                          const Vec3& at,const std::string& state,const std::string& goal) override {
        Name(item.id,"equipment","own",item.model,item.model,origin,
             airwar::WarningRadar::Type(item.model).period?item.model:"");
        std::string info=item.role+"\nAssignment · "+origin+" to "+goal;
        if (item.capacity) info+="\nReady "+N(item.loaded)+"/"+N(item.capacity);
        State(h,item.id,at,state,state=="Overrun"?0.:1.,info,origin,1);
    }
    void DefenceDecision(double h,const std::string& unit,const Vec3& at,const std::string& title,const std::string& detail) override {
        Event(h,"defence",unit,title,detail,{},&at);
    }
    void AirDecision(double h,const std::string& flight,const Vec3& at,const std::string& decision,const std::string& detail) override {
        Event(h,"sorties",flight,decision,detail,{},&at);
    }
    void ReportedDown(double h,const std::string& observer,const std::string& subject) override {
        if (closed_) return;
        const auto key="aircall/"+observer+"/"+subject;
        if (air_expiry_.erase(key)) Lose(h,key);
    }
    void AirWarning(double h,const std::string& observer,const std::string& subject,const Vec3& point,
                    double observed,const std::string& source,bool enemy,const std::string& heading={}) override {
        if (closed_) return;
        const auto key="aircall/"+observer+"/"+subject;
        ContactAt(h,key,enemy?"enemy":"own",subject,"air","scene","Reported aircraft",source,observed,
                  "Warning received",&point,3000.,.35,source+" · unconfirmed"+(heading.empty()?"":" · "+heading),"local",observer);
        air_expiry_[key]=std::min(h+60./3600.,observed+90./3600.);
    }
    void AirTrail(double h,const std::string& observer,const std::string& subject,const Vec3& target,bool enemy) override {
        if (closed_) return;
        const auto key="contrail/"+observer+"/"+subject;
        Vec3 estimate{5000.*std::round(target.x/5000.),5000.*std::round(target.y/5000.),1000.*std::round(target.z/1000.)};
        ContactAt(h,key,enemy?"enemy":"own",subject,"air","scene","Possible contrail",observer,h,
                  "Detected",&estimate,5000.,.25,"Visual · Possible contrail","local",observer,"eye");
        air_expiry_[key]=h+60./3600.;
    }
    void AirSearch(double h,const std::string& observer,const std::string& subject,const Vec3& target,bool enemy) override {
        if (closed_) return;
        const auto key="airsearch/"+observer+"/"+subject;
        Vec3 estimate{1000.*std::round(target.x/1000.),1000.*std::round(target.y/1000.),250.*std::round(target.z/250.)};
        command::SectorReport report;
        report.pos=estimate;report.sigma=1000.;report.subject=subject;report.observed=h;report.source=observer;
        report.MeasureCourse(radar_course_[key]);
        ContactAt(h,key,enemy?"enemy":"own",subject,"air",enemy?"own":"enemy","Aircraft",observer,h,
                  "Detected",&estimate,1000.,.5,(observer.find("_watch_")!=std::string::npos || observer.find("_battery_")!=std::string::npos?
                    "Ground radar · search return · ":"Onboard radar · search return · ")+report.Heading(),"local",observer,"search");
        air_expiry_[key]=h+30./3600.;
    }
    void VisualContact(double h,const command::VisualReport& v,bool relayed) override {
        if (closed_) return;
        const auto key=(relayed?"relay/":"eye/")+v.observer+"/"+v.subject;
        const auto side=v.assessed_friendly?!v.enemy:v.enemy;
        if (!relayed && (v.error || v.correction))
            Event(h,"sightings",v.observer,v.error?"Misidentification":"Identification corrected",
                  "Reported · "+v.label+"\nActual · "+v.actual+"\nError probability "+N(100.*v.risk)+"%",
                  v.subject,&v.estimate);
        ContactAt(h,key,v.enemy?"enemy":"own",v.subject,v.aircraft?"air":v.subject.rfind("gv/",0)==0?"vehicles":"formations",side?"own":"enemy",
            v.label,v.observer,v.observed,relayed?"Visual report":v.identified?"Identified":"Detected",
            &v.estimate,v.identified?250.:1000.,v.identified?(v.risk>0.?1.-v.risk:.8):.45,
            (relayed?"Relayed by radio · ":"Visual · ")+v.label+(v.heading.empty()?"":" · "+v.heading),relayed?"staff":"local",
            relayed?"":v.observer,relayed?"":"eye");
        air_expiry_[key]=h+(relayed?180.:30.)/3600.;
    }
    void AirPictureUpdate(double h,const command::AirPlot& p,bool national,bool lost) override {
        if (closed_) return;
        const auto& r=p.fix;
        const bool local=p.sector_h<0.;
        const std::string scope=national?"staff":local?"local":"desk";
        const auto key="network/"+scope+"/"+p.desk+"/"+p.Group();
        if (lost) {
            if (contacts_.count(key)) Lose(h,key);
            return;
        }
        const auto height=r.height_source.empty()?std::string("Height unknown"):
            "Height "+N(r.pos.z)+" m AGL · "+r.height_source+" · "+N((h-p.height_h)*3600.)+" s old";
        const auto label=local?std::string("Sighting"):"Track "+std::to_string(p.number);
        std::string detail=p.Channel();
        if (!p.description.empty()) detail+=" · "+p.description;
        if (!local) detail+="\n"+r.controller+" · received "+N((p.sector_h-r.observed)*3600.)+" s after observation";
        if (national) detail+="\n"+std::string(p.integrated?(p.alternate_hq?"Capital alternate":"Javor HQ · Almaz-2"):(p.desk=="nad_central_cp"?"Almaz-2":"Reserve HQ"))+
            " · relayed in "+N((p.received-p.sector_h)*3600.)+" s";
        if (p.integrated && !local) {
            detail+="\nSector via "+std::string(p.leg.Label())+(p.hand_copy?" · hand plotted":" · automatic");
            if (p.transfer_stage==4) detail+=" · Almaz-3 "+p.intermediate+" · checked "+N((p.wire_h-p.sector_h)*3600.)+" s";
            if (p.transfer_stage==3) detail+=" · direct voice";
            if (national) detail+=" · HQ via "+std::string(p.uplink.Label())+(p.hq_copy?" · hand plotted":" · automatic");
        }
        if (p.checked && p.kind==command::AirSource::Observer && p.witnesses.empty())
            detail+="\nSingle ground source · no planning weight";
        if (!p.witnesses.empty()) detail+="\nPresence corroborated by "+p.witnesses;
        detail+="\n"+r.Heading()+" · "+N(r.sigma)+" m position error";
        detail+="\n"+height+(p.advisory?" · search only":"");
        ContactAt(h,key,"own",p.Group(),"air",r.friendly?"own":p.advisory?"scene":"enemy",label,r.source,
                  r.observed,p.height_expired?"Height expired":p.confidence_update?"Confidence update":national?"Warning report":local?"Sighting":"Board update",&r.pos,r.sigma,
                  p.Reliability(),detail,scope,p.desk);
        if (local) air_expiry_[key]=h+30./3600.;
    }
    void SectorContact(double h,const command::SectorReport& report,const std::string& viewer,
                       const std::string& stage) override {
        if (closed_) return;
        const bool height=stage=="Height fix";
        const bool track=stage=="Cued track" || stage=="Local track";
        const bool local=track || stage=="Local sweep" || stage=="Radar plot" || height,staff=viewer.empty();
        const auto target=local && !report.subject.empty()?report.subject:Raid(report.raid);
        const auto key="sector/"+viewer+"/"+target;
        // Keep scan evidence at full cadence. Friendly IFF tracks only refresh at
        // the command interval to avoid flooding long recordings with own traffic.
        if (local && report.friendly && air_expiry_.count(key) && air_expiry_[key]>h+30./3600.) return;
        const auto src=local?viewer:stage=="Vector received"?report.controller:report.source;
        const auto age=std::max(0.,3600.*(h-(height && report.height_observed_h>=0.?report.height_observed_h:report.observed)));
        const auto label=report.friendly?std::string("Friendly return"):local?std::string("Air return"):
            "Air group "+std::to_string(report.raid);
        const auto detail=report.height_source.empty()?std::string("Height unknown"):
            "Height "+N(report.pos.z)+" m AGL · "+report.height_source;
        ContactAt(h,key,"own",target,"air",report.friendly?"own":"enemy",label,src,
                  height?h:report.observed,stage,&report.pos,report.sigma,.8,
                  stage+" · "+src+"\n"+report.Heading()+" · "+detail+(height?" · cue "+report.source:"")+
                  "\nPlot age at receipt "+N(age)+" s · "+N(report.sigma)+" m position error",
                  local?"local":staff?"staff":"desk",viewer,height?"height":track?"track":local?"search":"");
        air_expiry_[key]=h+(report.friendly?60.:height?30.:local?std::max(20.,2.*report.sweep_s):staff?90.:120.)/3600.;
    }
    void ExpireContacts(double h) override {
        for (auto it=air_expiry_.begin();it!=air_expiry_.end();) {
            if (it->second>h+1e-10) {++it;continue;}
            Lose(h,it->first);
            radar_course_.erase(it->first);
            it=air_expiry_.erase(it);
        }
    }
    void DutyPoint(std::size_t i,const Plane& a,double h,const Vec3& pos,const std::string& phase,
                   const std::string& role,bool change) override {
        if (closed_ || i>=wings_.size() || wings_[i].lost || a.field>=names_.size()) return;
        const auto id=Wing(i);
        if (!precise_air_ && role.rfind("CAS",0)==0) support_motion_.insert(id);
        if (a.duty==Duty::Lost) { Aircraft(i,a,h,&pos);return; }
        auto& w=wings_[i];
        w.duty=static_cast<int>(a.duty); w.field=a.field;
        const std::string info=role+"\n"+a.regiment+" · "+names_[a.field]+"\n"+std::to_string(a.fuel_kg)+" kg fuel"+
            (a.armed?" · armed":"")+(a.cargo?" · "+std::to_string(a.cargo)+" rations":"");
        State(h,id,pos,phase,1.,info,names_[a.field],true);
        if (change) Event(h,"sorties",id,role.substr(0,role.find(" · "))+" · "+phase+" · "+a.type+" #"+
            std::to_string(i+1),info,names_[a.field],&pos);
    }
    void Intercept(const Package& p, const airwar::RearServices& rear, const airwar::ScrambleOffer& offer,
                   const airwar::AbstractFightResult& fight, const Vec3& at, double h) override {
        const int count = fight.dispatched;
        std::size_t lost = 0;
        for (const auto& l : fight.enemy_lost) shot_[Element(p.id, static_cast<std::size_t>(l.flight))] = l.cause;
        if (closed_) return;
        for (const auto& round:fight.rounds) {
            if (round.lethal) {
                air_killer_[round.target]=round.shooter;
                shot_[round.target]=round.shooter+" · "+round.weapon;
            }
            const bool missile=round.mean_mps>0.;
            const std::string detail="Fired by "+round.shooter+"\nTarget "+round.target+
                "\nResolution at campaign tick · "+(round.lethal?"lethal":"no kill")+
                (missile?"\nMean speed "+std::to_string(round.mean_mps):"");
            Event(h,missile?"missiles":"weapons",round.shooter,round.weapon+(round.lethal?" · lethal":" · no kill"),
                  detail,round.target,&round.from,missile?"AAM":"gun",
                  missile?Quote("pass")+","+XYZ(round.from)+","+XYZ(round.to)+","+Quote(round.weapon):"");
        }
        for (const auto& response : fight.responses) {
            if (response.flight < 0 || static_cast<std::size_t>(response.flight) >= p.flights.size()) continue;
            Event(h, "countermeasures", Element(p.id, static_cast<std::size_t>(response.flight)),
                  response.flares ? "Flares" : "Chaff", "Flight response to " + response.against + " · abstract intercept",
                  Raid(p.id), &at, response.flares ? "flares" : "chaff");
        }
        wings_.resize(rear.Fleet().size());
        for (int j = 0; j < count && static_cast<std::size_t>(j) < offer.aircraft.size(); ++j) {
            const auto i = offer.aircraft[static_cast<std::size_t>(j)];
            if (rear.Fleet()[i].duty == Plane::Duty::Lost && lost < fight.our_loss_causes.size())
                shot_[Wing(i)] = fight.our_loss_causes[lost++];
            if (continuous_ && rear.Fleet()[i].duty!=Duty::Lost) continue;
            const auto point=continuous_ && pos_.count(Wing(i))?pos_.at(Wing(i)):at;
            Aircraft(i, rear.Fleet()[i], h, &point, Raid(p.id));
        }
    }
    void Weapons(const Package& p, std::size_t flight, const airwar::ObjectState& site, double h, int rounds, bool incoming,
                 const Vec3& aircraft, const std::string& weapon,std::size_t receiver=airwar::FireUnit::none) override {
        if (closed_) return;
        const auto flight_id=Element(p.id,flight);
        const auto& eq=site.equipment;
        const auto send=[&](std::size_t k,int count) {
            const auto& id=k<eq.parts.size()?eq.parts[k].id:site.id;
            const auto pos=eq.Place(site.pos,k);
            auto detail=p.name+" · "+site.id+"\\n"+weapon;
            if (!incoming && k<eq.parts.size()) {
                detail+="\\nFired by "+id;
                Equipment(site,eq.parts[k],h);
                const auto guide=eq.Director(k);
                if (receiver!=airwar::FireUnit::none && guide<eq.parts.size()) detail+="\\nFire control "+eq.parts[guide].id;
                else detail+="\\nOptical";
            }
            if (!incoming && site.missiles<0) {
                Event(h,"weapons",id,"Gun burst",detail,flight_id,&pos,"AAA");
                return;
            }
            const auto travel=airwar::FlightHours(aircraft,pos,incoming?600.:700.);
            const auto start=incoming?h:std::max(0.,h-travel);
            if (!incoming) detail+="\\nEstimated launch from campaign intercept";
            Event(start,"missiles",incoming?flight_id:id,std::to_string(count)+(incoming?" anti-radar missiles":count==1?" SAM round":" SAM rounds"),
                  detail,incoming?id:flight_id,&pos,incoming?"ARM":"SAM",
                  Quote("launch")+","+XYZ(incoming?aircraft:pos)+","+XYZ(incoming?pos:aircraft)+","+
                  Quote(weapon)+","+Ms(incoming?h+travel:h));
        };
        if (incoming || eq.salvo.empty()) send(receiver,rounds);
        else for (auto k:eq.salvo) send(k,1);
    }
    void SiteImpact(const Package& p,std::size_t fi,int member,double h,const Vec3& at,int store,
                    const std::string& aim,const std::vector<std::string>& losses,bool armed,
                    const std::string& storeId={},bool section=false) override {
        auto source=Element(p.id,fi);
        if (member) source+="/member/"+std::to_string(member);
        std::string detail="Aim · "+(aim.empty()?p.target_label:aim);
        if (!armed) detail+="\nFailed to function";
        else if (section) detail+="\nSection damaged";
        else if (losses.empty()) detail+="\nNo equipment disabled";
        for (const auto& id:losses) detail+="\nDisabled · "+id;
        Event(h,"weapons",source,"Impact "+std::to_string(store)+" · "+(storeId.empty()?p.flights[fi].weapon:storeId),
              detail,losses.empty()?aim:losses.front(),&at);
    }
    void DeliveryEvent(const Package& p,std::size_t fi,int member,double h,const Vec3& at,
                       const std::string& result,const std::string& target) override {
        const auto& f=p.flights[fi];
        const int salvo=member>0 && std::size_t(member)<f.racks.size()?f.racks[member].salvo:0;
        const auto& weapon=f.weapon.empty()?f.aircraft:f.weapon;
        Event(h,"weapons",Element(p.id,fi)+"/member/"+std::to_string(member),result+" · "+weapon,
              f.callsign+"-"+std::to_string(member)+" · "+std::to_string(salvo?salvo:std::max(1,f.weapons))+" × "+weapon+" · "+p.target_label,target,&at);
    }
    void RocketSalvo(const Package& p,std::size_t fi,int member,double h,double arrival,
                     const Vec3& release,const Vec3& aim) override {
        const auto& f=p.flights[fi];
        Event(h,"missiles",Element(p.id,fi)+"/member/"+std::to_string(member),"Rocket salvo · "+f.weapon,
              f.callsign+"-"+std::to_string(member)+" · "+std::to_string(f.racks[member].salvo)+
              " × "+f.weapon+" load units · unguided · "+p.target_label,p.target_object,&release,"Rocket",
              Quote("launch")+","+XYZ(release)+","+XYZ(aim)+","+Quote(f.weapon)+","+Ms(arrival));
    }
    void AirGround(const Package& p, std::size_t fi, int member, double h, int count, const Vec3& release, const Vec3& aim) override {
        if (closed_) return;
        const auto& f = p.flights[fi];
        Event(h, "missiles", Element(p.id, fi)+"/member/"+std::to_string(member), std::to_string(count) + " air-to-ground missiles",
              f.callsign + " · " + f.weapon + "\nRelease to assigned aim point", p.target_object, &release, "AGM",
              Quote("launch") + "," + XYZ(release) + "," + XYZ(aim) + "," + Quote(f.weapon) + "," +
              Ms(h + airwar::FlightHours(release, aim, airwar::StoreSpeed(f.weapon))));
    }

    // A recording can stop mid-leg. Define the flight and all tails before
    // any of their motion samples or warning reports can reach the log.
    void FlightStart(const Package& p, std::size_t fi) override {
        if (closed_) return;
        if (!p.flights[fi].route.empty()) Filed(p,p.flights[fi].route.front().t_h);
        const auto id = Element(p.id, fi);
        const auto& f = p.flights[fi];
        if (last_.count(id) || f.route.empty()) return;
        const auto& a = f.route.front();
        if (a.tag=="takeoff")
            Event(a.t_h,"sorties",a.feature,"Departure",f.callsign+" · "+f.aircraft+" × "+std::to_string(f.count),id,&a.pos);
        const std::string load = (f.weapon.empty() ? std::string(airwar::FlightRoleName(f.role)) :
                                  f.weapon + " × " + std::to_string(f.weapons) + " each") +
                                  (f.arms ? "\nAnti-radar missiles " + std::to_string(f.arms) + (!f.arm_load.empty()?" · individual stations":f.arm_fit.empty()?"":" · "+f.arm_fit) : "");
        const auto group = Raid(p.id);
        Name(id, f.role == airwar::FlightRole::Missile ? "missiles" : "air", "enemy", f.callsign + " · " + f.aircraft, airwar::FlightRoleName(f.role), group);
        State(a.t_h, id, Vec3{a.pos.x, a.pos.y, a.agl_m}, "Airborne", 1.0, std::to_string(f.count) + " remaining · departure\n" + load, group, true);
        Event(a.t_h, "sorties", id, f.callsign + " · " + f.aircraft + " × " + std::to_string(f.count), p.name + "\n" + load, group);
        if (f.role != airwar::FlightRole::Missile) for (int slot = 1; slot <= f.count; ++slot)
            Member(p, fi, slot, a.t_h, f.MemberPoint(0, slot), "Airborne");
    }
    void Leg(const Package& p, const airwar::PackageRun& run, std::size_t fi, std::size_t point,
             std::size_t events, std::size_t damage, std::size_t losses, std::size_t missiles, bool released) override {
        if (closed_) return;
        const auto& f = p.flights[fi];
        if (point + 1 >= f.route.size()) return;
        const auto id = Element(p.id, fi);
        const auto& b = f.route[point + 1];
        if (b.tag=="land" && f.lost<f.count)
            Event(b.t_h,"sorties",b.feature,"Recovery",f.callsign+" · "+std::to_string(f.count-f.lost)+" returning",id,&b.pos);
        const auto pt = [](const airwar::RoutePoint& v) { return Vec3{v.pos.x, v.pos.y, v.agl_m}; };
        const std::string load = (f.weapon.empty() ? std::string(airwar::FlightRoleName(f.role)) :
                                  f.weapon + " × " + std::to_string(f.weapons) + " each") +
                                  (f.arms ? "\nAnti-radar missiles " + std::to_string(f.arms) + (!f.arm_load.empty()?" · individual stations":f.arm_fit.empty()?"":" · "+f.arm_fit) : "");
        const auto group = Raid(p.id);
        FlightStart(p,fi);
        const double h = b.t_h;
        if (f.role==airwar::FlightRole::Missile && run.FlightDone(p,fi)) {
            for (int slot=1;slot<=f.count;++slot) {
                const auto child=id+"/member/"+std::to_string(slot);
                if (pos_.count(child) && (f.members.empty() || f.members[static_cast<std::size_t>(slot-1)]!=2))
                    State(h,child,pt(b),"Exited",0.,{},id,true);
            }
        }
        if (f.role != airwar::FlightRole::Missile) for (int slot = 1; slot <= f.count; ++slot) {
            const auto k = static_cast<std::size_t>(slot - 1);
            const int condition = k < f.members.size() ? f.members[k] : 0;
            if (condition == 2) continue;
            FlushMotion(id+"/member/"+std::to_string(slot),h);
            const char* status = f.aborted ? "Aborted" : run.FlightDone(p, fi) ? "Exited" : condition == 1 ? "Damaged" : "Airborne";
            Member(p, fi, slot, h, f.FlownAt(h, slot), status, condition == 1 ? "Damaged" : "");
        }
        const auto where = pt(b);
        const auto& result = run.out;
        std::size_t loss = losses;
        for (std::size_t j = events; j < run.events.size(); ++j) {
            const auto& ev = run.events[j];
            if (ev.kind == airwar::AirEvent::Kind::Loss && loss < result.losses.size())
                Down(p, result.losses[loss++], ev.t_h);
            if (ev.kind == airwar::AirEvent::Kind::ColumnFound)
                Event(ev.t_h, "reports", id, "Column sighted", p.name, ev.object_id, &ev.where);
        }
        while (loss < result.losses.size()) Down(p, result.losses[loss++], h);
        (void)damage;  // individual damage callbacks include repeat hits on the same target.
        for (std::size_t j = missiles; j < result.missiles_downed.size(); ++j)
            Event(h, "kills", id, "Missile intercepted", p.name, result.missiles_downed[j], &where, "missile");
        if (!released && f.released && !f.weapons)
            Event(h, "weapons", id, f.weapon.empty() ? "Release point · " + f.callsign : "Release · " + f.weapon,
                  load + "\n" + p.target_label, p.target_object, &where);
        const auto alive = std::max(0, f.count - f.lost);
        const auto status = alive == 0 ? "Lost" : f.aborted ? "Aborted" : run.FlightDone(p, fi) ? "Exited" : "Airborne";
        std::string info = p.name + "\n" + std::to_string(alive) + " remaining · " + b.tag + "\n" + load;
        if (f.damaged) info += "\nDamage reports in flight " + std::to_string(f.damaged);
        if (fi < run.fuel.size() && run.fuel[fi].capacity_kg > 0.0) info += "\n" + N(run.fuel[fi].left_kg) + " kg fuel";
        if (f.role==airwar::FlightRole::Missile && !alive && pos_.count(id+"/member/1")) return;
        State(h, id, where, status, double(alive) / std::max(1, f.count), info, group, true);
        if (run.FlightDone(p, fi)) Event(h, "sorties", id, std::string(status) + " · " + f.callsign, info, group, &where);
    }
    void Message(const airwar::C2Message& m, bool delivered) override {
        Awareness::Message(m, delivered);
        if (closed_ || m.flight < 0 || m.package_id < 0 || m.kind != airwar::C2Kind::InFlightReport) return;
        const auto id = Element(m.package_id, static_cast<std::size_t>(m.flight));
        const auto title = delivered ? "Report received" : m.lost ? "Report lost" : "Report sent";
        Event(delivered ? m.arrive_h : m.sent_h, "alerts", id, std::string(title) + " · " + m.to,
              m.from + " → " + m.to + "\n" + m.text + "\nCall " + N(m.id), "post/" + m.to, &m.where,
              delivered ? "received" : m.lost ? "lost" : "sent");
    }
    void Photo(const Package& p, std::size_t fi, const airwar::ObjectState& st, double h, bool home) override {
        const auto id = Element(p.id, fi);
        const auto& flight = p.flights[fi];
        const bool linked = flight.image_link && !home;
        const char* fit = flight.radar_photo ? "side-looking radar" : flight.image_link ? "TV / infrared pod" :
                          flight.oblique_photo ? "oblique photography" : "local reconnaissance";
        std::string detail = flight.callsign + " / " + flight.aircraft + " / " + fit;
        if (!home) {
            double height = 0.0;
            const auto at = airwar::FlightPositionAt(flight, h, &height);
            detail += "\n" + N(std::hypot(airwar::Dist2d(at, st.pos), height)) + " m slant range at report";
            detail += linked ? " / sent to ground" : " / film aboard";
        }
        Event(h, home ? "alerts" : "sightings", id, home ? "Photographs returned" :
              linked ? "Image downlinked - " + st.id : "Photographed - " + st.id,
              detail, st.id, home ? nullptr : &st.pos, home ? "returned" : "photo");
    }
    void Outcome(const Package& p, const airwar::PackageOutcome& result, double h) override {
        if (closed_) return;
        const auto id = Raid(p.id);
        for (const auto& op : result.opportunities) {
            if (op.flight < 0 || static_cast<std::size_t>(op.flight) >= p.flights.size()) continue;
            const Vec3 point{op.east_m, op.north_m, 0.0};
            Event(op.t_h, "sightings", Element(p.id, static_cast<std::size_t>(op.flight)),
                  "Ground contact · " + op.believed, op.act + " · " + op.why +
                  (op.reported_in_flight ? "\nIn-flight report requested" : ""), op.object,
                  result.played ? nullptr : &point, "opportunity");
        }
        if (!result.truth_applied) {
            for (const auto& x : result.damage) Hit(p, x, h, id);
            for (const auto& loss : result.losses) Down(p, loss, h);
            for (const auto& x : result.missiles_by)
                Event(h, "missiles", x.first, std::to_string(x.second) + " rounds expended", p.name, id);
        }
        for (const auto& note : result.notes) Event(h, "orders", id, p.name, note, p.target_object, &p.target_pos);
        Event(h, "sorties", id, "Package result · " + p.name,
              "Lost " + std::to_string(result.losses.size()) + " · damaged " + std::to_string(result.damaged) +
              (result.delivered ? " · delivered" : " · no delivery"), p.target_object, &p.target_pos);
    }

    template<class Project>
    void LocalRadio(Scene& sc, const airwar::AirRadio& air, const std::string& channel, const Project& project,
                    double offset, const command::Logged* report = nullptr) {
        const auto& scene = air.World().Scene();
        const auto emit = [&](int call, const std::string& listener, double t, const std::string& evidence, const std::string& dummy) {
            const auto* c = call >= 0 && static_cast<std::size_t>(call) < air.Calls().size() ?
                &air.Calls()[static_cast<std::size_t>(call)] : nullptr;
            const auto* node = c ? scene.FindNode(c->speaker_node) : nullptr;
            const auto* speaker = node ? scene.FindPlatform(node->platform_id) : nullptr;
            const auto* dummy_pos = c ? nullptr : air.ReviewPost(dummy);
            const auto* receiver = air.ReviewPost(listener);
            const auto* net = c ? scene.FindNet(c->net) : nullptr;
            const auto src = speaker ? project(speaker->position) : dummy_pos ? project(*dummy_pos) : Vec3{};
            const auto rx = receiver ? project(*receiver) : Vec3{};
            const auto who = c ? c->speaker : dummy;
            std::string dst = net ? net->name : "Broadcast";
            if (c && !c->flight.empty()) dst += " · flight " + c->flight;
            std::string words = c ? c->words : "Dummy traffic";
            if (c && c->dropped) words = "Dropped before transmission · " + words;
            const auto title = listener.empty() ? who + " → " + dst :
                (report ? "Written intercept · " : "Intercept · ") + listener + " ← " + who;
            const auto detail = evidence + (c ? "\nCall " + N(c->id) + " · " + c->language +
                (c->secure ? " · secure" : "") : "") + "\nOriginal · " + words;
            const auto sender = c ? sc.speakers.find(c->speaker_node) : sc.speakers.end();
            const auto aircraft = sender == sc.speakers.end() ? std::string() : sender->second;
            Signal(offset + t / 3600.0, listener.empty() ? "radio" : "intercepts", channel, aircraft, title, detail,
                   {who, speaker || dummy_pos ? &src : nullptr}, {dst, nullptr}, {listener, receiver ? &rx : nullptr},
                   c ? c->end_s - c->start_s : 1.0);
        };
        if (report) {
            emit(report->call, report->post, report->written_s, (report->understood ? "Written · " : "Traffic only · ") +
                 report->text + (report->wrong ? "\nDiffers from transmission" : "") + "\nBearing " + N(report->bearing_deg) + "°", {});
            return;
        }
        for (; sc.calls < air.Calls().size(); ++sc.calls) {
            const auto& c = air.Calls()[sc.calls];
            if (!c.by_signal) emit(c.id, {}, c.dropped ? c.said_s : c.start_s, airwar::CallKindId(c.kind), {});
        }
        for (; sc.heard < air.HeardLog().size(); ++sc.heard) {
            const auto& r = air.HeardLog()[sc.heard];
            emit(r.call, r.post, r.end_s, "Our receiver · " + N(r.margin_db) + " dB margin · reception only", {});
        }
        for (; sc.enemy < air.EnemyHeardLog().size(); ++sc.enemy) {
            const auto& r = air.EnemyHeardLog()[sc.enemy];
            emit(r.call, r.post, r.end_s, "Opponent receiver · " + N(r.margin_db) + " dB margin · reception only", r.dummy);
        }
    }
    template<class Project>
    void Spectrum(Scene& sc, ScenarioRunner& r, const std::string& channel, const Project& project, double h) {
        const auto post = project(r.UnitPosition());
        const auto station = channel + "/post";
        if (const auto* nets = r.Nets()) {
            for (const auto& net : r.Def().radio_data.nets) {
                const int level = nets->Jam(net.id, r.Time());
                auto& old = sc.links["net/" + net.id];
                if (old == level) continue;
                old = level;
                std::string by;
                Vec3 source;
                for (const auto& j : r.NetJammers()) {
                    const auto& d = j.schedule;
                    if (r.Time() < d.from_s || r.Time() >= d.to_s || d.nets.empty() || d.nets.front() != net.id ||
                        (d.strong ? 2 : 1) != level) continue;
                    by = j.source;
                    source = project(j.position);
                    break;
                }
                Signal(h, "jamming", station, {}, net.id + (level ? " net jammed" : " net clear"),
                       std::string(level == 2 ? "Strong" : level == 1 ? "Weak" : "Clear") +
                       " · net-wide result, not an individual receiver measurement",
                       {by.empty() ? (level ? "Unknown source" : "") : by, by.empty() ? nullptr : &source}, {channel + " · " + net.id, &post});
            }
        }
        if (!r.Em()) return;
        const auto& scene = r.Em()->World().Scene();
        for (const auto& j : scene.jammers) {
            const auto* p = scene.FindPlatform(j.platform_id);
            if (!p) continue;
            const bool on = j.on && p->alive && j.silent_until_s <= scene.time_s;
            const auto key = "jam/" + N(j.id);
            auto& was = sc.links[key];
            if (was == static_cast<int>(on)) continue;
            was = on;
            const auto src = project(p->position);
            const auto& def = scene.lib.jammers[static_cast<std::size_t>(j.def_index)];
            Signal(h, "jamming", station, {}, def.id + (on ? " transmitting" : " silent"),
                   p->name + " · " + def.name + "\nEmitter state only", {p->name, &src}, {});
        }
        for (const auto& radar : scene.radars) {
            const auto* p = scene.FindPlatform(radar.platform_id);
            if (!p) continue;
            const auto dst = project(p->position);
            const std::string name = p->name + " · " + scene.lib.radars[static_cast<std::size_t>(radar.def_index)].id;
            auto& power = sc.links["radar/" + N(radar.id)];
            if (power != static_cast<int>(radar.on)) {
                power = radar.on;
                Signal(h, "elint", station, {}, name + (power ? " on" : " off"), "Radar state", {name, &dst}, {});
            }
            double noise = radar.on_jam ? radar.jam_jn_db : -300.0;
            for (const auto& l : radar.last_looks) noise = std::max(noise, l.jn_db);
            int source = 0;
            if (radar.on && noise >= 0.0) {
                source = -1;
                if (radar.on_jam) source = radar.jam_jammer_id;
                else {
                    int count = 0;
                    const auto& rd = scene.lib.radars[static_cast<std::size_t>(radar.def_index)];
                    const auto* receiver = scene.FindEmitter(radar.emitter_id);
                    const double freq = receiver && receiver->freq_hz > 0.0 ? receiver->freq_hz : rd.emitter.waveform.freq_hz;
                    for (const auto& j : scene.jammers) {
                        if (!j.on || j.silent_until_s > scene.time_s || j.platform_id == p->id) continue;
                        const auto* carrier = scene.FindPlatform(j.platform_id);
                        const auto* tx = scene.FindEmitter(j.emitter_id);
                        if (!carrier || !carrier->alive || !tx) continue;
                        const auto& jd = scene.lib.jammers[static_cast<std::size_t>(j.def_index)];
                        if (jd.technique != em::JamTechnique::Spot && jd.technique != em::JamTechnique::Barrage) continue;
                        if (jd.NoiseWeight((carrier->position - p->position).Length()) <= 0.0) continue;
                        const auto& wave = jd.emitter.waveform;
                        const double centre = tx->freq_hz > 0.0 ? tx->freq_hz : wave.freq_hz;
                        if (em::JammerBandOverlap(centre, wave.bandwidth_hz, freq, rd.RxBandwidthHz()) <= 0.0) continue;
                        source = j.id;
                        ++count;
                    }
                    if (count != 1) source = -1;
                }
            }
            auto& last = sc.links["receiver/" + N(radar.id)];
            if (last == source) continue;
            last = source;
            const em::Platform* tx = nullptr;
            for (const auto& j : scene.jammers) if (j.id == source) tx = scene.FindPlatform(j.platform_id);
            const auto src = tx ? project(tx->position) : Vec3{};
            Signal(h, "jamming", station, {}, name + (source ? " · interference" : " · no measured interference"),
                   !source ? "No current look above the display threshold" :
                   N(noise) + " dB J/N" + (radar.on_jam ? " · tracking jammer" : tx ? " · sole in-band source" : " · aggregate"),
                   {tx ? tx->name : source ? "Unresolved" : "", tx ? &src : nullptr}, {name, &dst});
        }
        for (const auto& esm : scene.esm) {
            const auto* p = scene.FindPlatform(esm.platform_id);
            if (!p) continue;
            for (const auto& intercept : esm.intercepts) {
                const auto* e = scene.FindEmitter(intercept.debug_truth_emitter);
                const auto* tx = e ? scene.FindPlatform(e->platform_id) : nullptr;
                const auto key = std::make_pair(esm.id, intercept.debug_truth_emitter);
                // A contact can generate thousands of pulses. Keep the first observation per second and emitter.
                if (sc.pulses.count(key) && intercept.time_s < sc.pulses[key] + 1.0) continue;
                sc.pulses[key] = intercept.time_s;
                const auto src = tx ? project(tx->position) : Vec3{};
                const auto dst = project(p->position);
                Signal(h, "elint", station, {}, p->name + " received emitter",
                       N(intercept.freq_hz / 1e6) + " MHz · " + N(intercept.power_dbw) + " dBW · bearing " +
                       N(intercept.bearing_rad * 57.2957795) + "°", {tx ? tx->name : "Unresolved", tx ? &src : nullptr},
                       {}, {p->name, &dst});
            }
        }
    }
    // The campaign and both local runners use the same clock. Never call Step from an observer.
    void SceneStep(ScenarioRunner& runner, const std::string& channel, double offset_h = 0.0, bool force = false) {
        if (closed_) return;
        const double t = runner.Time();
        const double h = offset_h + t / 3600.0;
        auto& scene = scenes_[channel];
        if (t < scene.event_t) {
            scene = Scene{};
            if (channel == "Post") desk_ = 0;
        }
        Header("scenario", 0, 0.0, runner.Def().origin, offset_h);
        Observer(channel + "/post", "own", channel, "station");
        const LocalFrame src(runner.Def().origin), dst(origin_);
        const auto project = [&](const Vec3& p) { return dst.GeodeticToEnu(src.EnuToGeodetic(p)); };
        LocalContacts(runner, channel, project, offset_h);
        if (const auto* air = runner.AirRadio()) {
            if (scene.calls < air->Calls().size()) {
                for (const auto& f : runner.AllFlights().All()) for (const auto& slot : f.slots) {
                    if (slot.target < 0 || static_cast<std::size_t>(slot.target) >= runner.Def().targets.size()) continue;
                    const int node = air->NodeOf(f.id, slot.number);
                    const int n = runner.TargetWorldId(runner.Def().targets[static_cast<std::size_t>(slot.target)].id);
                    if (node > 0 && n >= 0) scene.speakers[node] = channel + "/a/" + std::to_string(n);
                }
            }
            LocalRadio(scene, *air, channel, project, offset_h);
        }
        std::map<std::pair<std::string, std::string>, int> dispensed;
        for (const auto& fx_event : runner.Fx().Since(scene.fx_cursor)) {
            scene.fx_cursor = fx_event.seq;
            // Keep the same start and end records as the Unreal presentation feed. Only the
            // world/engagement/EM models below actually supply intermediate position samples.
            using FxKind = fx::EventKind;
            const auto kind = fx_event.kind;
            if (kind==FxKind::GunPass) {
                const auto pos=project(fx_event.position);
                Event(offset_h+fx_event.t_s/3600.,"weapons",channel+"/launcher/"+fx_event.source,"Gun burst",
                      fx_event.weapon+" · "+N(fx_event.number)+" rounds",channel+"/a/"+N(fx_event.world_id),&pos,"AAA");
            }
            const bool launch = kind == FxKind::SamLaunch || kind == FxKind::MissileLaunch ||
                                kind == FxKind::ArmLaunch || kind == FxKind::AamLaunch ||
                                (kind == FxKind::WeaponRelease && fx_event.delivery != "jettison");
            const bool finish = kind == FxKind::SamEnd || kind == FxKind::MissileEnd ||
                                kind == FxKind::ArmBurst || kind == FxKind::AamEnd || kind == FxKind::WeaponImpact;
            if (launch || finish) {
                const auto& shot = fx_event;
                const bool air = kind == FxKind::AamLaunch || kind == FxKind::AamEnd;
                const bool arm = kind == FxKind::ArmLaunch || kind == FxKind::ArmBurst;
                const bool store = kind == FxKind::WeaponRelease || kind == FxKind::WeaponImpact;
                const bool own = kind == FxKind::MissileLaunch || kind == FxKind::MissileEnd;
                const std::string family = air ? "AAM" : arm ? "ARM" : store ? "Store" : "SAM";
                const auto aircraft = [&](int id, const std::string& callsign) {
                    if (id < 0 && !callsign.empty()) id = runner.TargetWorldId(callsign);
                    return id < 0 ? std::string{} : channel + "/a/" + std::to_string(id);
                };
                const auto src_id = air || arm || store ? aircraft(shot.world_id, shot.source) :
                    own ? channel + "/post" : channel + "/launcher/" + shot.source;
                const auto dst_id = air ? aircraft(shot.target_world_id, shot.target) : arm ? (shot.target.find('/')==std::string::npos?channel+"/post":channel+"/launcher/"+shot.target) :
                    store ? std::string{} : aircraft(own ? -1 : shot.world_id, shot.target);
                const auto start = project(shot.position);
                const auto aim = project(shot.aim);
                const std::string outcome = launch ? "" : store ? "impact" : fx::ToString(shot.end);
                const auto title = (shot.weapon.empty() ? family : shot.weapon) + (launch ? " · launched" : " · " + outcome);
                Event(offset_h + shot.t_s / 3600.0, "missiles", src_id, title,
                      shot.source + (shot.target.empty() ? "" : " → " + shot.target), dst_id, launch ? &start : &aim, family,
                      Quote(launch ? "launch" : "end") + "," + XYZ(start) + "," + XYZ(aim) + "," + Quote(shot.weapon) +
                      "," + Ms(offset_h + shot.end_t_s / 3600.0) + "," + Quote(channel) + "," + Quote(shot.source) +
                      "," + N(shot.number) + "," + Quote(outcome) + "," + Quote(shot.delivery));
                continue;
            }
            if (kind != FxKind::ChaffDrop && kind != FxKind::FlareDrop) continue;
            const bool chaff = fx_event.kind == fx::EventKind::ChaffDrop;
            const auto where = project(fx_event.position);
            Event(offset_h + fx_event.t_s / 3600.0, "countermeasures", channel + "/a/" + N(fx_event.world_id),
                  (chaff ? "Chaff × " : "Flares × ") + N(fx_event.number), fx_event.source, {}, &where, chaff ? "chaff" : "flares");
            ++dispensed[{fx_event.source, chaff ? "dispenses chaff" : "fires flares"}];
        }
        const auto& log = runner.Log().Entries();
        const auto first_log = scene.logs;
        for (; scene.logs < log.size(); ++scene.logs) {
            const auto& row = log[scene.logs];
            using Kind = DebriefEntry::Kind;
            if (row.kind == Kind::Scenario && (row.detail == "dispenses chaff" || row.detail == "fires flares")) {
                // No FX feed in some headless runs. The reaction log still proves a release, but not the number.
                auto& logged = dispensed[{row.what, row.detail}];
                if (logged > 0) { --logged; continue; }
                const int n = runner.TargetWorldId(row.what);
                if (n >= 0) {
                    const auto where = project(runner.TargetPosition(row.what));
                    Event(offset_h + row.time_s / 3600.0, "countermeasures", channel + "/a/" + std::to_string(n),
                          row.detail, row.what, {}, &where, row.detail == "fires flares" ? "flares" : "chaff");
                    continue;
                }
            }
            const bool weapon = row.kind == Kind::Launch || row.kind == Kind::Hit || row.kind == Kind::Miss;
            Event(offset_h + row.time_s / 3600.0, weapon ? "weapons" : "crew", channel,
                  row.what + " · " + ToString(row.kind), row.who + "\n" + row.detail);
        }
        const auto& radio = runner.RadioLog();
        const auto total = static_cast<std::size_t>(runner.RadioTotal());
        for (std::size_t k = std::max(scene.radio, total - radio.size()); k < total; ++k) {
            const auto& msg = radio[k + radio.size() - total];
            std::string audience;
            for (const auto& seat : msg.heard_by) audience += (audience.empty() ? "" : ", ") + seat;
            const auto post = project(runner.UnitPosition());
            Signal(offset_h + msg.time_s / 3600.0, "radio", channel + "/post", {}, msg.from + " · " + msg.net,
                   msg.text + "\nHeard at " + (msg.routed ? audience.empty() ? "no seat" : audience : "unspecified seats"),
                   {msg.from, nullptr}, {channel + " · " + msg.net, &post});
        }
        scene.radio = total;
        if (const auto* fight = runner.AirFight()) {
            for (; scene.shots < fight->Shots().size(); ++scene.shots) {
                const auto& shot = fight->Shots()[scene.shots];
                Event(offset_h + shot.t_s / 3600.0, "weapons", channel + "/a/" + std::to_string(runner.TargetWorldId(shot.shooter)),
                      shot.shooter + " · " + shot.weapon, "Against " + shot.target,
                      channel + "/a/" + std::to_string(runner.TargetWorldId(shot.target)));
            }
            for (; scene.kills < fight->Kills().size(); ++scene.kills) {
                const auto& kill = fight->Kills()[scene.kills];
                scene.down.insert(kill.target);
                Event(offset_h + kill.t_s / 3600.0, "kills", channel + "/a/" + std::to_string(runner.TargetWorldId(kill.target)),
                      kill.target + " down · " + kill.weapon, kill.by + " · " + kill.shooter,
                      channel + "/a/" + std::to_string(runner.TargetWorldId(kill.shooter)), nullptr, "scene");
            }
        }
        // Only simulator adjudications can close a track as destroyed. Crew claims, silence on a net,
        // a lost lock and an aircraft leaving the world are all insufficient. The air fight above owns
        // its own kill credit, including its more precise weapon name.
        const auto loss = [&](double when, const std::string& target, const std::string& by,
                              const std::string& weapon, const std::string& shooter) {
            const int n = runner.TargetWorldId(target);
            if (n < 0 || runner.TargetAlive(target) || !scene.down.insert(target).second) return;
            const auto id = channel + "/a/" + std::to_string(n);
            // A network hit is mirrored into the other runner. Keep one loss in the ledger.
            if (channel.rfind("Osa ", 0) == 0 && scenes_.count("Post") && scenes_.at("Post").down.count(target)) return;
            const auto at = project(runner.TargetPosition(target));
            Event(when, "kills", id, target + " down" + (weapon.empty() ? "" : " · " + weapon),
                  by, shooter, &at, "scene");
            force = true;
        };
        if (const auto* battery = runner.GetBatteryFire()) {
            for (const auto& sh : battery->Shooters()) {
                if (sh.external) continue;
                auto& prev = scene.inflight[sh.callsign];
                if (sh.hits == prev.first + 1 && !prev.second.empty()) {
                    const auto& def = runner.Def();
                    const auto& system = def.has_launcher_tuning ? def.launcher_tuning.system_id : def.tuning.system_id;
                    loss(h, prev.second, "Launcher " + sh.callsign, system, channel + "/launcher/" + sh.callsign);
                }
                prev.first = sh.hits;
                prev.second = sh.phase == BatteryFire::Phase::InFlight ? sh.target : "";
            }
        }
        for (auto i = first_log; i < log.size(); ++i) {
            const auto& row = log[i];
            const double when = offset_h + row.time_s / 3600.0;
            if (row.kind == DebriefEntry::Kind::Hit && row.detail.find("flies on") == std::string::npos) {
                loss(when, row.what, channel + " · " + row.who, runner.Console().system_id, channel + "/post");
            }
            if (row.kind != DebriefEntry::Kind::Scenario || !row.who.empty()) continue;
            if (row.detail == "flew into the ground") loss(when, row.what, "Terrain impact", {}, {});
            // ScenarioRunner::DestroyTarget records this adjudication separately from spoken reports.
            const std::string prefix = "destroyed by ";
            if (row.detail.rfind(prefix, 0) != 0 || scene.down.count(row.what)) continue;
            const auto by = row.detail.substr(prefix.size());
            if (by == "its own warhead") continue;
            if (channel == "Post" && runner.GetBatteryFire()) {
                bool external = false;
                for (const auto& peer : runner.GetBatteryFire()->Shooters())
                    if (peer.callsign == by && peer.external) external = true;
                if (external) continue;  // its own runner has the individual missile adjudication
            }
            const ScenarioNeighbour* site = nullptr;
            for (const auto& nb : runner.Neighbours()) if (nb.name == by) {
                if (site) { site = nullptr; break; }  // ambiguous attribution
                site = &nb;
            }
            std::string source, weapon;
            if (site) {
                weapon = site->system;
                const auto* waves = runner.Def().waves.get();
                if (waves && waves->has_damage && !site->fights) {
                    if (const auto* gun = waves->aaa.Gun(site->system)) {
                        weapon = gun->munition;
                        source = channel + "/gun/" + site->id;
                    } else if (const auto* m = waves->aaa.munitions.Resolve(site->system)) weapon = m->id;
                }
            }
            if (site && !site->fights && source.empty() && runner.Def().waves && runner.Def().waves->Defence(site->system))
                source = channel + "/ad/" + site->id;
            loss(when, row.what, by, weapon, source);
        }
        const auto& world = runner.GetWorld();
        const auto& events = runner.StepEvents();
        if (scene.event_t != t) { scene.events = 0; scene.event_t = t; }
        for (; scene.events < events.size(); ++scene.events) {
            const auto& ev = events[scene.events];
            const char* verbs[] = {"Launch", "Detonation", "Miss", "Self-destruct", "Ground impact", "Aircraft destroyed"};
            const auto tid = channel + "/a/" + std::to_string(ev.aircraft_id);
            const auto mid = channel + "/m/" + std::to_string(ev.missile_id);
            const bool hit = ev.type == EventType::AircraftDestroyed;
            if (hit && scene.targets.count(ev.aircraft_id)) scene.down.insert(scene.targets.at(ev.aircraft_id));
            const auto* plane = world.FindAircraft(ev.aircraft_id);
            Vec3 at = plane ? project(plane->position) : Vec3{};
            Event(offset_h + ev.time_s / 3600.0, hit ? "kills" : "missiles", hit ? tid : mid, verbs[static_cast<int>(ev.type)],
                  "World event · " + channel + " · missile " + std::to_string(ev.missile_id), hit ? mid : tid, hit && plane ? &at : nullptr, hit ? "scene" : "");
            force = true;
        }
        if (!force && t + 1e-8 < scene.next) return;
        Spectrum(scene, runner, channel, project, h);
        scene.next = t + 0.20;
        std::set<std::string> active;
        const auto unit = [&](const std::string& key, const std::string& layer, const char* side, const std::string& label,
                              const Vec3& p, const std::string& status, const std::string& info,
                              const EngagementTuning* tuning = nullptr, const std::string& system = {}, double radius_m = 0.0) {
            const auto id = channel + "/" + key;
            Name(id, layer, side, label, layer, channel, system, radius_m, tuning);
            active.insert(id);
            State(h, id, project(p), status, status == "Destroyed" ? 0.0 : 1.0, info, channel, true);
        };
        for (const auto& target : runner.Def().targets) {
            const int id = runner.TargetWorldId(target.id);
            if (id < 0) continue;
            scene.targets.emplace(id, target.id);
            if (scene.down.count(target.id) && scene.active.count(channel + "/a/" + std::to_string(id))) {
                const auto key = channel + "/a/" + std::to_string(id);
                State(h, key, project(runner.TargetPosition(target.id)), "Destroyed", 0.0);
                scene.active.erase(key);
            }
        }
        for (const auto& a : world.AircraftList()) {
            if (!a.alive) continue;
            const auto found = scene.targets.find(a.id);
            const std::string key = found == scene.targets.end() ? a.name : found->second;
            const auto& defs = runner.Def().targets;
            const auto it = std::find_if(defs.begin(), defs.end(), [&](const auto& target) { return target.id == key; });
            const bool weapon = it != defs.end() && it->weapon;
            const char* side = it == defs.end() ? "scene" : it->friendly ? "own" : "enemy";
            // Preserve tactical pilot demands without writing back into the runner.
            if (!weapon && !a.line_driven) {
                const auto aircraft=channel+"/a/"+std::to_string(a.id);
                auto& prior=live_orders_[aircraft];
                if (prior.last<0.) {
                    std::vector<Vec3> plan{project(it==defs.end()?a.position:it->start)};
                    for (const auto& point:it==defs.end()?a.waypoints:it->waypoints) plan.push_back(project(point));
                    Navigation(h,aircraft,"Filed","",plan);
                }
                const auto& cmd=a.demand;
                const bool heading=cmd.active && cmd.by_heading;
                const auto text=heading?"Heading order · 10 s projection":cmd.active?"Pilot steering point":
                    a.next_waypoint<a.waypoints.size()?"Waypoint navigation":"Continue · 10 s projection";
                const Vec3 ahead{std::sin(cmd.heading_rad),std::cos(cmd.heading_rad),0.};
                const auto point=heading?a.position+ahead*(10.*a.velocity.HorizontalLength()):cmd.active?cmd.point:
                    a.next_waypoint<a.waypoints.size()?a.waypoints[a.next_waypoint]:a.position+a.velocity*10.;
                if (prior.Changed(h,point,text,a.next_waypoint)) {
                    std::vector<Vec3> path{project(point)};
                    for (auto k=a.next_waypoint+(cmd.active?0u:1u);k<a.waypoints.size();++k)
                        path.push_back(project(a.waypoints[k]));
                    Navigation(h,aircraft,text,"",path);
                }
            }
            const auto* damage = weapon || it == defs.end() ? nullptr : runner.TargetDamage(key);
            const bool damaged = damage && damage->level != DamageLevel::None && damage->level != DamageLevel::Destroyed;
            std::string info = N(a.velocity.Length()) + " m/s · " + a.type + " · " + a.name;
            if (damaged) {
                const auto level = damage->level;
                const std::string severity = level == DamageLevel::Heavy ? "Heavy" : level == DamageLevel::Moderate ? "Moderate" : "Light";
                info += "\n" + severity + " damage";
                if (scene.severity[a.id] != level) {
                    const auto at = project(a.position);
                    Event(h, "damage", channel + "/a/" + std::to_string(a.id), severity + " damage · " + key,
                          damage->by.empty() ? "Cause unresolved" : "Credited to " + damage->by, {}, &at, "aircraft");
                    scene.severity[a.id] = level;
                }
            }
            unit("a/" + std::to_string(a.id), weapon ? "missiles" : "localAir", side, key, a.position,
                 damaged ? "Damaged" : "Flying", info);
        }
        const auto& def = runner.Def();
        const auto* launcher = def.has_launcher_tuning ? &def.launcher_tuning : &def.tuning;
        for (const auto* battery : {runner.GetBatteryFire(), runner.NeighbourFire()}) {
            if (!battery) continue;
            for (const auto& shot : battery->Shooters()) {
                const std::string key = "launcher/" + shot.callsign;
                unit(key, "vehicles", "own", shot.callsign, shot.position, shot.deployed ? "Deployed" : "Mobile",
                     std::to_string(shot.missiles) + " rounds · " + std::to_string(shot.launches) + " fired · " + shot.target, launcher);
                auto& seen = scene.launches[key];
                if (shot.launches > seen) Event(h, "missiles", channel + "/" + key,
                    std::to_string(shot.launches - seen) + " rounds launched", shot.target,
                    channel + "/a/" + std::to_string(runner.TargetWorldId(shot.target)), nullptr, "SAM");
                seen = shot.launches;
            }
        }
        for (const auto& m : world.MissileList()) if (m.Active()) {
            unit("m/" + std::to_string(m.id), "missiles", "scene", "Missile " + std::to_string(m.id), m.position,
                 "In flight", "Target " + std::to_string(m.target_id) + " · " + N(m.velocity.Length()) + " m/s");
        }
        for (const auto& m : runner.ArmsInFlight()) {
            unit("arm/" + std::to_string(m.id), "missiles", "enemy", m.name, m.position, "In flight", m.carrier);
        }
        for (const auto& m : runner.MissilesInFlight()) {
            unit("sam/" + std::to_string(m.number) + "/" + N(m.launch_t_s * 1000.0), "missiles", "own", "SAM " + std::to_string(m.number),
                 m.position, "In flight", N(m.velocity.Length()) + " m/s");
        }
        if (const auto* battery = runner.GetBattery()) {
            for (const auto& v : battery->Vehicles())
                unit("v/" + v.def.id, "vehicles", "own", v.def.callsign.empty() ? v.def.id : v.def.callsign,
                     v.position, v.deployed ? "Deployed" : v.speed_mps > 0.1 ? "Moving" : "Halted",
                     v.def.id + " · " + N(v.speed_mps * 3.6) + " km/h\nStock " + N(v.stock) + " · fuel " + N(v.fuel_l) + " L",
                     v.def.kind == BatteryVehicleKind::Launcher ? launcher : nullptr);
        }
        for (const auto& m : runner.MoversInView())
            unit("road/" + std::to_string(m.id), "vehicles", m.enemy ? "enemy" : "own", m.model, m.position,
                 m.moving ? "Moving" : "Halted", m.mover + " · " + m.kind);
        if (def.waves) {
            for (const auto& nb : runner.Neighbours()) {
                if (nb.fights) continue;  // represented by its individual launchers
                const auto* gun = def.waves->has_damage ? def.waves->aaa.Gun(nb.system) : nullptr;
                const auto* site = def.waves->Defence(nb.system);
                if (!gun && !site) continue;
                const double radius_m = nb.radius_m > 0.0 ? nb.radius_m : site ? site->radius_m : 0.0;
                unit((gun ? "gun/" : "ad/") + nb.id, "defence", "own", nb.name.empty() ? nb.id : nb.name,
                     runner.GroundEnu(nb.position.x, nb.position.y), "Deployed",
                     nb.id + " · " + nb.system + (gun ? " · " + gun->fire_control : ""), nullptr, nb.system, radius_m);
            }
        }
        for (const auto& row:runner.LiveBatteries()) {
            const auto& b=row.second;
            for (std::size_t k=0;k<b.equipment.parts.size();++k) {
                const auto& part=b.equipment.parts[k];
                const auto at=b.At(k);
                unit("launcher/"+part.id,"vehicles","own",part.id,runner.GroundEnu(at.x,at.y),
                     part.disabled?"Disabled":"Deployed",part.role+" · "+N(part.fired)+" fired · "+N(part.loaded)+" ready",
                     nullptr,part.model);
            }
        }
        unit("post", "vehicles", "own", channel, runner.UnitPosition(), "Station", "Session reference", &def.tuning);
        for (const auto& id : scene.active) if (!active.count(id)) State(h, id, pos_[id], "Exited", 0.0);
        scene.active = std::move(active);
        Mark(h);
    }
    void WorldStep(const World& world) {
        if (closed_) return;
        const double h = world.Time() / 3600.0;
        Header("scenario", 0, 0.0, world.Frame().Origin(), h);
        auto& scene = scenes_["World"];
        if (world.Time() < scene.next && world.Events().empty()) return;
        scene.next = world.Time() + 0.2;
        for (const auto& a : world.AircraftList()) {
            const auto key = "World/a/" + std::to_string(a.id);
            Name(key, "localAir", "scene", a.name, a.type);
            State(h, key, a.position, a.alive ? "Flying" : "Destroyed", a.alive ? 1.0 : 0.0, N(a.velocity.Length()) + " m/s", {}, true);
        }
        for (const auto& m : world.MissileList()) {
            const auto key = "World/m/" + std::to_string(m.id);
            Name(key, "missiles", "scene", "Missile " + std::to_string(m.id), "missile");
            State(h, key, m.position, m.Active() ? "In flight" : "Exited", m.Active() ? 1.0 : 0.0, N(m.velocity.Length()) + " m/s", {}, true);
        }
        for (const auto& e : world.Events()) {
            if (e.time_s <= scene.event_t) continue;
            const bool kill = e.type == EventType::AircraftDestroyed;
            const auto tid = "World/a/" + std::to_string(e.aircraft_id);
            const auto mid = "World/m/" + std::to_string(e.missile_id);
            const char* verbs[] = {"Launch", "Detonation", "Miss", "Self-destruct", "Ground impact", "Aircraft destroyed"};
            Event(e.time_s / 3600.0, kill ? "kills" : "missiles", kill ? tid : mid,
                  verbs[static_cast<int>(e.type)], "World", kill ? mid : tid, nullptr, kill ? "scene" : "");
        }
        scene.event_t = world.Time();
        Mark(h);
    }
    void SessionStep(campaign::MissionSession& session, bool force = false) {
        const double offset = session.Packages() ? session.Packages()->HourOf(0.0) : 0.0;
        SceneStep(session.Runner(), "Post", offset, force);
        PostMaps(session, force);
        const auto& planes = session.Sorties().Planes();
        live_line_ = !planes.empty();
        const double h = offset + session.Runner().Time()/3600.;
        if (live_line_ && (force || h >= next_line_h_)) {
            next_line_h_ = h + 1./3600.;
            const LocalFrame src(session.Runner().Def().origin), dst(origin_);
            const char* phases[] = {"Ready","Taxi out","Takeoff","Climb","Hold","Form up","CAP","Intercept","Support",
                "Return","Stack","Final","Emergency","Rollout","Taxi in","Repair","Refuel","Rearm","Lift","Ferry","Descend","Unload","Lost"};
            const char* orders[] = {"Reserve","CAP","Scramble","Support","Inspection","Tanker","Dispersal"};
            using Phase = campaign::SortiePhase;
            for (const auto& s : planes) {
                if (s.fleet < 0 || static_cast<std::size_t>(s.fleet)>=wings_.size()) continue;
                auto& w = wings_[static_cast<std::size_t>(s.fleet)];
                if (w.lost) continue;
                if (s.phase==Phase::Lost) {
                    // LineAction uses the coarser strategic clock. Use the first
                    // observed session loss for a moving tail, never backdate it
                    // through recorded patrol positions.
                    const auto* war=session.MutableCampaign();
                    if (war && line_phase_.count(s.fleet)) {
                        auto lost=war->Supply().Rear().Fleet()[static_cast<std::size_t>(s.fleet)];
                        if (lost.duty==Duty::Lost) {
                            lost.loss_h=h;
                            const auto point=dst.GeodeticToEnu(src.EnuToGeodetic(s.position));
                            Aircraft(static_cast<std::size_t>(s.fleet),lost,h,&point);
                        }
                    }
                    continue;
                }
                const auto id = Wing(static_cast<std::size_t>(s.fleet));
                if (s.phase==Phase::Ready) {
                    live_orders_.erase(id);
                    if (line_phase_.erase(s.fleet) && w.field<places_.size())
                        State(h,id,places_[w.field],"Ready",1.,s.field,s.field);
                    continue;
                }
                const auto at = dst.GeodeticToEnu(src.EnuToGeodetic(s.position));
                const std::string phase = phases[static_cast<int>(s.phase)];
                const std::string role = orders[static_cast<int>(s.order)];
                const std::string detail = s.Flight()+" · "+role+" · "+s.field+"\n"+s.reason+
                    "\nFuel "+Pct(s.fuel)+" · stores "+Pct(s.stores)+" · "+N(s.velocity.Length())+" m/s";
                auto& order=live_orders_[id];
                const auto project=[&](Vec3 v){return dst.GeodeticToEnu(src.EnuToGeodetic(v));};
                const auto home=w.field<places_.size()?places_[w.field]:at;
                const auto task=project(s.task);
                if (order.last<0.) Navigation(h,id,"Filed","",{at,task,home});
                const bool recovery=s.phase==Phase::Return || s.phase==Phase::Stack || s.phase==Phase::Final ||
                    s.phase==Phase::Emergency || s.route.leg==campaign::RemoteLeg::Recover;
                const auto goal=s.route.bypass?project(s.route.waypoint):recovery?home:
                    s.crew.memory_s>0. && s.crew.aim.LengthSquared()>0.?project(s.crew.aim):task;
                const auto decision=phase+" · "+(s.reason.empty()?role:s.reason);
                if (order.Changed(h,goal,decision,static_cast<std::size_t>(s.leg))) {
                    std::vector<Vec3> path{goal};
                    if (!recovery && s.route.bypass) path.push_back(task);
                    if ((home-goal).LengthSquared()>1.) path.push_back(home);
                    Navigation(h,id,decision,"",path);
                }
                auto& prior = line_phase_[s.fleet];
                if (prior!=phase) {
                    const bool service = s.phase==Phase::Repair || s.phase==Phase::Refuel || s.phase==Phase::Rearm;
                    Event(h,service?"service":"sorties",id,(role==phase ? phase : role+" · "+phase)+" · "+s.Tail(),detail,s.field,&at);
                    prior=phase;
                }
                State(h,id,at,phase,1.,detail,s.field,true);
            }
        }
        if (const auto* air = session.Runner().AirRadio()) {
            const LocalFrame src(session.Runner().Def().origin), dst(origin_);
            const auto project = [&](const Vec3& p) { return dst.GeodeticToEnu(src.EnuToGeodetic(p)); };
            const auto& reports = session.Desk().Log();
            while (desk_ < reports.size()) LocalRadio(scenes_["Post"], *air, "Post", project, offset, &reports[desk_++]);
        }
        if (session.Osa()) SceneStep(*session.Osa(), "Osa " + session.OsaCallsign(), offset, force);
    }
};
}  // namespace review
}  // namespace simcore
