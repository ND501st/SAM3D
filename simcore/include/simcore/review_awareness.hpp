// Offline diagnostics only. Never consulted by an officer or the player's instruments.
// Append-only UTF-8 records. All coordinates are theatre ENU metres, all times game milliseconds.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "simcore/air_war/campaign.hpp"
#include "simcore/campaign/mission_session.hpp"

namespace simcore {
namespace review {

inline std::string Quote(const std::string& s) {
    std::string out = "\"";
    for (const unsigned char ch : s) {
        if (ch == '"' || ch == '\\') out += '\\';
        if (ch == '\n') out += "\\n";
        else if (ch == '\t') out += "\\t";
        else if (ch >= 32) out += static_cast<char>(ch);
    }
    return out + '"';
}
inline std::string N(double v) { return std::to_string(std::llround(v)); }
inline std::string Pct(double v) { return N(100.0 * v) + "%"; }
inline std::string Ms(double h) { return N(3600000.0 * h); }
inline std::string XYZ(const Vec3& p) { return std::to_string(p.x) + "," + std::to_string(p.y) + "," + std::to_string(p.z); }
inline std::string Wing(std::size_t k) { return "tail/" + std::to_string(k + 1); }
inline std::string Raid(int id) { return "raid/" + std::to_string(id); }
inline std::string Element(int id, std::size_t i) { return Raid(id) + "/" + std::to_string(i + 1); }

class Awareness : public airwar::ReviewObserver {
protected:
    using War = airwar::AirCampaign;
    using Package = airwar::Package;
    bool closed_ = false;
    double start_h_ = 0.0;
    std::map<std::string, std::string> paths_;
    virtual void Row(const std::string&) = 0;
    static std::string Layer(airwar::ObjectKind k) {
        using K = airwar::ObjectKind;
        if (airwar::IsColumn(k)) return "freight";
        if (k == K::Airfield) return "fields";
        if (k == K::SamSite || k == K::Aaa || k == K::EwRadar) return "defence";
        if (k == K::Troops) return "army";
        if (k == K::Depot || k == K::MaterialsDepot || k == K::Port || k == K::RailJunction) return "depots";
        if (k == K::Headquarters || k == K::CommandPost) return "command";
        return "civil";
    }
    // Contact identifiers are local to a picture. Only objective review uses the subject join.
    struct ContactRecord {
        std::size_t serial = 0;
        std::string signature;
    };
    std::map<std::string, ContactRecord> contacts_;
    std::set<std::string> intel_keys_, collected_;
    bool staff_started_ = false;

