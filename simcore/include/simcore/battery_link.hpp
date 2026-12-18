// simcore/battery_link.hpp — the player's Osa and the battery's PU-12M in one battery (docs/PU12_DEVELOPMENT.md P8).
//
// Each vehicle keeps its own runner (ScenarioRunner): its console, its crew, its seats. The link steps the two together
// and carries between them what passes in the sky and on the battery net:
//   - the targets: the Osa's runner moves them (its crew's locks and launches make them evade); the post's follows it
//     each step (MirrorTargets), and a target one side destroys is destroyed on the other;
//   - the post's designations to the Osa (by voice: number, azimuth and range) reach the Osa's commander as the PU-12's,
//     with the message's own timing and over the Osa's link to the post; none while the post's battery net is off the air;
//   - the Osa's commander's reports (к бою готов, пуск, цель поражена, ракет нет) go onto the post's IT boards, and the
//     post's other launchers' reports are heard in the Osa;
//   - the Osa's place in the post's fire distribution: its missiles and the target its crew is on;
//   - the battery commander's emission regime, said on the battery net, to the Osa's commander (if his set hears the
//     net), and the Osa's report of an ARM attack to the battery commander (docs/crew/16_EMISSION.md);
//   - for the game's eyes only (the presentation feed, fx/events.hpp): the missiles of the battery's other launchers,
//     which fire in the post's runner, shown in the Osa's feed, the one the game reads.
//
// The file (data/scenarios/<link>.json):
//   { "link_id", "name", "description", "osa": "scenarios/<the Osa's>.json", "post": "scenarios/<the post's>.json",
//     "callsign": "21", "source", "confidence", "notes" }
// The Osa's scenario has "battery_commander": "post" and the callsign as its own in the battery; the post's has a
// launcher of that callsign in its battery and no targets of its own (it takes the Osa's); both share an origin.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "simcore/console_data.hpp"
#include "simcore/crew_data.hpp"
#include "simcore/fx/events.hpp"
#include "simcore/json.hpp"
#include "simcore/scenario.hpp"
#include "simcore/scenario_runner.hpp"

namespace simcore {

struct BatteryLinkDef {
    std::string id;
    std::string name;
    std::string description;
    std::string osa_file;   // relative to the data folder
    std::string post_file;
    std::string callsign;   // the Osa's in the battery
};

class BatteryLink {
public:
    // How long the post counts the Osa as on a target it was given, before its crew has it (the message passed on, the
    // radar turned onto it; sam3d).
    static constexpr double kPendingS = 40.0;

    BatteryLink(ScenarioDef osa_def, ConsoleData osa_console, ScenarioDef post_def, ConsoleData post_console, std::string callsign)
        : callsign_(std::move(callsign)) {
        post_def.targets = osa_def.targets;  // one sky: the post's targets are the Osa's
        osa_ = std::make_unique<ScenarioRunner>(std::move(osa_def), std::move(osa_console));
        post_ = std::make_unique<ScenarioRunner>(std::move(post_def), std::move(post_console));
        post_->SetExternalLauncher(callsign_);
        osa_->PairFieldCrews(*post_);
        osa_->LinkOrdersTo(post_.get(), callsign_);  // the battery's orders on the post's net reach its crew
    }
    BatteryLink(const BatteryLink&) = delete;
    BatteryLink& operator=(const BatteryLink&) = delete;

    ScenarioRunner& Osa() { return *osa_; }
    const ScenarioRunner& Osa() const { return *osa_; }
    ScenarioRunner& Post() { return *post_; }
    const ScenarioRunner& Post() const { return *post_; }
    const std::string& Callsign() const { return callsign_; }
    double Time() const { return osa_->Time(); }
    // The Osa's scenario decides when it ends (its targets, its time limit).
    bool Finished() const { return osa_->Finished(); }

    void Step(double dt) {
        if (Finished()) return;
        osa_->Step(dt);
        post_->Step(dt);
        osa_->HearPostRadarOf(*post_);  // the post's radar is an emitter the aircraft's receivers can hear (roadmap B3)
        Sync();
    }
    bool RunToEnd(double dt, double max_s = 1e9) {
        while (!Finished() && Time() < max_s) Step(dt);
        return Finished();
    }

private:
    void Sync() {
        post_->MirrorTargets(*osa_);
        for (const ScenarioRunner::LinkedDesignation& d : post_->TakeLinkedDesignations()) {
            if (d.callsign != callsign_) continue;
            osa_->RelayDesignation(d.mark, d.start_s, d.end_s);
            pending_target_ = d.mark.target_id;
            pending_until_s_ = d.end_s + kPendingS;
        }
        osa_->SetPostNetUp(post_->PostBatteryNetUp());
        post_->SetExternalOnNet(callsign_, osa_->HearsBatteryNet());  // 21.5: the post's clock for it
        for (const auto& m : post_->TakeMessengerTold()) {
            if (m.first == callsign_) osa_->HearMessengerFromPost(m.second);
        }
        osa_->HearPostOutOfAction(post_->PostCommandLost());  // 21.5: the next senior
        for (const std::string& cs : osa_->TakeCommandTaken()) post_->ExternalTookCommand(cs);
        for (const std::string& cs : post_->TakeCommandTaken()) osa_->HearCommandTaken(cs);
        for (int to : post_->TakeBatteryNetOrders()) osa_->HearBatteryNetOrder(to);  // the spare frequency (or back)
        osa_->HearLinkedOrderEvents(post_->TakeLinkedOrderEvents());  // the battery's orders on its net
        for (const EmissionRegime& r : post_->TakeBatteryEmissionOrders()) osa_->HearBatteryEmissionOrder(r);  // the emission regime
        for (const std::string& az : osa_->TakeArmAttackReports()) post_->HearArmAttackReport(callsign_, az);  // an ARM attack
        for (int number : osa_->TakeReadbacks()) post_->HearReadback(callsign_, number);
        // Track O, O4: the fire mode said on the net, the spot its commander chose and his report of it, its place.
        for (const std::string& mode : post_->TakeFireModeOrders()) osa_->HearFireModeOrder(mode);
        for (const Vec3& p : osa_->TakeSpotMoves()) post_->MoveLauncherSpot(callsign_, p);
        if (const Battery* b = post_->GetBattery()) {
            if (const Battery::Vehicle* v = b->Find(callsign_)) osa_->SetFormationPlace(v->deployed, v->has_slot, v->slot);
        }
        for (const std::string& grid : osa_->TakeSpotReports()) post_->HearLauncherSpot(callsign_, grid);
        for (const ScenarioRunner::LinkReport& r : osa_->TakeOwnReports()) post_->HearBatteryReport(r);
        ShowPostMissiles();  // before the reports: the burst comes before the wreck
        for (const ScenarioRunner::LinkReport& r : post_->TakeNetReports()) {
            if (r.kind == BatteryFire::Event::Kind::Hit) osa_->DestroyTarget(r.target, r.callsign);
            osa_->HearBatteryReport(r);
        }
        // The Osa in the post's fire distribution: on the target its crew tracks or was ordered to take, else the one the
        // post gave it a moment ago; free once that is destroyed or gone.
        std::string target = osa_->BatteryTarget();
        if (target.empty() && osa_->Time() < pending_until_s_) target = pending_target_;
        if (!target.empty() && !osa_->TargetAlive(target)) target.clear();
        const Launcher* l = osa_->GetLauncher();
        post_->SetExternalLauncherState(callsign_, l != nullptr ? l->LoadedCount() : -1, target, osa_->Tracking());
    }

    // The presentation feed (fx/events.hpp): the game draws and hears the Osa's runner's feed whichever vehicle the
    // player is in, but the battery's other launchers fire in the post's runner. Their missiles (SamLaunch, SamEnd) go
    // into the Osa's feed as well, with the Osa's World id of their target; the wreck of what they hit comes with the
    // kill (DestroyTarget). A neighbour that fights in the Osa's own runner shows there already.
    void ShowPostMissiles() {
        const std::vector<fx::Event> seen = post_->Fx().Since(post_fx_seen_);
        post_fx_seen_ = post_->Fx().Last();
        if (!osa_->FxOn()) return;
        for (const fx::Event& e : seen) {
            if (e.kind != fx::EventKind::SamLaunch && e.kind != fx::EventKind::SamEnd) continue;
            const std::size_t slash = e.source.find('/');  // a neighbour's launcher: "<neighbour>/<n>"
            if (slash != std::string::npos && osa_->NeighbourFights(e.source.substr(0, slash))) continue;
            fx::Event c = e;
            c.world_id = osa_->TargetWorldId(e.target);
            osa_->Fx().Push(c);
        }
    }