    void ContactAt(double h, const std::string& key, const std::string& by, const std::string& subject,
                   const std::string& layer, const std::string& side, const std::string& label, const std::string& source,
                   double observed, const std::string& state, const Vec3* p, double sigma, double confidence,
                   const std::string& detail, const std::string& scope, const std::string& observer = {},
                   const std::string& sensor = {}, double bearing = 0.0) {
        auto& track = contacts_[key];
        if (!track.serial) track.serial = contacts_.size();
        const auto value = Quote(subject) + "," + Quote(layer) + "," + Quote(side) + "," + Quote(label) + "," +
            Quote(source) + "," + Ms(observed) + "," + Quote(state) + "," + (p ? XYZ(*p) : "null,null,null") + "," +
            N(sigma) + "," + N(1000.0 * confidence) + "," + Quote(detail) + "," + Quote(scope) + "," + Quote(observer) +
            (sensor.empty() ? "" : "," + Quote(sensor) + (p ? "" : "," + N(bearing * 1000.0)));
        if (value == track.signature) return;
        track.signature = value;
        Row("\"k\"," + Ms(h) + "," + Quote(by) + "," + std::to_string(track.serial) + "," + value);
    }
    void Lose(double h, const std::string& key) {
        auto& track = contacts_.at(key);
        if (track.signature.empty()) return;
        track.signature.clear();
        Row("\"l\"," + Ms(h) + "," + std::to_string(track.serial));
    }
    void Observation(const airwar::IntelReport& r) {
        if (r.observed_h < start_h_ || r.object_id.empty() || r.ghost) return;
        const auto info = Quote(r.object_id) + "," + Quote(airwar::IntelSourceName(r.source)) + "," + XYZ(r.pos);
        const auto row = "\"q\"," + Ms(r.observed_h) + "," + info;
        if (collected_.insert(row).second) Row(row);
    }
    void Staff(const War& game, double h, const std::vector<airwar::IntelReport>& arrived) override {
        if (closed_) return;
        const auto& picture = game.Intel();
        for (const auto& r : arrived) Observation(r);
        for (const auto& r : picture.pending) Observation(r);
        std::set<std::string> live;
        for (const auto& e : picture.entries) {
            const auto key = "intel/" + e.key;
            live.insert(key);
            std::string detail = std::string(airwar::ObjectKindName(e.kind)) + " · estimated function " + Pct(e.function);
            if (!e.system.empty()) detail += "\nAssessed system " + e.system;
            if (e.threat_radius_m > 0.0) detail += "\nAssessed radius " + N(e.threat_radius_m) + " m";
            if (e.suspected_decoy > 0.0) detail += "\nDecoy suspicion " + Pct(e.suspected_decoy);
            if (e.claimed_destroyed_h >= 0.0) detail += "\nDestruction claimed";
            ContactAt(h, key, "enemy", e.object_id, Layer(e.kind), "own", e.label,
                      airwar::IntelSourceName(e.source), e.observed_h,
                      e.source == airwar::IntelSource::Prior ? "Prior" : "Reported",
                      &e.pos, e.sigma_m, e.exists, detail, "staff");
        }
        for (const auto& key : intel_keys_) if (!live.count(key)) Lose(h, key);
        intel_keys_.swap(live);

        if (const auto* ground = game.Ground()) {
            const auto& line = game.FrontLine();
            for (bool ours : {true, false}) {
                const auto& book = ground->Picture(ours ? groundwar::Side::Ours : groundwar::Side::Enemy);
                const std::string side = ours ? "own" : "enemy";
                const auto key = "front/" + side;
                if (!staff_started_ || paths_[key] != Ms(book.line_observed_h)) {
                    paths_[key] = Ms(book.line_observed_h);
                    std::string points;
                    for (std::size_t i = 0; i < book.line_m.size() && i < line.StationCount(); ++i) {
                        const double along = line.StationAlong(i);
                        const auto p = line.PointAt(along) + line.InwardNormal(along) * book.line_m[i];
                        if (!points.empty()) points += ',';
                        points += N(p.x) + "," + N(p.y);
                    }
                    const double when = staff_started_ ? book.line_observed_h + ground->Data().tables.picture.own_delay_h : h;
                    Row("\"b\"," + Ms(when) + "," + Quote(side) + ",[" + points + "]," + Ms(book.line_observed_h));
                }
                if (!staff_started_) for (std::size_t i = 0; i < book.units.size(); ++i) GroundReport(game, h, ours, i);
            }
        }
        if (!staff_started_) for (const auto& raid : game.ObservedRaids()) Warning(raid, h);
        Commands(game);
        for (const auto& s : game.C2().Sightings()) {
            if (s.post < 0 || static_cast<std::size_t>(s.post) >= game.C2().Posts().size()) continue;
            const auto& post = game.C2().Posts()[static_cast<std::size_t>(s.post)];
            const auto owner = "post/" + post.id;
            ContactAt(std::max(start_h_, s.observed_h), owner + "/fac/" + s.object_id, "enemy", s.object_id, "army",
                      "own", "Troops", post.id, s.observed_h, "Detected", &s.pos, s.sigma_m, -1,
                      "Forward air controller", "local", owner);
        }
        staff_started_ = true;
    }
    void GroundReport(const War& game, double h, bool ours, std::size_t i) override {
        if (closed_) return;
        using Side = groundwar::Side;
        const auto& ground = *game.Ground();
        const auto& line = game.FrontLine();
        const auto& book = ground.Picture(ours ? Side::Ours : Side::Enemy);
        const auto& b = book.units[i];
        if (b.source == groundwar::PictureSource::None) return;
        const auto& f = ground.Formations()[i];
        const std::string side = ours ? "own" : "enemy";
        std::string info = "Estimated strength " + Pct(b.fraction) + " · " + groundwar::PostureName(b.posture);
        if (b.out) info += " · out of action";
        // A sector is the finest location in this report. No formation coordinates or exact unit strengths.
        Vec3 point;
        std::size_t count = 0;
        if (b.sector >= 0 && static_cast<std::size_t>(b.sector) < line.SectorCount()) {
            for (std::size_t j = 0; j < book.line_m.size() && j < line.StationCount(); ++j) {
                const double along = line.StationAlong(j);
                if (line.SectorAt(along) != b.sector) continue;
                point = point + line.PointAt(along) + line.InwardNormal(along) * book.line_m[j];
                ++count;
            }
            if (count) point = point * (1.0 / static_cast<double>(count));
            info += "\n" + line.Sector(static_cast<std::size_t>(b.sector)).id + " · sector only";
        }
        if (!count) info += "\nPosition unreported";
        const auto id = "force/" + f.unit.id;
        ContactAt(h, side + "/" + id, side, id, "formations", f.unit.side == Side::Ours ? "own" : "enemy",
                  f.name, groundwar::PictureSourceName(b.source), b.observed_h,
                  f.unit.side == book.side ? "Own return" : b.source == groundwar::PictureSource::Prior ? "Prior" : "Reported",
                  count ? &point : nullptr, -1, -1, info, "staff");
    }
    void Warning(const airwar::ObservedRaid& raid, double h) override {
        if (closed_) return;
        const auto id = Raid(raid.package);
        const auto label = (raid.aircraft ? std::to_string(raid.aircraft) + " aircraft" : std::string("Missile raid")) +
                           " via " + raid.entry;
        // An aborted package can close before its planned time over target.
        // Its historical report cannot be observed later than receipt.
        ContactAt(h, "warning/" + id, "own", id, raid.aircraft ? "air" : "missiles", "enemy", label, "Warning net",
                  std::min(raid.h, h), "Raid report", &raid.target_pos, -1, -1,
                  "Raid towards " + raid.target + "\nReported down " + std::to_string(raid.lost) + " · historical raid", "staff");
    }
    void Coverage(const Package& p, std::size_t fi, const airwar::TheatreObject& site, const airwar::RoutePoint& a,
                  const airwar::RoutePoint& b, double lo, double hi) override {
        if (closed_) return;
        const auto t = [&](double u) { return Ms(a.t_h + (b.t_h - a.t_h) * u); };
        const auto pt = [&](double u) {
            const Vec3 at = a.pos + (b.pos - a.pos) * u;
            return XYZ({at.x, at.y, a.agl_m + (b.agl_m - a.agl_m) * u});
        };
        Row("\"i\"," + t(lo) + "," + t(hi) + "," + Quote(Element(p.id, fi)) + "," + Quote(site.id) + "," +
            pt(lo) + "," + pt(hi));
    }


    std::size_t sit_cursor_ = 0;
    std::set<std::string> observers_;
    void Observer(const std::string& id, const std::string& side, const std::string& label,
                  const std::string& kind, const std::string& parent = {}) {
        if (observers_.insert(id).second)
            Row("\"v\"," + Quote(id) + "," + Quote(side) + "," + Quote(label) + "," + Quote(kind) + "," + Quote(parent));
    }
    void Commands(const War& game) {
        const auto* g = game.Ground();
        if (!g) return;
        if (!staff_started_) {
            const auto& commanders = g->Commanders();
            for (const auto& officer : commanders) {
                const std::string side = officer.side == groundwar::Side::Ours ? "own" : "enemy";
                const auto id = officer.formation < 0 ? "hq/" + side + "/" + officer.unit : "force/" + officer.unit;
                std::string parent;
                if (officer.senior >= 0 && !officer.top) {
                    const auto& superior = commanders[static_cast<std::size_t>(officer.senior)];
                    parent = superior.formation < 0 ? "hq/" + side + "/" + superior.unit : "force/" + superior.unit;
                }
                Observer(id, side, officer.kind + " · " + officer.unit + " · " + officer.Title(),
                         officer.formation < 0 ? "army" : "formation", parent);
            }
        }
        const auto& line = game.FrontLine();
        const auto& reports = g->SitReports();
        for (; sit_cursor_ < reports.size(); ++sit_cursor_) {
            const auto& r = reports[sit_cursor_];
            if (r.formation < 0) continue;
            const auto& f = g->Formations()[static_cast<std::size_t>(r.formation)];
            const auto owner = "force/" + f.unit.id;
            for (std::size_t i = 0; i < r.axes_count; ++i) {
                const auto& ax = g->SitAxes()[r.axes_first + i];
                const auto& axis = g->Axes()[static_cast<std::size_t>(ax.axis)];
                const auto p = line.PointAt(axis.along_m) + line.InwardNormal(axis.along_m) * ax.depth_m;
                const auto key = owner + "/axis/" + axis.id;
                if (ax.enemy_n <= 0) {
                    if (contacts_.count(key)) Lose(r.h, key);
                    continue;
                }
                ContactAt(r.h, key, "own", {}, "formations", "enemy", "Opposition · " + axis.name,
                          f.name, r.h, "Reported", &p, -1, -1, std::to_string(ax.enemy_n) +
                          " formations · mean strength " + Pct(ax.enemy_fraction) + "\nAxis estimate",
                          "local", owner);
            }
        }
    }
    void Message(const airwar::C2Message& msg, bool delivered) override {
        if (closed_ || msg.what.empty() || msg.sigma_m <= 0.0) return;
        using Kind = airwar::C2Kind;
        if (msg.kind != Kind::InFlightReport && msg.kind != Kind::Request && msg.kind != Kind::DebriefReport) return;
        const bool flight = !delivered && msg.package_id >= 0 && msg.flight >= 0 && msg.kind != Kind::Request;
        const auto owner = flight ? Element(msg.package_id, static_cast<std::size_t>(msg.flight)) :
                           "post/" + (delivered ? msg.to : msg.from);
        const auto h = delivered ? msg.arrive_h : msg.sent_h;
        const auto key = owner + "/msg/" + (msg.object_id.empty() ? std::to_string(msg.id) : msg.object_id);
        ContactAt(h, key, "enemy", msg.object_id, Layer(msg.object_kind), "own", msg.what, msg.from, msg.observed_h,
                  "Reported", &msg.where, msg.sigma_m, -1, airwar::C2KindName(msg.kind), "local", owner);
    }