    std::string callsign_;
    std::unique_ptr<ScenarioRunner> osa_;
    std::unique_ptr<ScenarioRunner> post_;
    std::string pending_target_;
    double pending_until_s_ = -1.0;
    std::uint64_t post_fx_seen_ = 0;  // the post's feed read so far
};

namespace detail {

class BatteryLinkLoader : public ConsoleLoader {
public:
    bool Load(const json::Value& root, BatteryLinkDef& out) {
        if (!Keys(root, "", {"link_id", "name", "description", "osa", "post", "callsign", "source", "confidence", "notes"}) ||
            !Provenance(root, "") || !RequireString(root, "", "link_id", out.id) || !RequireString(root, "", "name", out.name) ||
            !OptionalString(root, "", "description", out.description) || !RequireString(root, "", "osa", out.osa_file) ||
            !RequireString(root, "", "post", out.post_file) || !RequireString(root, "", "callsign", out.callsign)) {
            return false;
        }
        return true;
    }
    using ConsoleLoader::Fail;
};

}  // namespace detail

// Load a link and both its scenarios. Null with `error` set when a file is missing or the two don't fit together.
// `adjust` is applied to each half once loaded, before the checks (roadmap R7: the menu's time of day, ApplyTimeChoice),
// so the two halves still have to agree after it.
inline std::unique_ptr<BatteryLink> LoadBatteryLinkFile(const std::string& path, const std::string& data_dir,
                                                        std::string* error = nullptr, BatteryLinkDef* def_out = nullptr,
                                                        const std::function<void(ScenarioDef&)>& adjust = {}) {
    auto fail = [&](const std::string& why) -> std::unique_ptr<BatteryLink> {
        if (error != nullptr) *error = path + ": " + why;
        return nullptr;
    };
    std::string text;
    if (!detail::ReadTextFile(path, text)) return fail("cannot open");
    json::Value root;
    std::string parse_error;
    if (!json::Parse(text, root, &parse_error)) return fail(parse_error);
    BatteryLinkDef def;
    detail::BatteryLinkLoader loader;
    if (!loader.Load(root, def)) return fail(loader.Message());
    ScenarioDef osa, post;
    ConsoleData osa_console, post_console;
    std::string e;
    if (!LoadScenarioFile(data_dir + "/" + def.osa_file, data_dir, osa, osa_console, &e)) return fail("osa: " + e);
    if (!LoadScenarioFile(data_dir + "/" + def.post_file, data_dir, post, post_console, &e)) return fail("post: " + e);
    if (adjust) {
        adjust(osa);
        adjust(post);
    }
    if (osa.battery_commander != "post") return fail("osa: its battery_commander must be \"post\"");
    if (!osa.has_battery || osa.tuning_file.empty()) return fail("osa: needs a battery and the engagement model");
    if (!post.has_post || !post.has_battery) return fail("post: its own unit must be the command post, with a battery");
    if (!post.targets.empty()) return fail("post: takes the Osa's targets, so has none of its own");
    bool launcher = false;
    for (const BatteryVehicleDef& v : post.battery_vehicles) {
        launcher = launcher || (v.id == def.callsign && v.kind == BatteryVehicleKind::Launcher);
    }
    if (!launcher) return fail("post: no launcher '" + def.callsign + "' in its battery");
    bool own = false;
    for (const BatteryVehicleDef& v : osa.battery_vehicles) own = own || (v.own && v.callsign == def.callsign);
    if (!own) return fail("osa: its own callsign in the battery must be '" + def.callsign + "'");
    if (std::fabs(osa.origin.lat_rad - post.origin.lat_rad) > 1e-12 || std::fabs(osa.origin.lon_rad - post.origin.lon_rad) > 1e-12 ||
        std::fabs(osa.origin.alt_m - post.origin.alt_m) > 1e-6) {
        return fail("the two scenarios need the same origin");
    }
    if (osa.clock.day_of_year != post.clock.day_of_year || std::fabs(osa.clock.utc_offset_h - post.clock.utc_offset_h) > 1e-6 ||
        std::fabs(osa.clock.start_local_h - post.clock.start_local_h) > 1e-6) {
        return fail("the two scenarios need the same clock (date, utc_offset_h and the hour of second 0)");
    }
    if (def_out != nullptr) *def_out = def;
    return std::make_unique<BatteryLink>(std::move(osa), std::move(osa_console), std::move(post), std::move(post_console), def.callsign);
}

}  // namespace simcore