    // Field contacts have independent lifetimes per observer and sensor. Eligibility and identification are
    // evaluated on every step even between movement samples. Never backfill a position from a later fix.
    std::map<std::string, std::set<std::string>> scopes_;
    std::map<std::string, std::pair<double, std::string>> samples_;
    template<class Project>
    void LocalContacts(const ScenarioRunner& r, const std::string& channel, const Project& project, double offset) {
        const double t = r.Time(), h = offset + t / 3600.0;
        auto& previous = scopes_[channel];
        std::set<std::string> current;
        const auto aircraft = [&](const std::string& id) {
            const int n = r.TargetWorldId(id);
            return n < 0 ? std::string() : channel + "/a/" + std::to_string(n);
        };
        const auto plot = [&](const std::string& owner, bool ours, const std::string& subject, const std::string& key,
                              const std::string& layer, const std::string& label, const std::string& source,
                              const Vec3& p, double seen, const std::string& state, double sigma, double confidence,
                              const std::string& side, const std::string& info, const std::string& sensor = {},
                              bool ranged = true, double bearing = 0.0) {
            const auto unique = owner + "/" + source + "/" + key;
            current.insert(unique);
            auto& sample = samples_[unique];
            const auto signature = state + label + sensor + (ranged ? "range" : "bearing");
            if (previous.count(unique) && sample.first > t && sample.second == signature) return;
            sample = {t + 0.2, signature};
            const auto at = project(p);
            ContactAt(h, unique, ours ? "own" : "enemy", subject, layer, side, label, source, offset + seen / 3600.0,
                      state, ranged ? &at : nullptr, sigma, confidence, info, "local", owner, sensor, bearing);
        };
        const auto station = channel + "/post";
        for (const auto& mark : r.CommanderPictureNow()) {
            const bool known = mark.type == 1 || mark.type == 8;
            plot(station, true, aircraft(mark.target_id), mark.target_id, "localAir", "Plot " + std::to_string(mark.number),
                 channel + " command board", mark.position, mark.time_s, known ? "Identified" : "Detected", -1, -1,
                 mark.type == 1 ? "own" : mark.type == 8 ? "enemy" : "scene",
                 "Board code " + std::to_string(mark.Code()) + " · reported height " + N(mark.height_hm * 100.0) + " m");
        }
        const auto& set = r.Engagement();
        const auto indicate = [&](const std::string& id, const std::string& source, const std::string& sensor,
                                  double heading, double elevation, double distance, const std::string& detail) {
            const double bearing = set.IndicatedToTrueDeg(heading);
            const double az = DegToRad(bearing), el = DegToRad(elevation);
            const double range = distance * std::cos(el);
            const auto p = r.UnitPosition() + Vec3{range * std::sin(az), range * std::cos(az), distance * std::sin(el)};
            const bool known = set.KnownFriend(id);
            const auto reading = distance > 0 ? "Indicated range " + N(distance) + " m" : "Bearing only";
            plot(station, true, aircraft(id), id, "localAir", known ? "Friendly return" :
                 sensor == "optic" ? "TV track" : "Radar return", channel + " · " + source, p, t,
                 known ? "Identified" : "Detected", -1, -1, known ? "own" : "scene",
                 detail + "\n" + reading + " · " + N(bearing < 0 ? bearing + 360 : bearing) + "°", sensor, distance > 0, bearing);
        };
        for (const auto& c : set.SearchPicture())
            indicate(c.target_id, "search radar", "search", c.azimuth_deg, c.elevation_deg, c.range_m, "Search plot");
        // A return in the tracking beam need not be a lock. A TV track may independently use a radar range.
        const auto& id = set.TrackedTarget();
        for (const auto& c : set.TrackReturns()) {
            if (c.target_id == id && set.Method() == TrackMethod::Radar) continue;
            indicate(c.target_id, "tracking radar echo", "echo", c.azimuth_deg, c.elevation_deg, c.range_m,
                     "Range display · no radar lock");
        }
        if (!id.empty() && set.Method() != TrackMethod::None) {
            const bool tv = set.Method() == TrackMethod::Tv, jam = set.Method() == TrackMethod::RadarOnJam;
            const auto& console = r.Console();
            const auto& d = console.track;
            const auto* from = set.TrackedRangeSource(console);
            indicate(id, tv ? "optical track" : jam ? "tracking radar on jammer" : "tracking radar lock",
                     tv ? "optic" : "track", console.panel.GetValue(d.az_wheel), console.panel.GetValue(d.el_wheel),
                     from ? console.panel.GetValue(d.range_wheel) : 0.0,
                     std::string(tv ? "TV sight" : jam ? "Jammer angle track" : "Radar lock") +
                     (from ? std::string(" · range from ") + from : ""));
        }
        for (const auto& item:r.LiveBatteries()) {
            const auto& group=item.second;
            for (const auto& hit:group.picture) {
                const auto& part=group.equipment.parts[hit.first.first];
                if (part.disabled) continue;
                const auto& fix=hit.second;
                if (t-fix.time>2.*airwar::WarningRadar::Type(part.model).period || !r.TargetAlive(hit.first.second)) continue;
                const auto owner=channel+"/launcher/"+part.id;
                plot(owner,true,aircraft(hit.first.second),hit.first.second,"localAir","Radar return",part.model,
                     fix.point,fix.time,"Detected",-1,-1,"scene",fix.track?"Local track":"Local sweep",fix.track?"track":"search");
            }
        }
        for (std::size_t j = 0; j < r.Neighbours().size(); ++j) {
            Vec3 estimate;
            std::string target;
            if (!r.ReviewGunPass(j, target, estimate)) continue;
            const auto& nb = r.Neighbours()[j];
            const auto& table = r.Def().waves->aaa;
            const auto& control = table.Gun(nb.system)->fire_control;
            const bool visual = table.Control(control)->optical;
            auto owner=channel+"/gun/"+nb.id;
            const auto live=r.LiveBatteries().find(nb.id);
            if (live!=r.LiveBatteries().end()) {
                const auto& b=live->second;
                const auto director=b.equipment.Director(b.firing);
                owner=channel+"/launcher/"+b.Id(nb.id,visual?b.firing:director);
            }
            plot(owner, true, aircraft(target), target, "localAir", "Gun sight",
                 nb.id + (visual ? " · visual aim" : " · radar aim"), estimate, t, "Detected", -1, -1, "scene",
                 nb.system + " · " + control + "\nGun pass · crew estimate during fire", visual ? "eye" : "track");
        }
        for (const auto* fire : {r.GetBatteryFire(), r.NeighbourFire()}) {
            if (!fire) continue;
            for (const auto& shot : fire->Shooters()) {
                using Phase = BatteryFire::Phase;
                if (shot.external || shot.target.empty() || !shot.deployed || shot.phase == Phase::Idle || shot.phase == Phase::Acquiring) continue;
                // This geometric model uses the target point directly while locked. A designation alone is not a lock.
                const auto owner = channel + "/launcher/" + shot.callsign;
                plot(owner, true, aircraft(shot.target), shot.target, "localAir", "Track " + std::to_string(shot.number),
                     shot.callsign + " radar lock", r.TargetPosition(shot.target), t, "Detected", -1, -1, "scene", "Launcher track · geometric model", "track");
            }
        }
        const auto& targets = r.Def().targets;
        if (const auto* fight = r.AirFight()) {
            fight->ReviewContacts([&](bool ours, const std::string& pilot, int index, const Vec3& at, double when,
                                      bool hostile, bool friendly, const std::string& what, bool radar, bool locked) {
                const auto owner = aircraft(pilot);
                if (owner.empty() || index < 0 || static_cast<std::size_t>(index) >= targets.size()) return;
                const auto& target = targets[static_cast<std::size_t>(index)];
                const bool known = hostile || friendly;
                plot(owner, ours, aircraft(target.id), target.id, "localAir", what, pilot + " fighter picture", at, when,
                     known ? "Identified" : "Detected", -1, -1, known ? (ours == friendly ? "own" : "enemy") : "scene",
                     std::string(friendly ? "Friendly" : hostile ? "Hostile" : "Unclassified") +
                     (locked ? " · radar lock" : radar ? " · search radar fix" : ""), locked ? "track" : radar ? "search" : "");
            });
        }
        if (r.Perception()) for (const auto& pilot : targets) {
            if (!r.TargetAlive(pilot.id)) continue;
            const auto owner = aircraft(pilot.id);
            for (const auto& s : r.PilotPicture(pilot.id)) {
                using K = airwar::SightKind;
                const char* methods[] = {"visual", "RWR", "radar", "IRST", "pod", "voice"};
                const auto key = std::to_string(s.debug_truth_key) + "/" + std::to_string(static_cast<int>(s.kind));
                std::string subject;
                if (s.kind == K::Aircraft) for (const auto& other : targets)
                    if (airwar::ObjectKeyOf(other.id) == s.debug_truth_key) subject = aircraft(other.id);
                if (const auto* ground = r.Perception()->ReviewGround(s)) {
                    if (ground->owner == "unit") subject = station;
                    for (const auto& nb : r.Neighbours()) {
                        if (nb.id != ground->owner || nb.fights || !r.Def().waves) continue;
                        const bool gun = r.Def().waves->has_damage && r.Def().waves->aaa.Gun(nb.system);
                        subject = channel + (gun ? "/gun/" : "/ad/") + nb.id;
                    }
                    if (const auto* battery = r.GetBatteryFire()) for (const auto& shot : battery->Shooters())
                        if (shot.callsign == ground->owner) subject = channel + "/launcher/" + shot.callsign;
                }
                const auto layer = s.kind == K::GroundObject ? "army" : s.kind == K::Emitter ? "elint" :
                                   s.kind == K::LaunchSign || s.kind == K::Trail ? "missiles" : "localAir";
                plot(owner, pilot.friendly, subject, key, layer, s.what, pilot.id + " · " + methods[static_cast<int>(s.by)],
                     s.believed_enu, s.time_s, s.recognised ? "Identified" : "Detected", s.range_sigma_m,
                     s.confidence, "scene", s.borrowed ? "Relayed by leader" : "Pilot observation",
                     s.borrowed ? "" : s.by == airwar::SightBy::Eye ? "eye" : s.by == airwar::SightBy::Radar ? "search" :
                     (s.by == airwar::SightBy::Pod || s.by == airwar::SightBy::Irst) ? "optic" : "");
            }
        }
        for (const auto& key : previous) if (!current.count(key)) Lose(h, key);
        previous.swap(current);
    }


    // Played sessions also have a person-to-person information network. Reuse the post's actual situation map,
    // including the distinction between a planned position, a move order and a report of arrival.
    double next_board_h_ = -1.0;
    std::map<std::string, std::set<std::string>> boards_;
    std::map<std::string, std::string> borders_;
    void PostMaps(const campaign::MissionSession& session, bool force) {
        const auto* net = session.Net();
        const auto* feed = session.Feed();
        const auto* game = session.Campaign();
        if (!net || !feed || !game || (!force && net->Now() < next_board_h_)) return;
        const auto h = net->Now();
        next_board_h_ = h + 1.0 / 3600.0;
        const auto layout = command::SituationLayoutOf(*game, &feed->Ad());
        const auto& positions = net->Data().positions;
        for (std::size_t i = 0; i < positions.size(); ++i) {
            const auto& post = positions[i];
            if (post.kind != "command" && post.kind != "staff" && post.kind != "crew" && post.kind != "signals") continue;
            const auto index = static_cast<int>(i);
            const auto id = "desk/" + post.id;
            Observer(id, "own", post.title + " · " + post.unit, "desk", post.superior.empty() ? "" : "desk/" + post.superior);
            auto& old = boards_[id];
            std::set<std::string> live;
            command::SituationMap map;
            if (!net->VacantAt(index, h)) command::BuildSituationMap(*net, *feed, layout, index, map);
            std::string points;
            std::map<int, std::pair<Vec3, int>> centres;
            for (const auto& pt : map.line) {
                if (!points.empty()) points += ',';
                points += N(pt.x) + "," + N(pt.y);
                auto& centre = centres[pt.sector];
                centre.first = centre.first + Vec3{pt.x, pt.y, 0.0};
                ++centre.second;
            }
            if (borders_[id] != points) {
                borders_[id] = points;
                Row("\"b\"," + Ms(h) + "," + Quote(id) + ",[" + points + "]," + Ms(h));
            }
            const auto record = [&](const std::string& key, const std::string& subject, const std::string& layer,
                                    const std::string& side, const std::string& label, const command::SituationMark& m,
                                    const Vec3* at, int sector, std::string info) {
                const auto serial = id + "/" + key;
                live.insert(serial);
                Vec3 centre;
                if (!at && sector >= 0 && centres.count(sector)) {
                    const auto& point = centres.at(sector);
                    centre = point.first * (1.0 / point.second);
                    at = &centre;
                    info += "\nSector estimate";
                }
                ContactAt(std::max(start_h_, m.got_h), serial, "own", subject, layer, side, label, m.source,
                          m.h, m.h < 0.0 ? "Prior" : "Reported", at, -1, -1, info, "desk", id);
            };
            for (const auto& unit : map.sams) {
                const Vec3 at{unit.x, unit.y, 0.0};
                record(unit.id, unit.id, "defence", "own", unit.name, unit.mark, &at, -1, unit.basis);
            }
            for (const auto& unit : map.ours)
                record("force/" + unit.unit, "force/" + unit.unit, "formations", "own", unit.name, unit.mark,
                       nullptr, unit.sector, "Strength " + Pct(unit.fraction) + " · supply " + Pct(unit.supply));
            for (const auto& unit : map.enemy)
                record("enemy/" + unit.name, {}, "formations", "enemy", unit.name, unit.mark,
                       nullptr, unit.sector, "Estimated strength " + Pct(unit.fraction));
            for (const auto& axis : map.axes) {
                if (axis.enemy_n <= 0 || axis.index < 0 || static_cast<std::size_t>(axis.index) >= layout.axes.size()) continue;
                const auto along = layout.axes[static_cast<std::size_t>(axis.index)].along_m;
                const auto p = game->FrontLine().PointAt(along) + game->FrontLine().InwardNormal(along) * axis.depth_m;
                record("axis/" + std::to_string(axis.index), {}, "formations", "enemy", axis.name, axis.mark, &p, -1,
                       "Axis report · " + N(axis.enemy_n) + " formations at " + Pct(axis.enemy_fraction));
            }
            for (const auto& order : map.orders)
                record("order/" + order.mark.key, {}, "command", "own", order.kind, order.mark, nullptr, -1, order.text);
            for (const auto& key : old) if (!live.count(key)) Lose(h, key);
            old.swap(live);
        }
    }

};
}  // namespace review
}  // namespace simcore
