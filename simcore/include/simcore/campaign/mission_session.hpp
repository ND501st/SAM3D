// simcore/campaign/mission_session.hpp â€” the battery's mission as one session with the enemy's air war in step
// (roadmap 15.2, first form; docs/campaign/05_THE_SYSTEMS.md Â§6).
//
// A battery mission (a scenario with the regiment's "task", phase 14) plays in one ScenarioRunner from the order to
// its end, and the enemy's air campaign runs beside it on the same clock: the campaign's hour at the session's start is
// the scenario's clock on the war's day, the campaign is run to there first (the packages before it resolved without
// the player), and from then on the packages it hands our battery enter the session live
// (air_war/package_injector.hpp's LivePackages). Our battery's move is the campaign's once it has arrived: until then
// the enemy's picture, and so its aim, has it where it stood.
//
// The regiment tasks the battery in the same session (roadmap 14.2, campaign/regiment.hpp): every minute it reads what
// reached it, our intelligence's estimates in the campaign's journal, and gives the battery its next task on the
// regiment's net (ScenarioRunner::GiveTask), which the battery commander plans from where his battery stands.
//
// The player's two outcomes (roadmap 14.6, campaign/outcomes.hpp) are kept beside it from the truth: the task's covered
// object while the battery stands ready over it, and each package back from the session; the debrief ends with them.
//
// Our radars and warning posts follow the war through the session (roadmap 17.3): the regiment's radars in the theatre
// join the post's feed beside the scenario's own, and each of them, with every warning source of the vehicle's standing
// at a theatre object, is off the air while the war has it struck and on it again once repaired. The regiment tells the
// battery on its command net: at the start what is already out, later each change.
//
// Track F, F4.4 (docs/fronts/04_AIR_DEFENCE_STRATEGY.md section 4): where the ground war and our air defence commanders run
// (ground.mode and ad_strategy.mode 1, MissionSessionDef::fronts), the session keeps the campaign's pipeline (an InfoNet
// on our chain and the CampaignFeed, pumped as the campaign advances and asked for the units' orders: F4.2-F4.3), and the
// regiment's tasking reads what reached its posts (campaign/regiment.hpp's RegimentWatch): the covered division's
// withdrawal, its sector's priority and the sky's sharing there, read again only when a fact reaches the regiment. Its
// tasks go to the battery on the regiment's net as every task (GiveTask), the sharing as a word on it
// (ScenarioRunner::RegimentTellsSharing). At the modes 0 none of it is made: the session is as before.
//
// Track F, F5.2 (built as F8.3; ground_war/session_units.hpp): with the ground war on and the session's roads, the war's
// regiments near the battery come down to U2, their battalions and companies the session's movers at their places and on
// the roads, following the war; the session draws those within the visual range, the enemy's only then. The front's
// artillery heard from afar and its fires glowing at night go into the session's fx feed for show. Without the ground war
// or the roads none of it is made.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "simcore/air_war/campaign.hpp"
#include "simcore/air_war/data.hpp"
#include "simcore/air_war/package_injector.hpp"
#include "simcore/air_war/save.hpp"
#include "simcore/command/air_war_feed.hpp"
#include "simcore/command/info_net.hpp"
#include "simcore/command/intercept.hpp"
#include "simcore/command/own_air.hpp"
#include "simcore/command/held_situation.hpp"
#include "simcore/command/situation_map.hpp"
#include "simcore/campaign/battery_plan.hpp"
#include "simcore/campaign/battery_state.hpp"
#include "simcore/campaign/air_situation.hpp"
#include "simcore/campaign/crew_needs.hpp"
#include "simcore/campaign/doctrine.hpp"
#include "simcore/campaign/outcomes.hpp"
#include "simcore/campaign/briefings.hpp"
#include "simcore/campaign/regiment.hpp"
#include "simcore/campaign/regiment_posts.hpp"
#include "simcore/campaign/post_relay.hpp"
#include "simcore/command/post_siting.hpp"
#include "simcore/geo.hpp"
#include "simcore/ground_war/session_units.hpp"
#include "simcore/scenario.hpp"
#include "simcore/scenario_runner.hpp"
#include "simcore/campaign/sorties.hpp"

namespace simcore {
namespace campaign {

struct MissionSessionDef {
    std::string scenario;                               // the battery mission's file
    std::string faction;                                // the enemy ("nato", "warsaw_pact", ...); "" no air war
    std::string theatre = "air_war/theatre_pannonia.json";
    unsigned seed = 1;                                  // the war's
    int day = 1;                                        // the war's day the mission's clock falls on
    std::string tasking;                                // the regiment's tasking rules ("campaign/tasking.json"); "" none
    double hours = 0.0;                                 // the session's length from its start (0: the scenario's own end)
    // The war's light mode (air_war.json's light.mode, roadmap S8). 0 by default: the tuned theatre undated, its parts
    // of the day the buckets, because the bridges mission (19:00, a package on the march) and its tests were built on
    // the buckets' dusk (18-21); by the sun that dusk is 16:13-17:25 and its package comes before the session starts.
    // -1: the war data's own (1, the theatre dated). docs/LIGHT.md section 7.
    int light_mode = 0;
    // Track F (F4.4): the fronts on, ground.mode and ad_strategy.mode at 1 and air_front.mode at 2 (F7.3: the air front
    // follows its own ground offensive, as the benches run it) (a theatre with a country map and fronts with lines:
    // theatre_pannonia_nation.json); false: the war data's own modes.
    bool fronts = false;
    // F5.2: with the fronts, the war's units this near the battery come down to U2 as the session's movers (sam3d: 20 km,
    // past the visual range by day; a test or the demo may widen it where the battery stands far from the line).
    double u2_radius_m = 20000.0;
    // Track O, O1 (campaign_save.hpp): a campaign resumed. The air war's save text (air_war/save.hpp), replayed instead of
    // started: its data files, seed and modes are the save's (`theatre`, `seed`, `day`, `light_mode` and `fronts` are not
    // read), the session's clock its hour. And the battery as it was (battery_state.hpp; null: the mission's own).
    std::string air_war_save;
    const BatteryState* battery = nullptr;
    // The game's campaign: the session takes a seam at the regiment's evening briefing and at a task's start (TakeSeam).
    bool seams = false;
    // Resumed at a briefing's seam: the briefing is held at the first decision (it was due when the save was taken, which
    // may have been after its hour, once the sky was clear).
    bool briefing_due = false;
    // Track O, O3: the orders as people give them (campaign/briefings.hpp, relative to the data folder; "" none): the
    // battery commander drives to the regiment's evening briefing and back, the task traced and the papers handed there,
    // his combat order in person or by radio, the crews' briefings, the state radio's morning news. The session starts
    // at the briefing (the mission's 19:00): its task is given in person.
    std::string briefings;
    // O3: the battery's Osa played beside the post, so a launcher commander's seat can be taken: its scenario (a path,
    // like `scenario`) and its callsign in the post's battery ("" none). The post's runner stays the sky's truth.
    std::string osa_scenario;
    std::string osa_callsign;
    // The session's start hour, local (the missions menu's time of day, roadmap R7; < 0: the mission's own).
    double start_hour = -1.0;
    // Track O, O5: the battery's standing with the regiment as a save carried it (grading.hpp; null: none yet).
    const RegimentStanding* standing = nullptr;
    // The regiment's posts sited and moved by its commander (command/post_siting.hpp's rules, relative to the data folder;
    // "" none: its command post stands at its briefings' place, moved only by a task that names another, O6). Needs the
    // regiment's tasking and the session's roads.
    std::string post_siting;
    // The crews' sleep and food carried through the campaign and slowing their work (roadmap 19.2, campaign/crew_needs.hpp's
    // rules, relative to the data folder; "" none). Needs the war.
    std::string needs;
};

class MissionSession {
public:
    MissionSession() = default;
    MissionSession(const MissionSession&) = delete;
    MissionSession& operator=(const MissionSession&) = delete;
    ~MissionSession() {
        if (campaign_ && feed_) campaign_->SetOrderSource(nullptr);  // the feed goes first
    }

    // False, with why, if the scenario or the war does not load, or the scenario has no clock to put the war on.
    bool Start(const MissionSessionDef& d, const std::string& data_dir, std::string* error = nullptr) {
        const auto fail = [error](const std::string& w) {
            if (error != nullptr) *error = w;
            return false;
        };
        line_ = FlightLine{};
        post_relay_ = PostRelay{};
        next_support_s_ = 0.;
        support_due_ = false;
        ScenarioDef def;
        ConsoleData console;
        std::string e;
        if (!LoadScenarioFile(d.scenario, data_dir, def, console, &e)) return fail(e);
        if (d.battery != nullptr) ApplyBatteryState(def, *d.battery);
        if (d.start_hour >= 0.0) SetStartHour(def, d.start_hour);
        if (!d.tasking.empty()) {
            TaskingRules rules;
            if (!LoadTaskingRules(data_dir, d.tasking, rules, &e)) return fail(e);
            regiment_ = std::make_unique<RegimentTasking>(std::move(rules), data_dir);
            // A battery without a task from the scenario plans the regiment's by the same sequence.
            if (def.has_battery && !def.has_task && !LoadPlanSequence(data_dir, "campaign/battery_plan.json", def.plan_sequence, &e)) return fail(e);
        }
        if (d.hours > 0.0) {  // the task held through the day: the session ends by the clock, not when the sky is empty
            def.time_limit_s = std::max(def.time_limit_s, d.hours * 3600.0);
            def.end_when_targets_gone = false;
        }
        const double clock_start_s = def.clock_start_s;
        if (!d.briefings.empty()) {
            if (!LoadBriefings(data_dir, d.briefings, brief_, &e)) return fail(e);
            // A session that opens at the regiment's briefing (the mission's 19:00, a briefing's seam): its task is given there.
            const double start_h = std::fmod(std::max(0.0, def.clock_start_s) / 3600.0, 24.0);
            const double to_h = std::fmod(brief_.regiment.hour - start_h + 48.0, 24.0);
            if (def.has_task && (d.briefing_due || to_h < 1e-3 || to_h > 24.0 - 1e-3)) def.task_means = "in_person";
            def.briefings = brief_;
        }
        if (!d.osa_scenario.empty()) {
            ScenarioDef od;
            ConsoleData oc;
            if (!LoadScenarioFile(d.osa_scenario, data_dir, od, oc, &e)) return fail("osa: " + e);
            if (d.start_hour >= 0.0) SetStartHour(od, d.start_hour);
            if (d.battery != nullptr) SetStartHour(od, def.clock.start_local_h);  // resumed: the seam's hour
            if (od.battery_commander != "post" || !od.has_battery) return fail("osa: needs a battery with its battery_commander \"post\"");
            if (std::fabs(od.origin.lat_rad - def.origin.lat_rad) > 1e-12 || std::fabs(od.origin.lon_rad - def.origin.lon_rad) > 1e-12 ||
                std::fabs(od.clock.start_local_h - def.clock.start_local_h) > 1e-6) {
                return fail("osa: the Osa's and the post's scenarios need the same origin and clock");
            }
            od.briefings = brief_;
            od.time_limit_s = std::max(od.time_limit_s, def.time_limit_s);  // the post's runner ends the session
            od.end_when_targets_gone = false;
            od.targets.clear();  // one sky: the post's (SyncOsa)
            osa_ = std::make_unique<ScenarioRunner>(std::move(od), std::move(oc));
            osa_callsign_ = d.osa_callsign;
        }
        runner_ = std::make_unique<ScenarioRunner>(std::move(def), std::move(console));
        if (d.seams && !d.faction.empty()) {
            runner_->StartFieldProgramme();
            if (osa_) osa_->StartFieldProgramme();
        }
        if (d.battery != nullptr) runner_->SetRelayHeld(d.battery->relay_place, d.battery->relay_via);  // O7
        if (d.battery) {
            runner_->Positions()=d.battery->field_record;
            runner_->RestoreField(d.battery->post_field);
            if (osa_) osa_->RestoreField(d.battery->osa_field);
        }
        task_seen_given_s_ = runner_->Def().task_given_s;  // the mission's own task, or one given again: no seam
        if (osa_) {
            runner_->SetExternalLauncher(osa_callsign_);
            osa_->ServeFrom(runner_->MutableBattery(), osa_callsign_);  // its TZM and fuel truck are the post's battery's
            osa_->PairFieldCrews(*runner_);
            osa_->LinkOrdersTo(runner_.get(), osa_callsign_);           // the battery's orders reach its crew
        }
        faction_ = d.faction;
        if (!d.faction.empty()) {  // 21.3: our doctrine against this enemy, with the battery commander's march orders
            Doctrine doc;
            if (!LoadDoctrine(data_dir, kDoctrineFile, doc, &e)) return fail(e);
            if (const DoctrineProfile* p = doc.Find(d.faction)) {
                doctrine_ = *p;
                has_doctrine_ = true;
                runner_->SetMarchSearch(p->march_search);
                runner_->SetNightMarches(p->night_marches);
                if (osa_) osa_->SetMarchSearch(p->march_search);
            }
        }
        if (regiment_) {  // O7: the regiment's places are the session's anchors
            regiment_->SetPlaces(
                [this](const std::string& id, Vec3& out) {
                    const nav::SessionNav* nav = runner_->Nav();
                    const nav::Anchor* a = nav != nullptr ? nav->GetAnchors().Find(id) : nullptr;
                    if (a == nullptr) return false;
                    out = Vec3{a->at.east_m, a->at.north_m, 0.0};
                    return true;
                },
                [this](const std::string& id) { return runner_->PlaceNameOf(id); });
            regiment_->SetMarchOnMap([this](const Vec3& from, const std::string& place) { return runner_->StaffMarchS(from, place); });
        }
        if (d.battery != nullptr && d.battery->regiment.present) {  // O7: the regiment's memory as saved
            in_line_h_ = d.battery->regiment.in_line_h;
            if (regiment_) regiment_->Remember(d.battery->regiment);
        } else if (d.battery != nullptr && d.battery->arrived_h >= 0.0) {
            in_line_h_ = d.battery->arrived_h;  // in line since it came
        }
        if (!d.post_siting.empty() && regiment_) {  // the regiment's posts, sited and moved by its commander
            if (!command::LoadPostSiting(data_dir, d.post_siting, posts_data_, &e)) return fail(e);
            if (!posts_data_.superior.empty() && !command::LoadPostSiting(data_dir, posts_data_.superior, div_data_, &e)) return fail(e);
            posts_on_ = runner_->Nav() != nullptr;
            if (!posts_on_) Note("the regiment's posts: no roads in the session; its command post stands at its briefings' place");
        }
        // O6: resumed with the regiment's command post moved: it stands there (its briefings, its nets and its radars).
        if (!posts_on_ && d.battery != nullptr && !d.battery->regiment_cp.empty() && d.battery->regiment_cp != brief_.regiment.place) {
            cp_place_ = d.battery->regiment_cp;
            const nav::SessionNav* nav = runner_->Nav();
            if (const nav::Anchor* a = nav != nullptr ? nav->GetAnchors().Find(cp_place_) : nullptr) runner_->MoveRegiment(a->at.east_m, a->at.north_m);
        }
        if (d.standing != nullptr) standing_ = *d.standing;
        if (d.battery != nullptr) prior_crew_grades_ = d.battery->crew_grades;
        // Resumed at a briefing's seam: the day was summed up before the save; its lines are said at the briefing again.
        if (d.briefing_due && d.standing != nullptr && !d.standing->days.empty() && d.battery != nullptr &&
            d.standing->summed_h >= d.battery->campaign_h - 0.5) {
            summed_once_ = true;
            if (d.standing->days.back().campaign_h >= d.battery->campaign_h - 0.5) summing_lines_ = d.standing->days.back().lines;
        }
        StartBriefings(d.briefing_due);
        if (d.faction.empty()) {
            SitePosts(d);
            return true;
        }
        if (clock_start_s < 0.0) return fail(d.scenario + ": no \"clock_start\" to put the air war's day on");
        faction_file_ = "air_war/faction_" + d.faction + ".json";
        theatre_file_ = d.theatre;
        seams_ = d.seams;
        briefing_due_ = d.briefing_due;
        campaign_ = std::make_unique<airwar::AirCampaign>();
        if (!d.air_war_save.empty()) {
            // Resumed (O1): the war replayed from its save to the hour it was saved at, the session's clock that hour.
            // The fronts' pipeline is set up after the replay (the replay puts our units' moves back without it) and
            // rebuilt from the war's history; the war has had the battery where it stood.
            if (!airwar::LoadCampaignJson(d.air_war_save, data_dir, *campaign_, &e, &theatre_file_, &faction_file_)) return fail(e);
            const airwar::AirWarData& war = campaign_->Data();
            if (regiment_ && war.tuning.Get("ground.mode") >= 1.0 && war.tuning.Get("ad_strategy.mode") >= 1.0 &&
                !SetUpFronts(data_dir, war, campaign_->Seed(), &e)) {
                return fail(e);
            }
            h0_ = campaign_->Now();
            if (d.battery != nullptr) {
                at_ = d.battery->at;
                arrived_h_ = d.battery->arrived_h >= 0.0 ? d.battery->arrived_h : kNeverH;
            }
        } else {
            airwar::AirWarData war;
            if (!airwar::LoadAirWarData(data_dir, d.theatre, faction_file_, war, &e)) return fail(e);
            if (d.light_mode >= 0) {
                war.tuning.values["light.mode"] = static_cast<double>(d.light_mode);
                airwar::ApplyLightMode(war);
            }
            if (d.fronts) {
                for (const char* k : {"ground.mode", "ad_strategy.mode"}) war.tuning.values[k] = 1.0;
                war.tuning.values["air_front.mode"] = 2.0;  // F7.2's close support of its own axes (F7.3)
            }
            if (!campaign_->Init(war, d.seed)) return fail("the air war does not start");
            if (regiment_ && war.tuning.Get("ground.mode") >= 1.0 && war.tuning.Get("ad_strategy.mode") >= 1.0 && !SetUpFronts(data_dir, war, d.seed, &e)) {
                return fail(e);
            }
            // The battery stands where the mission has it from the war's first hour, so the enemy's intelligence has
            // looked at the battery the session plays.
            campaign_->RelocateBattery(ToTheatre(BatteryCentre()));
            // The scenario's clock on the war's day, in campaign hours (hour 0 is the theatre's start hour on day 1).
            h0_ = static_cast<double>(d.day - 1) * 24.0 + clock_start_s / 3600.0 - campaign_->Data().theatre.start_hour;
            if (h0_ < 0.0) h0_ += 24.0;
            while (campaign_->Advance(h0_)) {
                campaign_->SkipPlayerMission();
                PumpFronts();
            }
        }
        const airwar::AirWarData& war = campaign_->Data();
        const unsigned seed = campaign_->Seed();
        PumpFronts();
        if (watch_.Bound()) {  // what reached the regiment before the session was acted on before it
            RegimentPicture pic;
            watch_.Fill(pic, campaign_->Now());
            regiment_->Since(pic);
        }
        if (regiment_) regiment_->RaidsSince(campaign_->Now());  // O7: the raids before the session were weighed before it
        if (d.battery != nullptr && d.battery->regiment.present) ResumeRelief(d.battery->regiment);
        airwar::ScenarioFormat fmt;
        fmt.air_radio = war.faction.radio.present;  // the enemy's calls as transmissions in the session (roadmap B9)
        live_ = std::make_unique<airwar::LivePackages>(*campaign_, data_dir, h0_, fmt);
        SetUpIntercept(data_dir, war, seed);
        outcomes_.Check(CheckSuppression(*campaign_, h0_));
        outcomes_.SetInUseAt(campaign_->Data().tuning.Get("logistics.bridge_open"));  // a rebuild covered ends there
        JoinOurPosts();
        JoinOurBridges();
        JoinOurDepots();
        JoinOurNeighbours();
        FollowDoctrine(true);
        FollowReturns(true);
        FollowAim(true);
        seed_ = seed;
        u2_radius_m_ = d.u2_radius_m;
        if (!d.needs.empty()) {
            if (!LoadNeedsRules(data_dir, d.needs, needs_rules_, &e)) return fail(e);
            StartNeeds(d);
        }
        if (seams_) line_.Start(*runner_,*campaign_,d.battery ? d.battery->sorties : std::vector<Sortie>{});
        StartGroundUnits();
        SitePosts(d);
        if (campaign_) FollowExperience();
        return true;
    }

    // One step of the session, of the war beside it and of the regiment's tasking.
    void Step(double dt) {
        if (seams_ && osa_) osa_->GuideLane();
        runner_->Step(dt);
        if (osa_) {
            osa_->Step(dt);
            osa_->HearPostRadarOf(*runner_);
        }
        if (seams_) {
            StepRoster();
            if (needs_on_) {
                const double quality=crew_needs_.rest_by_day ? needs_rules_.day_sleep_quality : needs_rules_.sleep_quality;
                runner_->SleepTick(dt,needs_rules_.sleep_need_h,quality);
                if (osa_) osa_->SleepTick(dt,needs_rules_.sleep_need_h,quality);
            }
        }
        if (live_) live_->Step(*runner_);
        if (campaign_) for (const auto& hit:runner_->TakeHullHits())
            campaign_->VehicleHit(hit.id,hit.by,ToTheatre(hit.at));
        if (campaign_ && !line_.Planes().empty() && dt > 0.) {
            for (const auto& hit : runner_->TakeLineImpacts()) {
                line_.Impact(*campaign_,hit.first,hit.second);
                const auto& teams=campaign_->Rebuilding().Teams();
                for (std::size_t team=0;team<teams.size();++team) {
                    Vec3 at;
                    double heading=0.;
                    if (EngineerTruck(team,at,heading) && (at-hit.first).HorizontalLength()<=hit.second)
                        campaign_->LineAction(static_cast<int>(team),airwar::LineEvent::HaulHit,teams[team].site);
                }
            }
            if (runner_->Time() >= next_support_s_) {
                next_support_s_ = runner_->Time()+30.;
                support_due_ = SupportRequest();
            }
            line_.Step(*runner_,*campaign_,dt,support_due_ ? &support_point_ : nullptr,h0_+runner_->Time()/3600.);
            const auto& jobs=campaign_->Rebuilding().Teams();
            for (std::size_t j=0;j<jobs.size();++j) {
                Vec3 point;
                double heading=0.;
                const bool moving=EngineerTruck(j,point,heading);
                runner_->SetLineGround(line_.Planes().size()+j,point,moving,true,true);
            }
            for (const auto& pass : line_.Passes()) campaign_->SupportPass(ToTheatre(pass.task),pass.Flight());
        }
        if (osa_) SyncOsa();
        StepBriefings();
        FollowRegiment();
        FollowSuccession();
        FollowMerge();
        StepPosts();
        StepGroundUnits(false);
        PumpFronts();
        CarryTheMove();
        PumpIntercept();
        TellDummyHeard();
        KeepOutcomes(dt);
        if (campaign_) FollowOurPosts(false);
        if (campaign_ && runner_->Post()) ForwardPostSlips();
        if (campaign_) FollowOurBridges(false);
        if (campaign_) FollowOurDepots(false);
        if (campaign_) FollowOurNeighbours();
        if (campaign_) FollowDoctrine(false);
        if (campaign_) FollowReturns(false);
        if (campaign_) FollowAim(false);
        if (needs_on_) {
            const double lift = runner_->TakeRecovery() + (osa_ ? osa_->TakeRecovery() : 0.)
                              - runner_->TakeFieldLoss() - (osa_ ? osa_->TakeFieldLoss() : 0.);
            if (lift != 0.) {
                crew_needs_.morale = std::clamp(crew_needs_.morale + lift,0.,1.);
                ApplyNeeds();
            }
            StepNeeds();
        }
        if (campaign_) FollowExperience();
        if (regiment_ && runner_->Time() + 1e-9 >= next_decide_s_) {
            next_decide_s_ = runner_->Time() + kDecideEveryS;
            // The evening briefing (O1): held once the sky is clear of the enemy's packages, the campaign's seam taken there
            // before the regiment decides, so that a load comes back to the briefing.
            if (BriefingNow()) briefing_due_ = true;
            const bool briefing = briefing_due_ && !(live_ && live_->Active());
            if (briefing) {
                briefing_due_ = false;
                SumUp();
                if (seams_) MakeSeam("briefing");
            }
            RegimentPicture pic = campaign_ ? PictureFromJournal(*campaign_) : RegimentPicture();
            if (watch_.Bound()) watch_.Fill(pic, campaign_->Now());
            FillStanding(pic);
            FillO7(pic);
            FollowThreat(pic);
            PostsDecide(pic);
            RegimentDecides(pic, briefing);
            if (briefing) task_seen_given_s_ = runner_->Def().task_given_s;  // decided again on a load of the briefing's
        }
        FollowReadyReports();
        StepRelief();
        TellDetachments();
        NoteReceived();
        WatchTaskStart();
    }

    // 21.6: succession then replacements in the pipeline's chain (command/people.hpp). The battery commander fallen in the
    // session, his post is vacant from then (his deputy acting) and the regiment picks his replacement from its officer
    // reserve (none left: the deputy is confirmed); arrived, the new man holds the post. Each change is news to the
    // battery and the regiment, and so a new line on their staff lists once it reaches them. Without the pipeline (the
    // fronts off) the runner's commander is replaced unnamed.
    void FollowSuccession() {
        ScenarioRunner& r = *runner_;
        if (!net_) return;
        const std::string post = BatteryCommanderPost();
        if (post.empty()) return;
        if (r.CommanderFellS() >= 0.0 && fell_recorded_s_ != r.CommanderFellS()) {
            fell_recorded_s_ = r.CommanderFellS();
            command::RecordFall(*net_, post, h0_ + r.CommanderFellS() / 3600.0, r.CommanderFellWhy());
            command::Holder next = command::NextReserveOfficer(*net_);
            std::string who = next.rank + " " + next.name;
            if (next.name.empty()) {
                const command::Position* p = net_->Data().FindPosition(post);
                next = p != nullptr ? net_->HolderAt(net_->Data().PositionIndex(p->deputy), h0_ + r.Time() / 3600.0) : command::Holder();
                who = next.name.empty() ? std::string() : next.rank + " " + next.name + " (the deputy, confirmed)";
            }
            r.SetReplacement(who);
            Note("the battery commander " + r.CommanderFellWhy() + (who.empty() ? std::string() : ": the regiment's choice to replace him, " + who));
        }
        if (r.ReplacementArrivedS() >= 0.0 && arrived_recorded_s_ != r.ReplacementArrivedS()) {
            arrived_recorded_s_ = r.ReplacementArrivedS();
            const command::Holder h = command::RecordReplacement(*net_, post, h0_ + r.ReplacementArrivedS() / 3600.0);
            if (!h.name.empty()) Note("the battery's new commander, " + h.rank + " " + h.name + ", holds the post");
        }
    }
    // 21.6, units merged (08 section 3.3, 4): the regiment reads the battery's last report, not the truth. A battery that
    // reported battery_orders.json's merge_at_most_launchers fit or fewer is merged with the weakest of the regiment's
    // fighting neighbours as weak (its launchers as its own last report gave them), so long as the two make no more than a
    // battery's four. The battery whose post works is the one kept: here, ours. Read again on each report, ours or a
    // neighbour's; a neighbour once.
    void FollowMerge() {
        ScenarioRunner& r = *runner_;
        const int fit = r.ReportedLaunchers();
        const double heard = std::max(r.LastReportS(), r.LastNeighbourReportS());  // ours, or a neighbour's of its own
        if (fit < 0 || r.LastReportS() < 0.0 || heard <= merge_read_s_) return;
        merge_read_s_ = heard;
        const double at_most = r.Def().battery_orders_def.merge_at_most_launchers;
        if (static_cast<double>(fit) > at_most || r.PostCommandLost()) return;
        // Each neighbour as its own reports gave it to the regiment, never the truth.
        const ScenarioNeighbour* best = nullptr;
        int best_has = 0;
        for (const ScenarioNeighbour& nb : r.Neighbours()) {
            const int has = r.ReportedNeighbourLaunchers(nb.id);
            if (!nb.fights || has <= 0 || static_cast<double>(has) > at_most || fit + has > kBatteryLaunchers) continue;
            if (std::find(r.Merged().begin(), r.Merged().end(), nb.id) != r.Merged().end()) continue;
            if (best == nullptr || has < best_has) {
                best = &nb;
                best_has = has;
            }
        }
        if (best == nullptr) return;
        const std::string id = best->id, name = best->name;
        const int theirs = best_has;
        char why[160];
        std::snprintf(why, sizeof(why), "the battery reported %d launchers fit, %s has %d", fit, name.c_str(), theirs);
        if (r.MergeNeighbour(id, why)) Note("the regiment merges " + name + " into the battery: " + why);
    }
    static constexpr int kBatteryLaunchers = 4;  // an Osa battery's four launchers (wrk)
    std::string BatteryCommanderPost() const {
        if (!net_) return std::string();
        for (const command::Position& p : net_->Data().positions) {
            if (p.seat == "post:battery_commander") return p.id;
        }
        return std::string();
    }

    // The regiment decides on what reached it (in play: our intelligence's estimates in the campaign's journal) and
    // gives the battery its next task on the regiment's net. True if it gave one.
    bool RegimentDecides(const RegimentPicture& pic, bool briefing) {
        if (!regiment_) return false;
        ScenarioRunner& r = *runner_;
        TaskingDecision d = regiment_->Decide(pic, r.HasTask() ? &r.Task() : nullptr, arrived_h_, briefing);
        if (!d.give) {
            if (!d.why.empty()) Note("the regiment's tasking: " + d.why);
            return false;
        }
        const double fact_s = d.fact_h >= 0.0 ? (d.fact_h - h0_) * 3600.0 : -1.0;
        if (d.tell_sharing) {  // F4.4: no task, the sky's sharing told on the net
            const bool one = d.sharing == command::CooperationMethod::OneZone;
            const std::string text = "Regiment to the battery: in sector " + pic.sector + " the sky is shared " +
                                     (one ? "in one zone by height: our fighters above the split, you below it." : "by zones: our fighters stay out of your zone.");
            if (!r.RegimentTellsSharing(d.sharing, split_m_, text, kRegimentTellsS)) {
                Note("not told (no R-111 in the session): " + text);
                return false;
            }
            given_.push_back({r.Time(), d.rule, std::string("sharing: ") + command::CooperationMethodName(d.sharing), fact_s, -1.0});
            return true;
        }
        if (d.relief) return StartRelief(d, fact_s);  // O7: the reserve comes first; the march to rest once it has arrived
        std::string why;
        const std::string was_main = r.HasTask() ? r.Task().main : std::string();
        // F4.4: a new readiness on the task held while the battery is still carrying it out (not yet reported ready) keeps
        // the ready-by the regiment gave it: the posture does not hurry the move.
        if (r.HasTask() && d.task.main == was_main && r.TaskReceivedS() >= 0.0 && r.TaskReadyS() < r.TaskReceivedS() && r.TaskPlan().ready_by_s > r.Time()) {
            d.task.ready_in_s = std::max(d.task.ready_in_s, r.TaskPlan().ready_by_s - r.Time());
        }
        // Issue a support paragraph with the task, using only the previous return or a received handover.
        if (seams_ && campaign_) {
            const auto& file=r.Positions();
            const auto* main=r.Nav() ? r.Nav()->GetAnchors().Find(d.task.main) : nullptr;
            const bool offer=main && campaign_->Positions().Offered(ToTheatre(Vec3{main->at.east_m,main->at.north_m,0.}),15.)>=0;
            const bool held=file.received_place==d.task.main && file.received_h>=0. &&
                campaign_->Now()>=file.received_h && campaign_->Now()-file.received_h<=3.;
            const std::string word=offer ? "Earlier unit reports vacant works. Inspect and occupy if serviceable" :
                held ? "Check last return before continuing. "+file.Summary(campaign_->Now()) :
                "No current return. Inspect on arrival";
            d.task.support.push_back(word);
            d.task.reports.push_back("State of works and watch relief");
        }
        // O3: at the briefing, with the battery commander there, the task is traced on his map in person.
        const bool there = brief_.present && trip_ == Trip::AtCp;
        if (!r.GiveTask(d.task, there ? "in_person" : "radio", &why)) {
            Note("the regiment's task " + d.task.id + " not given: " + why);
            return false;
        }
        given_.push_back({r.Time(), d.rule, d.task.id, fact_s, -1.0});
        if (d.task.main != at_ || d.task.main != was_main) arrived_h_ = kNeverH;  // until the battery is at the new task's position
        return true;
    }

    struct GivenTask {
        double at_s = 0.0;
        std::string rule;
        std::string task;
        // F4.4: when the fact it acted on reached the regiment (session seconds, < 0: none or before the session) and when
        // the battery had the order (the battery commander received the task, or the post heard the sharing; < 0 not yet).
        double fact_s = -1.0;
        double heard_s = -1.0;
    };

    const FlightLine& Sorties() const { return line_; }
    ScenarioRunner& Runner() { return *runner_; }
    const ScenarioRunner& Runner() const { return *runner_; }
    // O3: the battery's Osa beside the post (null without MissionSessionDef::osa_scenario), and its callsign.
    ScenarioRunner* Osa() { return osa_.get(); }
    const ScenarioRunner* Osa() const { return osa_.get(); }
    const std::string& OsaCallsign() const { return osa_callsign_; }
    // O3: where the battery commander is on his way to and from the regiment's briefing.
    enum class Trip { AtPost, Driving, AtCp, Returning };
    Trip BriefingTrip() const { return trip_; }
    static const char* TripName(Trip t) {
        switch (t) {
            case Trip::AtPost: return "at his post";
            case Trip::Driving: return "on the road to the regiment's command post";
            case Trip::AtCp: return "at the regiment's command post";
            case Trip::Returning: return "on the road back from the regiment's command post";
        }
        return "?";
    }
    // The next evening briefing (session seconds) and how many he attended and missed.
    double NextBriefingS() const { return next_brief_s_; }
    int BriefingsHeld() const { return briefings_held_; }
    int BriefingsMissed() const { return briefings_missed_; }
    // The id of the battery commander's car among the session's movers (nav/movers.hpp).
    static constexpr const char* kCarId = "bty21_commander_car";
    // O6: the regiment's command post's column among the movers, and its vehicles (sam3d: the post's PU-12M and signal
    // centre, the staff's cars and the guard; a game value).
    static constexpr const char* kRegimentColumnId = "rgt15_cp_column";
    static constexpr int kRegimentColumnVehicles = 6;
    // O6: the place of the regiment's command post (its briefings there) and where its column is going ("" not moving).
    const std::string& RegimentCp() const { return CpPlace(); }
    const std::string& RegimentGoing() const { return cp_going_; }
    // The regiment's posts as its commander has them (null: none in this session, MissionSessionDef::post_siting).
    const RegimentPosts* RegimentPostsNow() const { return posts_on_ ? &posts_ : nullptr; }
    // The division's posts as its commander has them (null: they stand at their places).
    const RegimentPosts* DivisionPostsNow() const { return posts_on_ && div_on_ ? &div_posts_ : nullptr; }
    // Times the battery commander drove to the post in control and found it gone from where he believed it.
    int SentOnToPost() const { return sent_on_; }
    // O6: the column's way to `to` when the roads give none (FollowRegiment's fallback; a test drives it directly).
    void RegimentAcrossCountry(const std::string& to) {
        nav::SessionMoverDef col;
        col.from = CpPlace();
        col.to = to;
        col.mobility = brief_.present ? brief_.regiment.car_mobility : std::string("truck");
        CpAcrossCountry(col);
    }
    double RegimentOverlandS() const { return cp_overland_s_; }
    // Local ENU. Session vehicle columns can be directed singly, by regiment or by a parent in the campaign tree.
    std::size_t DirectColumns(const std::string& id, groundwar::Side side, const Vec3& to) {
        if (!units_.Started() || !campaign_ || !campaign_->Ground() || !runner_ || !runner_->MutableNav()) return 0;
        const auto& d = campaign_->Ground()->Data();
        const auto& oob = side == groundwar::Side::Ours ? d.ours.oob : d.enemy.oob;
        return units_.Direct(id, side, oob, to, *runner_->MutableNav(), runner_->Time(), runner_->LightNow().dark);
    }

    // Site or parent id, in session metres. Child orders are logged individually by AirCampaign.
    bool DirectSites(const std::string& id, const Vec3& to, const std::string& key) {
        return campaign_ && runner_ && campaign_->MoveUnit(id, ToTheatre(to), key);
    }

    // Continuous display between coarse strategic steps. Both frames are local ENU.
    bool SiteDrive(const std::string& id, Vec3& at, double& heading) const {
        if (!campaign_ || !runner_) return false;
        const int idx = campaign_->Data().theatre.IndexOf(id);
        if (idx < 0) return false;
        const double h = h0_ + runner_->Time() / 3600.0;
        const auto* trip = campaign_->RoadTrip(static_cast<std::size_t>(idx), h);
        if (!trip) return false;
        double hdg = 0.;
        const Vec3 p = trip->AtHour(h, hdg);
        at = FromTheatre(p);
        const double rad = DegToRad(hdg);
        const auto nose = FromTheatre(p + Vec3{std::sin(rad) * 5., std::cos(rad) * 5., 0.});
        heading = RadToDeg(std::atan2(nose.x - at.x, nose.y - at.y));
        return true;
    }

    // Resolve a layout member by model and ordinal in the campaign manifest.
    // The runner owns deployed locations and the player battery.
    bool SiteMemberDrive(const std::string& site,const std::string& model,int ordinal,Vec3& at,double& heading) const {
        if (!campaign_ || !runner_) return false;
        const int idx=campaign_->Data().theatre.IndexOf(site);
        if (idx<0 || idx==campaign_->PlayerIndex()) return false;
        const auto index=static_cast<std::size_t>(idx);
        const double h=h0_+runner_->Time()/3600.;
        const auto* trip=campaign_->RoadTrip(index,h);
        if (!trip || h<trip->depart_h || h>=trip->arrive_h) return false;
        const auto& parts=campaign_->Truth()[index].equipment.parts;
        for (std::size_t k=0;k<parts.size();++k) {
            if (parts[k].model!=model || ordinal--!=0) continue;
            const auto point=[&](double t){return FromTheatre(campaign_->Truth()[index].equipment.Place({},k,trip,t));};
            at=point(h);
            const auto delta=point(h+1./3600.)-point(h-1./3600.);
            if (delta.HorizontalLength()>.01) heading=RadToDeg(std::atan2(delta.x,delta.y));
            return true;
        }
        return false;
    }

    bool EngineerTruck(std::size_t team, Vec3& at, double& heading) const {
        if (!campaign_ || !runner_ || team >= campaign_->Rebuilding().Teams().size()) return false;
        const auto& job = campaign_->Rebuilding().Teams()[team];
        const double h = h0_ + runner_->Time()/3600.;
        if (job.site < 0 || job.materials < 0 || h < job.haul.depart_h || h >= job.haul.arrive_h) return false;
        double deg = 0.;
        const Vec3 p = job.haul.AtHour(h,deg);
        at = FromTheatre(p);
        const double rad = DegToRad(deg);
        const auto nose = FromTheatre(p+Vec3{std::sin(rad)*5.,std::cos(rad)*5.,0.});
        heading = RadToDeg(std::atan2(nose.x-at.x,nose.y-at.y));
        at = GroundPointInFrame(runner_->GetWorld().Frame(),at.x,at.y,runner_->GetWorld().GetTerrain().HeightAt(at.x,at.y));
        return true;
    }
    const airwar::AirCampaign* Campaign() const { return campaign_.get(); }
    airwar::AirCampaign* MutableCampaign() { return campaign_.get(); }
    const airwar::LivePackages* Packages() const { return live_.get(); }
    const RegimentTasking* Regiment() const { return regiment_.get(); }
    RegimentTasking* Regiment() { return regiment_.get(); }  // a test's own map of the front (SetPlaceDepth)
    // O7: the relief by the regiment's reserve battery ("none", "coming": its column on the roads, "resting": our battery
    // given the march to rest), and since when the battery has been in line (campaign hours, < 0: not since it rested).
    const char* ReliefStage() const {
        return relief_state_ == Relief::Coming ? "coming" : relief_state_ == Relief::Resting ? "resting" : "none";
    }
    double InLineH() const { return in_line_h_; }
    // A test's or a scenario's: the regiment's tasking decides now on the picture as it stands (as at its minute).
    bool RegimentDecidesNow(bool briefing = false) {
        if (!regiment_) return false;
        RegimentPicture pic = RegimentHolds();
        return RegimentDecides(pic, briefing);
    }
    // F4.4: the campaign's pipeline and what reached the regiment of it (null and unbound at the fronts' modes 0).
    const command::InfoNet* Net() const { return net_.get(); }
    command::InfoNet* MutableNet() { return net_.get(); }  // a test's: the pipeline set up without the fronts
    // A test's or a tool's: the pipeline on our chain for the session (as the fronts set it up), so succession is recorded.
    bool SetUpChain(const std::string& data_dir, std::string* error = nullptr) {
        command::ChainData chain;
        std::string e;
        if (!command::LoadChainData(data_dir, "command/chain_pannonia.json", chain, &e)) {
            if (error != nullptr) *error = e;
            return false;
        }
        net_ = std::make_unique<command::InfoNet>();
        return net_->Init(chain, 1u, campaign_ ? campaign_->Data().theatre.start_hour : 0.0, error);
    }
    const command::CampaignFeed* Feed() const { return feed_.get(); }
    const RegimentWatch& Watch() const { return watch_; }
    RegimentPicture RegimentHolds() const {
        RegimentPicture p = campaign_ ? PictureFromJournal(*campaign_) : RegimentPicture();
        if (watch_.Bound()) watch_.Fill(p, campaign_->Now());
        FillStanding(p);
        FillO7(p);
        return p;
    }
    // Track O, O5: the summing up. At the regiment's evening briefing, before the seam and before it decides, the day is
    // graded from what reached the regiment of it, as written (grading.hpp's GradeDay on the runner's DayRecordSince);
    // the marks go into the battery's standing, which the tasking reads, and are said at the briefing. Without a post
    // there is no record to grade.
    void SumUp() {
        ScenarioRunner& r = *runner_;
        if (summed_once_) {  // resumed at the briefing: summed up before the save
            summed_once_ = false;
            summed_from_s_ = r.Time();
            return;
        }
        DayRecord rec;
        if (r.Time() - summed_from_s_ < 3600.0) return;  // the session's first hour: no day of its records yet
        if (!r.DayRecordSince(summed_from_s_, rec, standing_.unit)) return;
        SummingUp s = GradeDay(rec, r.Grading(), r.AfterAction(), [this](double t) { return Clock(t); });
        s.campaign_h = campaign_ ? campaign_->Now() : h0_ + r.Time() / 3600.0;
        if (seams_) {
            const auto& entry=r.Positions();
            s.lines.push_back(entry.received_h<h0_+summed_from_s_/3600. ?
                "Works annex outstanding. Obtain a signed return." : entry.Summary(s.campaign_h));
        }
        standing_.Add(s, rec);
        summings_.push_back(s);
        summed_from_s_ = r.Time();
        summing_lines_ = s.lines;
        std::string text;
        for (const std::string& l : s.lines) text += (text.empty() ? "" : " ") + l;
        r.NoteInLog(Speaker(r.Grading().speaker), "the summing up", text);
    }
    void FillStanding(RegimentPicture& p) const {
        if (!runner_) return;
        p.standing_h = standing_.summed_h;
        p.standing_grade = standing_.days.empty() || standing_.days.back().campaign_h < standing_.summed_h - 1e-6 ? 0 : standing_.LastGrade();
        p.standing_trust = standing_.Trust(runner_->AfterAction());
        p.standing_why = !summings_.empty() && !summings_.back().lines.empty() ? summings_.back().lines.back() : std::string();
    }
    // The battery's standing with the regiment (its marks and its trust), this session's summings up, and the crews'
    // marks the battery commander has written (a save's first, then this session's).
    const RegimentStanding& Standing() const { return standing_; }
    const std::vector<SummingUp>& Summings() const { return summings_; }
    std::vector<CrewGrade> CrewGradesAll() const {
        std::vector<CrewGrade> out = prior_crew_grades_;
        for (CrewGrade c : runner_->CrewMarks()) {
            c.campaign_h = h0_ + c.time_s / 3600.0;
            out.push_back(c);
        }
        return out;
    }
    const std::vector<GivenTask>& TasksGiven() const { return given_; }
    const std::vector<std::string>& Notes() const { return notes_; }

    // Track O, O1: the campaign's seams. A seam is taken at the regiment's evening briefing (MissionSessionDef::seams):
    // the air war as its save text and the battery as it stands (BatteryNow), once a day; and at a task's start, a task
    // given outside the briefing (WatchTaskStart). The game writes it to the campaign's save (campaign_save.hpp) and a
    // load comes back there.
    struct Seam {
        std::string kind;      // "briefing" or "task"
        double at_s = 0.0;     // the session second it was taken
        std::string air_war;   // air_war/save.hpp's text
        BatteryState battery;
        RegimentStanding standing;  // O5: the regiment's marks and trust as of the summing up just made
    };
    // The seam taken since the last call, once (false: none).
    bool TakeSeam(Seam& out) {
        if (!seam_ready_) return false;
        seam_ready_ = false;
        out = seam_;
        return true;
    }
    int SeamsTaken() const { return seams_taken_; }
    const std::string& TheatreFile() const { return theatre_file_; }
    const std::string& FactionFile() const { return faction_file_; }
    // The battery as it stands now, for a save (battery_state.hpp). The hour is the war's (the session's clock at the
    // war's last step, within the live packages' 30 s of now).
    BatteryState BatteryNow() const {
        BatteryState s;
        s.present = true;
        const ScenarioRunner& r = *runner_;
        s.campaign_h = campaign_ ? campaign_->Now() : h0_ + r.Time() / 3600.0;
        const double t = std::max(0.0, (s.campaign_h - h0_) * 3600.0);
        s.local_h = r.Def().clock.LocalHourAt(t);
        s.day_of_year = r.Def().clock.DayOfYearAt(t);
        s.own = r.UnitPosition();
        s.merged = r.Merged();
        if (const Battery* b = r.GetBattery()) {
            bool all = true;
            for (const Battery::Vehicle& v : b->Vehicles()) {
                if (v.def.own) {
                    s.own_destroyed = v.destroyed;
                    continue;
                }
                SavedVehicle sv;
                sv.id = v.def.id;
                sv.position = v.position;
                sv.destroyed = v.destroyed;
                sv.merged_from = v.def.merged_from;
                if (v.def.kind == BatteryVehicleKind::Reload || v.def.kind == BatteryVehicleKind::Fuel) sv.stock = v.stock;
                if (v.def.kind == BatteryVehicleKind::Reload) sv.fuel_l = v.fuel_l;
                if (v.def.kind == BatteryVehicleKind::Launcher) {
                    all = all && (v.deployed || v.destroyed);  // one struck out of action never sets up again
                    if (const BatteryFire* f = r.GetBatteryFire()) {
                        for (const BatteryFire::Shooter& sh : f->Shooters()) {
                            if (sh.callsign == v.def.id) sv.missiles = sh.missiles;
                        }
                    }
                }
                s.vehicles.push_back(sv);
            }
            s.deployed = all;
        }
        if (r.Def().has_supply) {
            s.siding_tested = r.Siding().Tested();
            s.siding_untested = r.Siding().Untested();
        }
        s.has_task = r.HasTask();
        if (s.has_task) s.task = r.Task();
        s.task_ready = r.TaskReadyS() >= 0.0;
        s.at = at_;
        s.arrived_h = arrived_h_ >= kNeverH ? -1.0 : arrived_h_;
        s.crew_grades = CrewGradesAll();  // O5: his marks for his crews, as his log has them
        s.has_needs = needs_on_;
        s.needs = crew_needs_;
        s.field_record=runner_->Positions();
        s.sorties = line_.Planes();
        s.post_sleep=runner_->RestBook();
        if (osa_) s.osa_sleep=osa_->RestBook();
        s.post_field = runner_->Party().site;
        if (osa_) s.osa_field = osa_->Party().site;
        s.regiment_cp = posts_on_ ? std::string() : CpPlace();  // O6: a move it is on is made again from there
        if (posts_on_) {  // the regiment's posts (and the division's), each open where it stands or is going to
            std::vector<RegimentPost> all = posts_.Posts();
            if (div_on_) all.insert(all.end(), div_posts_.Posts().begin(), div_posts_.Posts().end());
            for (const RegimentPost& p : all) {
                BatteryState::SavedPost sp;
                const bool moving = p.stage == PostStage::Closing || p.stage == PostStage::Moving;
                sp.post = p.post;
                sp.anchor = p.anchor;
                sp.name = moving ? p.to_name : p.name;
                const Vec3 at = moving ? p.to : p.at;
                sp.east_m = at.x;
                sp.north_m = at.y;
                sp.since_h = h0_ + (moving ? r.Time() : p.since_s) / 3600.0;
                sp.moves = p.moves;
                s.posts.push_back(sp);
            }
            s.believed_cp = r.BelievedRegimentCp();
            s.believed_cp_name = r.BelievedRegimentCpName();
            s.believed_cp_e_m = r.BelievedRegimentCpAt().x;
            s.believed_cp_n_m = r.BelievedRegimentCpAt().y;
        }
        s.relay_place = r.RelayPlaceHeld();  // O7: the rest place's post that relays by its line
        s.relay_via = r.RelayViaHeld();
        if (regiment_) {                  // O7: the regiment's redeployments under way
            regiment_->FillMemory(s.regiment);
            s.regiment.in_line_h = in_line_h_;
            if (relief_state_ != Relief::None || relief_resume_) {
                s.regiment.relief_stage = relief_state_ == Relief::Resting ? "resting" : "coming";
                s.regiment.relief_rule = relief_d_.rule;
                s.regiment.relief_unit = relief_d_.reserve_unit;
                s.regiment.relief_from = relief_d_.reserve_from;
                s.regiment.relief_rest_h = relief_d_.rest_h;
                s.regiment.relief_task = relief_d_.task;
                s.regiment.rest_until_h = rest_until_s_ >= 0.0 ? h0_ + rest_until_s_ / 3600.0 : -1.0;
            }
        }
        return s;
    }
    double CampaignHourAtStart() const { return h0_; }
    int BatteryMoves() const { return moves_; }  // the campaign had our battery move where the session's arrived
    bool BatteryMoved() const { return moves_ > 0; }
    const OutcomeLedger& Outcomes() const { return outcomes_; }
    int CoveredTold() const { return covered_told_; }  // 18.4: the regiment's words on the covered object said
    // F5.2: the ground war's units at U2 in the session (none made without the ground war or the session's roads), and the
    // front's salvos heard and fires seen at the battery so far (the fx feed's DistantFire and FireGlow events pushed).
    const groundwar::SessionUnits& GroundUnits() const { return units_; }
    int FrontSalvosHeard() const { return salvos_; }
    int FrontFiresSeen() const { return glows_; }
    // A radar of the regiment's or a warning source the session follows the war's damage to.
    struct OurPost {
        std::string object;  // the theatre object (the session's id for it too)
        std::string name;
        bool radar = false;  // a radar of the regiment's feed; else a warning source of the vehicle's
        bool stands = true;  // as the session has it now
    };
    const std::vector<OurPost>& OurPosts() const { return ours_; }
    // A road bridge of the theatre on the session's roads (roadmap 17.4): the session follows the war's damage to it,
    // and the regiment tells the battery of those near it on its net.
    struct OurBridge {
        std::string object;    // the theatre object
        std::string name;
        std::string crossing;  // the crossing of the session's roads it stands on
        std::size_t index = 0; // the object's place in the theatre
        std::string entry;     // the roads' entry for its last time down (the feed's wreck key once wrecked)
        bool told = false;     // near the battery: the regiment tells it
        bool open = true;      // as the session has it now
        int downs = 0;
        double down_s = -1.0;  // the session's second it last went down (14.6: the regiment's word on its rebuild)
    };
    const std::vector<OurBridge>& OurBridges() const { return bridges_; }
    // The battery's fuel depots that are theatre objects (roadmap 13.4): followed each minute like the bridges.
    struct OurDepot {
        std::string place;  // the session's place, the theatre object's id
        std::string name;
        bool open = true;
    };
    const std::vector<OurDepot>& OurDepots() const { return depots_; }
    // The regiment's other Osa batteries near ours (roadmap 21.6): fighting neighbours of the session (the runner's
    // battery fire model) with the launchers and missiles the war leaves them, followed each minute.
    struct OurNeighbour {
        std::string object;     // the theatre object
        std::string name;
        std::size_t index = 0;  // the object's place in the theatre
        Vec3 at;                // where it stood when joined (the session's ENU)
        int launchers = 0;      // fit, as last set
        bool gone = false;      // on the march or at another position when last looked
    };
    const std::vector<OurNeighbour>& OurNeighbours() const { return nb_; }
    // 21.3: our doctrine's profile against this enemy (null: no war, or none for it).
    const DoctrineProfile* OurDoctrine() const { return has_doctrine_ ? &doctrine_ : nullptr; }
    // The war's object that is the regiment's technical battery at the session's siding ("" none near it), as followed.
    const std::string& SidingObject() const { return siding_object_; }
    // The rear's trains to it (roadmap 18.4, 20.6): each ordered on the country's railways from the scenario's rear depot
    // round the bridges the war has down, once the technical battery holds train_when_below or less.
    struct RearTrain {
        double ordered_s = 0.0;
        double depart_s = 0.0;
        double arrive_s = 0.0;
        double length_m = 0.0;
        std::vector<std::string> crossings;  // the rail bridges it crosses
        bool told = false;                   // the regiment's word to the battery that it is in
        int index = -1;                      // the runner's
        std::vector<MapPoint> path;          // its way on the railways, from where it last set off
        double set_off_s = 0.0;              // when it set off on that way
        double held_s = -1.0;                // since when held short of a bridge down (< 0: running)
        int rerouted = 0;                    // ways round taken under way
    };
    const std::vector<RearTrain>& RearTrains() const { return trains_; }
    const std::string& RearObject() const { return rear_object_; }
    // Our radio intercept service in the session (roadmap B9): what its posts wrote of the enemy's calls, for the debrief only.
    bool InterceptOn() const { return intercept_on_; }
    const command::InterceptDesk& Desk() const { return desk_; }
    // What reached the battery of it, and when: the fast road's messages and the day summaries (session seconds).
    struct Told {
        double at_s = 0.0;
        std::string key;
        std::string text;
        bool paper = false;
    };
    const std::vector<Told>& InterceptTold() const { return told_; }
    // The runner's debrief, then the two outcomes (from the truth: for the debrief and the reveal only), the enemy's
    // phase checked now.
    std::string Debrief() const {
        std::string d = runner_->Debrief();
        if (!campaign_ && outcomes_.Assets().empty()) return d;
        const SuppressionCheck now = campaign_ ? CheckSuppression(*campaign_, campaign_->Now()) : SuppressionCheck();
        d += "\n" + outcomes_.Text(campaign_ ? &now : nullptr, campaign_ ? &campaign_->CostOfBattery() : nullptr);
        return d + FrontsDebrief();
    }
    // The map `post` holds (track O, O2; command/held_map.hpp): the runner's part (the regiment's task as it reached him,
    // his decision, a launcher commander's card) and, under the fronts, his situation map from the campaign's pipeline,
    // each mark with who told him, by what and when. Hours on the session's clock (second 0 at 0 h).
    command::HeldMap HeldMapFor(const std::string& post) const {
        // O3: the Osa's commander holds his own map (his card as it reached him), in the Osa's runner.
        const int p = net_ ? net_->Data().PositionIndex(post) : -1;
        const bool osa_post = osa_ && (post == osa_callsign_ + ":commander" ||
                                       (p >= 0 && net_->Data().positions[static_cast<std::size_t>(p)].seat == "osa:commander"));
        command::HeldMap m = osa_post ? osa_->HeldMapOf(osa_callsign_ + ":commander") : runner_->HeldMapOf(post);
        if (m.tracing.present) AddTracingMarks(m);
        if (!net_ || !feed_ || !campaign_) return m;
        if (p < 0) return m;
        m.holder_label = net_->Data().positions[static_cast<std::size_t>(p)].Label();
        if (!feed_->Ground().On()) return m;
        const command::SituationLayout layout = command::SituationLayoutOf(*campaign_, &feed_->Ad(), &own_air_);
        command::SituationMap sm;
        command::BuildSituationMap(*net_, *feed_, layout, p, sm);
        command::SituationFrame f;
        f.to_session = [this](const Vec3& v) { return FromTheatre(v); };
        f.to_map_h = [this](double h) { return h - h0_; };
        const double start_hour = campaign_->Data().theatre.start_hour;
        f.clock = [start_hour](double h) { return command::FormatClock(h, start_hour); };
        command::AddSituationMarks(m, sm, *net_, p, f, &layout);
        return m;
    }
    // What the regiment's staff drew on its tracing beside the battery's own task (pl_rssp_1980's combat order: the
    // neighbours and the regiment's posts), as they stood when the task was handed over: the regiment's other batteries
    // within reach of its posts, its ÐšÐŸ and Ð¢ÐŸÐ£.
    void AddTracingMarks(command::HeldMap& m) const {
        const ScenarioRunner& r = *runner_;
        if (tracing_key_s_ != r.TaskReceivedS()) {
            tracing_key_s_ = r.TaskReceivedS();
            tracing_.clear();
            const auto stamp = [&](const std::string& kind, const std::string& id, const Vec3& at, const std::string& label) {
                command::HeldMark k;
                k.kind = kind;
                k.id = "tracing:" + id;
                k.side = command::MarkSide::Ours;
                k.points = {Vec3{at.x, at.y, 0.0}};
                k.label = label;
                k.source = "the regiment's tracing";
                k.means = "in_person";
                k.as_of_h = m.tracing.as_of_h;
                k.as_of = m.tracing.as_of;
                k.on_tracing = true;
                tracing_.push_back(k);
            };
            if (campaign_) {
                const airwar::TheatreDef& th = campaign_->Data().theatre;
                const Vec3 ours = OurBatteryAt();
                for (const std::string& id : posts_data_.batteries) {
                    for (std::size_t i = 0; i < th.objects.size(); ++i) {
                        if (th.objects[i].id != id) continue;
                        const Vec3 at = FromTheatre(campaign_->Truth()[i].pos);
                        if (std::hypot(at.x - ours.x, at.y - ours.y) <= posts_data_.formation_m) stamp("sam_unit", id, at, th.objects[i].name);
                    }
                }
            }
            if (posts_on_) {
                for (const RegimentPost& p : posts_.Posts()) {
                    const bool moving = p.stage == PostStage::Closing || p.stage == PostStage::Moving;
                    stamp("command_post", p.post, moving ? p.to : p.at, posts_.Abbr(p.post) + " Ð¿Ð¾Ð»ÐºÐ°");
                }
            }
        }
        m.marks.insert(m.marks.end(), tracing_.begin(), tracing_.end());
    }
    // The player's post in the campaign's pipeline ("" without it).
    std::string PlayerPost() const {
        if (!net_ || net_->Player() < 0) return std::string();
        return net_->Data().positions[static_cast<std::size_t>(net_->Player())].id;
    }

    // The situation maps of the battery commander and the regiment's staff at the end (F5.1): the front as their facts gave
    // it, each mark with its source and age; empty without the fronts' pipeline. What the posts did not hold is not here:
    // the truth's line is the outcomes' and the developer's.
    std::string FrontsDebrief() const {
        if (!feed_ || !net_ || !campaign_) return std::string();
        const command::SituationLayout layout = command::SituationLayoutOf(*campaign_, &feed_->Ad(), &own_air_);
        std::string out;
        const std::string posts[2] = {feed_->Ground().Roles().battery, feed_->Ground().Roles().regiment};
        for (const std::string& id : posts) {
            const int post = net_->Data().PositionIndex(id);
            if (post < 0) continue;
            command::SituationMap map;
            command::BuildSituationMap(*net_, *feed_, layout, post, map);
            out += "\n" + command::SituationMapText(map, campaign_->Data().theatre.start_hour);
        }
        return out;
    }

private:
    // The enemy's radio, and our intercept service listening to it (roadmap B9): the posts of data/command/intercept.json at
    // their places, hearing by link budget; what they write goes down the pipeline to the battery's journal.
    void SetUpIntercept(const std::string& data_dir, const airwar::AirWarData& war, unsigned seed) {
        const airwar::FactionRadio& fr = war.faction.radio;
        if (!fr.present) return;
        std::string e;
        command::ChainData chain;
        if (!command::LoadInterceptData(data_dir, "command/intercept.json", idata_, &e) ||
            !command::LoadChainData(data_dir, "command/chain_pannonia.json", chain, &e)) {
            Note("no intercept service: " + e);
            return;
        }
        AirRadioDef def;
        def.on = true;
        def.faction = war.faction.id;
        def.library_file = "em/air_radios_1985.json";
        const em::EmLoadResult res = em::LoadEmLibraryFile(data_dir + "/" + def.library_file, def.library);
        if (!res.ok) {
            Note("no intercept service: " + res.error);
            return;
        }
        def.air_radio = fr.air_radio;
        def.ground_radio = fr.ground_radio;
        def.freq_hz = fr.band_mhz * 1e6;
        def.language = fr.language;
        def.discipline = fr.discipline;
        def.callsign_rotation_h = fr.callsign_rotation_h;
        def.have_quick_share = fr.have_quick_share;
        def.secure_voice_share = fr.secure_voice_share;
        def.opsec = fr.opsec;
        for (const auto& kv : AirRadioTuningDefaults()) def.tune[kv.first] = war.tuning.Get(kv.first);
        for (const command::InterceptPostData& p : idata_.posts) {
            const command::Position* pos = chain.FindPosition(p.position);
            const command::Place* pl = pos != nullptr ? chain.FindPlace(pos->place) : nullptr;
            if (pl == nullptr) continue;
            const Vec3 at = FromTheatre(pl->pos);
            for (int hf = 0; hf < 2; ++hf) {  // a VHF and UHF receiver and an HF one at each post
                AirRadioPostDef d;
                d.id = p.id + (hf != 0 ? "_hf" : "");
                d.name = pl->name;
                d.kind = "intercept";
                d.at = at;
                d.mast_m = kInterceptMastM;
                d.esm = hf != 0 ? "air_intercept_hf" : "air_intercept_vhf_uhf";
                d.chain_post = p.id;
                def.posts.push_back(d);
            }
        }
        PlaceDummyTraffic(war, def);
        if (!runner_->EnableAirRadio(def, &e)) {
            Note("no intercept service: " + e);
            return;
        }
        const double clock = runner_->Def().clock_start_s;
        desk_.Init(&idata_, seed, clock);
        if (!ibridge_.Init(data_dir, "command/chain_pannonia.json", seed, clock, &e)) {
            Note("the intercept service has no pipeline: " + e);
            return;
        }
        intercept_on_ = true;
        live_->SetHeardSource([this](double from_s, double to_s) {
            std::vector<airwar::HeardRecord> out;
            for (const command::Logged& l : desk_.Log()) {
                if (l.heard_s < from_s || l.heard_s > to_s) continue;
                airwar::HeardRecord h;
                h.post = l.post;
                h.t_s = l.heard_s;
                h.kind = l.understood ? airwar::CallKindId(l.kind) : "traffic";
                h.text = l.text;
                h.understood = l.understood;
                if (l.fast) h.fact = "intercept:" + std::to_string(l.call) + ":" + l.post;
                // Roadmap S6: what the campaign's feed needs to make the same facts on a load (command/air_war_feed.hpp).
                h.chain_post = l.chain_post;
                h.h = live_->HourOf(l.heard_s);
                h.written_h = live_->HourOf(l.written_s);
                h.bearing_deg = l.bearing_deg;
                h.precedence = l.precedence;
                h.names_battery = l.names_battery;
                out.push_back(h);
            }
            return out;
        });
    }
    // What our posts heard since the last step is written up; the fast road's messages are said on the battery's net and
    // reach its radiotelephonist's journal; the day's summary comes by the pipeline's courier to the commander.
    void PumpIntercept() {
        const airwar::AirRadio* ar = runner_->AirRadio();
        if (!intercept_on_ || ar == nullptr) return;
        const double now = runner_->Time();
        if (now + 1e-9 >= next_watch_s_) {  // where the battery stands now is the square it would be named by
            next_watch_s_ = now + kDecideEveryS;
            desk_.ClearWatch();
            desk_.Watch(BatteryCentre());
        }
        const std::vector<command::Logged> fresh = desk_.Process(*ar);
        for (const command::InterceptBridge::Arrival& a : ibridge_.Feed(fresh, idata_, *ar)) {
            const std::string call_key = a.key.substr(0, a.key.rfind(':'));  // one call heard by several posts is told once
            if (!told_calls_.insert(call_key).second) continue;
            const double after = std::max(0.0, a.at_s - now);
            runner_->SayOnBatteryNet("Regiment", a.text, after);
            told_.push_back({now + after, a.key, a.text, false});
        }
        // The air section's summary of the day, at its hour: a paper to the battery commander by the means the pipeline has.
        if (runner_->Def().clock_start_s >= 0.0) {
            const double local_h = std::fmod((runner_->Def().clock_start_s + now) / 3600.0, 24.0);
            const bool due = now + 1e-9 >= next_summary_s_ && local_h >= idata_.daily_summary_hour && local_h < idata_.daily_summary_hour + 0.5;
            if (due) {
                next_summary_s_ = now + 20.0 * 3600.0;
                const std::string text = desk_.DailySummary(summary_from_s_, now, ar->Def().Tune("radio.continuity_name_at"), *ar);
                summary_from_s_ = now;
                const command::Fact f = command::SummaryFact(text, ++summaries_, now);
                command::InterceptBridge::Arrival a;
                if (ibridge_.Add(f, a)) {
                    DeliveryDef d;
                    d.id = f.key;
                    d.after_s = std::max(now, a.at_s);
                    d.from = "Army intelligence, air section";
                    d.words = "The air section's radio intercept summary.";
                    d.paper_title = "Radio intercept summary";
                    d.paper_text = text;
                    DeliveryMeans m = DeliveryMeans::Courier;
                    if (!ParseDeliveryMeans(a.mean, m) || !Carried(m)) m = DeliveryMeans::Courier;
                    d.means = m;
                    runner_->AddDeliveries({d});
                    told_.push_back({d.after_s, f.key, text, true});
                }
            }
        }
    }
    static constexpr double kInterceptMastM = 30.0;  // sam3d: the posts' antennas (docs/air_battle/09 section 4.2)
    static constexpr const char* kOurAirRadio = "pact_air_r832m";  // our side's air set and first net, as raid_scenario.hpp's
    static constexpr double kOurAirFreqHz = 124e6;

    // Our dummy traffic in the session (roadmap S6's follow-ups, radio.mode 2): each false corridor the campaign's rule gives
    // for the session's days (AirCampaign::FalseCorridorsOn) gets a dummy transmitter at its middle, calling on our fighters'
    // net through the corridor's hours; the enemy's listeners of data/command/intercept.json stand in the session's EM world
    // where the data puts them, and hear it, our GCI and our flights by link margin (em/comms_intercept.hpp).
    void PlaceDummyTraffic(const airwar::AirWarData& war, AirRadioDef& def) {
        if (!campaign_ || war.tuning.Get("radio.mode") < 2.0) return;
        const auto it = idata_.listeners.find(war.faction.id);
        if (it == idata_.listeners.end() || it->second.empty()) return;  // nobody of theirs to hear it
        for (const command::ListenerData& l : it->second) {
            AirRadioPostDef d;
            d.id = l.id;
            d.name = l.id;
            d.kind = "enemy_intercept";
            d.at = FromTheatre(Vec3{l.east_km * 1000.0, l.north_km * 1000.0, 0.0});
            d.mast_m = l.height_m;  // an airborne listener: its orbit's height
            d.esm = "air_intercept_vhf_uhf";
            def.posts.push_back(d);
        }
        const double start_hour = campaign_->Data().theatre.start_hour;
        const int first = static_cast<int>(std::floor(h0_ / 24.0));
        for (int day = std::max(0, first - 1); day <= first + 2; ++day) {  // the days a session of up to two days meets
            for (const command::OwnAirZone& z : campaign_->FalseCorridorsOn(day)) {
                if (z.path.size() < 2) continue;
                const double from_s = (day * 24.0 + z.from_h - start_hour - h0_) * 3600.0;
                const double until_s = (day * 24.0 + z.to_h - start_hour - h0_) * 3600.0;
                if (until_s <= 0.0) continue;
                AirRadioPostDef d;
                d.id = "our_dummy_" + std::to_string(day + 1) + "_" + std::to_string(dummies_.size() + 1);
                d.name = "dummy transmitter, " + z.id;
                d.kind = "our_dummy";
                d.at = FromTheatre((z.path.front() + z.path.back()) * 0.5);
                d.mast_m = war.tuning.Get("radio.our_dummy_mast_m");
                d.radio = kOurAirRadio;
                d.freq_hz = kOurAirFreqHz;
                d.corridor = z.id;
                d.from_s = std::max(0.0, from_s);
                d.until_s = until_s;
                def.posts.push_back(d);
                dummies_.push_back(Dummy{d.id, z.id, day, until_s, false});
            }
        }
    }
    // The enemy's word on each false corridor's use to the campaign's corridor learning: heard as soon as a listener heard a
    // dummy call, not heard once the corridor's hours are over without one.
    void TellDummyHeard() {
        const airwar::AirRadio* ar = runner_->AirRadio();
        if (!campaign_ || ar == nullptr) return;
        for (Dummy& d : dummies_) {
            if (d.told) continue;
            const bool heard = ar->EnemyHeardDummy(d.post);
            if (!heard && runner_->Time() < d.until_s) continue;
            campaign_->SessionHeardCorridor(d.day, d.corridor, heard);
            d.told = true;
            Note(std::string("our dummy traffic in ") + d.corridor + (heard ? ": heard by the enemy" : ": not heard by the enemy"));
        }
    }

    // F4.4: the campaign's pipeline in the session (see the header). The net on our chain, the feed bound to it and asked
    // for the units' orders, the regiment's watch on its posts, how the regiment places a position against the front's line
    // (its map's base line: the line as reported is not a fact it holds) and the sky's table from own_air.json.
    bool SetUpFronts(const std::string& data_dir, const airwar::AirWarData& war, unsigned seed, std::string* error) {
        command::ChainData chain;
        command::OwnAirDef own_air;
        std::string e;
        if (!command::LoadChainData(data_dir, "command/chain_pannonia.json", chain, &e) ||
            !command::LoadOwnAirFile(data_dir + "/command/own_air.json", own_air, &e)) {
            if (error != nullptr) *error = "the fronts' pipeline: " + e;
            return false;
        }
        net_ = std::make_unique<command::InfoNet>();
        if (!net_->Init(chain, seed, war.theatre.start_hour, &e)) {
            if (error != nullptr) *error = "the fronts' pipeline: " + e;
            return false;
        }
        command::GiveTheatreSky(*net_, war.theatre);
        feed_ = std::make_unique<command::CampaignFeed>();
        feed_->Bind(net_.get());
        campaign_->SetOrderSource(feed_->OrderSource());
        if (!watch_.Bind(net_.get(), feed_.get(), own_air, &e)) {
            if (error != nullptr) *error = "the fronts' pipeline: " + e;
            return false;
        }
        split_m_ = own_air.coop.split_height_m;
        own_air_ = own_air;
        regiment_->SetSplitHeight(split_m_);
        regiment_->SetPlaceDepth([this](const std::string& place, double& depth_m, std::string& name) {
            const nav::SessionNav* nav = runner_ ? runner_->Nav() : nullptr;
            const nav::Anchor* a = nav != nullptr ? nav->GetAnchors().Find(place) : nullptr;
            if (a == nullptr || !campaign_ || campaign_->FrontLine().Empty()) return false;
            const airwar::FrontPlace pl = campaign_->FrontLine().Place(ToTheatre(Vec3{a->at.east_m, a->at.north_m, 0.0}));
            depth_m = pl.side * pl.distance_m;
            name = a->name;
            return true;
        });
        return true;
    }
    // The feed brought up to the campaign's hour every kFrontsEveryS of the session (each delivery keeps its own hour; the
    // regiment's staff works on a fact from then), the regiment's watch reading what is new.
    void PumpFronts() {
        if (!feed_ || !campaign_ || campaign_->Now() <= pumped_h_ + kFrontsEveryS / 3600.0 - 1e-9) return;
        pumped_h_ = campaign_->Now();
        feed_->Pump(*campaign_);
        watch_.Update(*campaign_);
    }
    // When the battery had the regiment's last order (F4.4's delays): the battery commander received the task, the post
    // heard the sharing.
    void NoteReceived() {
        if (given_.empty() || given_.back().heard_s >= 0.0) return;
        GivenTask& g = given_.back();
        const ScenarioRunner& r = *runner_;
        const double heard = g.task.compare(0, 8, "sharing:") == 0 ? r.SharingHeardS() : r.TaskReceivedS();
        if (heard >= g.at_s - 1e-9) g.heard_s = heard;
    }

    // The battery at the position its task names (the task's march over, or in its area from the start): the
    // campaign's battery is there from then (between packages), and the regiment's estimates count from then.
    void CarryTheMove() {
        const ScenarioRunner& r = *runner_;
        if (!r.HasTask() || r.TaskReceivedS() < 0.0 || !r.TaskPlan().planned || at_ == r.Def().task.main || r.Nav() == nullptr) return;
        if (live_ && live_->Active()) return;
        const Battery* b = r.GetBattery();
        const nav::Anchor* main = r.Nav()->GetAnchors().Find(r.Def().task.main);
        if (b == nullptr || main == nullptr) return;
        const bool marched = r.TaskPlan().march_at_s >= 0.0;
        if (marched) {  // the column's head at the end of its route, there
            const Battery::Vehicle* head = b->Own() != nullptr ? b->Own() : b->Find(r.Def().battery_giver);
            if (head == nullptr || r.Time() < r.TaskPlan().march_at_s || !b->AtRouteEnd() ||
                std::hypot(head->position.x - main->at.east_m, head->position.y - main->at.north_m) > kArrivedM) {
                return;
            }
        }
        at_ = r.Def().task.main;
        arrived_h_ = marched ? h0_ + r.Time() / 3600.0 : 0.0;  // in its area: the campaign has had it there from the war's start
        if (!campaign_ || !marched) return;
        campaign_->RelocateBattery(ToTheatre(Vec3{main->at.east_m, main->at.north_m, 0.0}));
        ++moves_;
    }
    static constexpr double kArrivedM = 1000.0;  // sam3d: as the runner's kTaskInAreaM

    // The two outcomes' ledgers: the task's covered object (its place's theatre object, looked up once per task) while
    // the battery stands ready for action on the task, every object it covered as it stands now, and each package
    // once it is back from the session.
    void KeepOutcomes(double dt) {
        const ScenarioRunner& r = *runner_;
        if (r.HasTask() && !r.Def().task.covered.empty()) {
            if (r.Def().task.covered != covered_place_) {
                covered_place_ = r.Def().task.covered;
                const nav::Anchor* a = r.Nav() != nullptr ? r.Nav()->GetAnchors().Find(covered_place_) : nullptr;
                covered_object_ = a != nullptr ? a->theatre_object : std::string();
                outcomes_.Cover(covered_place_, covered_object_, a != nullptr ? a->name : covered_place_, Function(covered_object_));
                covered_name_ = a != nullptr ? a->name : covered_place_;
                covered_band_ = CoveredBand(Function(covered_object_));  // as the task's order had it
            }
            if (r.TaskReadyS() >= 0.0) outcomes_.Covered(covered_place_, dt, Function(covered_object_));
        }
        // A covered march (14.6): its column ready at the end against the plan's ready-by, its vehicles struck on the way.
        if (r.HasTask() && r.Def().task.kind == TaskKind::CoverMarch && r.TaskPlan().planned) {
            const std::string& task = r.Def().task.id;
            if (task != column_task_) {
                column_task_ = task;
                column_struck0_ = r.VehiclesStruck();
                const nav::Anchor* a = r.Nav() != nullptr ? r.Nav()->GetAnchors().Find(r.TaskPlan().to_place) : nullptr;
                outcomes_.Column(task, a != nullptr ? a->name : r.TaskPlan().to_place, r.TaskPlan().ready_by_s);
            }
            outcomes_.ColumnStruck(task, r.VehiclesStruck() - column_struck0_);
            if (r.TaskReadyS() >= 0.0) outcomes_.ColumnReady(task, r.TaskReadyS());
        }
        // The troops covered (14.6): each raid near them once over, warned or not, under the place the task covers.
        const std::vector<ScenarioRunner::CoveredRaid>& raids = r.CoveredRaids();
        for (; troops_raids_seen_ < raids.size() && raids[troops_raids_seen_].end_s >= 0.0; ++troops_raids_seen_) {
            const ScenarioRunner::CoveredRaid& c = raids[troops_raids_seen_];
            if (!covered_place_.empty()) outcomes_.TroopsRaid(covered_place_, c.warned_s >= 0.0, c.warned_s - c.inside_s);
        }
        if (!campaign_) return;
        if (r.Time() + 1e-9 >= next_seen_s_) {  // the raids resolved off the scene count too
            next_seen_s_ = r.Time() + kDecideEveryS;
            for (const CoveredAsset& a : outcomes_.Assets()) outcomes_.Seen(a.place, Function(a.object));
            TellCovered(false);
            // The enemy's air front in the battery's sector (F6.2): the hours the battery's entry held it, a check a minute.
            outcomes_.AirFront(CheckAirFront(*campaign_, campaign_->Now()), kDecideEveryS / 3600.0);
        }
        const std::vector<airwar::LivePackages::Played>& played = live_->PlayedPackages();
        for (; ledgered_ < played.size() && played[ledgered_].out_s >= 0.0; ++ledgered_) {
            for (const airwar::Package& p : campaign_->Packages()) {
                if (p.id == played[ledgered_].package_id) {
                    outcomes_.Played(p, played[ledgered_].outcome, played[ledgered_].release_flights, OwnObject(*campaign_));
                    if (!covered_object_.empty() && p.target_object == covered_object_) TellCovered(true);
                }
            }
        }
    }
    // 18.4: what became of the object the battery covers reaches it as the regiment's word, its keepers' report passed on
    // (kObjectReportS later): when its state changes, and after a played raid on it whatever it did.
    void TellCovered(bool raid) {
        if (covered_object_.empty() || !campaign_ || covered_band_ < 0) return;
        const int band = CoveredBand(Function(covered_object_));
        const std::string text = CoveredWords(covered_name_, band, covered_band_, raid);
        covered_band_ = band;
        if (text.empty()) return;
        Note("the covered object: " + text);
        if (!runner_->RegimentSays(text, kObjectReportS)) Note("not told (no R-111 in the session): " + text);
        ++covered_told_;
    }
    static constexpr double kObjectReportS = 1200.0;  // sam3d: its keepers report up, the regiment passes it on
    double Function(const std::string& object) const { return campaign_ && !object.empty() ? ObjectFunction(*campaign_, object) : 1.0; }
    static constexpr double kDecideEveryS = 60.0;
    std::size_t troops_raids_seen_ = 0;  // the runner's raids near the covered troops put in the ledger
    static constexpr double kFrontsEveryS = 300.0;  // sam3d: the pipeline read every 5 min of the session (F4.4)
    static constexpr double kNeverH = 1e18;

    // ---- Track O, O3: the orders as people give them ----
    // The session's clock: the local hour of session second t, and the second of the next local hour `h` from t.
    double LocalH(double t) const { return std::fmod((std::max(0.0, runner_->Def().clock_start_s) + t) / 3600.0, 24.0); }
    double NextHourS(double t, double h) const {
        double d = std::fmod(h - LocalH(t) + 48.0, 24.0);
        if (d > 24.0 - 1e-6) d = 0.0;
        return t + d * 3600.0;
    }
    std::string Clock(double t) const {
        const long long m = std::llround(LocalH(t) * 60.0) % (24 * 60);
        char b[16];
        std::snprintf(b, sizeof(b), "%02lld:%02lld", m / 60, m % 60);
        return b;
    }
    // A position of the chain as the listener knows him ("Lt Col Josef Vrana (regiment commander)"), else its id.
    std::string Speaker(const std::string& position) const {
        if (net_) {
            const int p = net_->Data().PositionIndex(position);
            if (p >= 0) return net_->Data().positions[static_cast<std::size_t>(p)].Label();
        }
        std::string s = position;
        for (char& c : s) if (c == '_') c = ' ';
        return s;
    }
    // The session opens at the briefing (the mission's 19:00, or a seam's): the battery commander is there; else at his
    // post until the next.
    void StartBriefings(bool due) {
        if (!brief_.present) return;
        const double first = NextHourS(0.0, brief_.regiment.hour);
        const bool at_cp = due || first < 1.0;
        next_brief_s_ = at_cp ? 0.0 : first;
        trip_ = at_cp ? Trip::AtCp : Trip::AtPost;
        if (at_cp) runner_->SetCommanderAway(TripName(trip_));
        // The day's code table runs out at the next midnight: the next comes with the briefing.
        table_until_s_ = NextHourS(1.0, 0.0);
        runner_->SetCodeTableUntil(table_until_s_);
        if (osa_) osa_->SetCodeTableUntil(table_until_s_);
        next_news_s_ = NextNewsS(0.0);
    }
    // The battery commander's car on the roads (nav/): from his post to the regiment's command post, or back. False: no
    // roads or no way (the session notes it).
    bool StartDrive(bool back) {
        nav::SessionNav* nav = runner_->MutableNav();
        const nav::Anchor* cp = nav != nullptr ? nav->GetAnchors().Find(CpPlace()) : nullptr;
        const nav::Mobility* mob = nav != nullptr ? nav->MobilityClasses().Find(brief_.regiment.car_mobility) : nullptr;
        if (cp == nullptr || mob == nullptr) return false;
        const Battery* b = runner_->GetBattery();
        const Vec3 post = b != nullptr && b->Own() != nullptr ? b->Own()->position : runner_->UnitPosition();
        nav::RouteRequest q;
        // Out to where he believes the post in control stands (sent on from there if it is not); back from where it is.
        const MapPoint there = back ? cp->at : DriveTo(cp->at);
        q.from = back ? cp->at : drive_on_ ? drive_to_ : MapPoint{post.x, post.y};
        q.to = back ? MapPoint{post.x, post.y} : there;
        if (!back) drive_to_ = there;
        q.mobility = mob;
        q.swim = false;
        const nav::Route route = nav->Graph().Find(q);
        if (!route.found) {
            Note("the battery commander's car: no way " + std::string(back ? "back from" : "to") + " the regiment's command post: " + route.why);
            return false;
        }
        if (nav::Mover* m = nav->GetMovers().Find(kCarId)) {
            m->route = route;
            m->depart_s = runner_->Time();
            m->state = nav::MoverState::Waiting;
            m->arc_m = 0.0;
            m->moved_s = 0.0;
            m->arrived_s = -1.0;
            m->halt_until_s = -1.0;
        } else {
            nav::Mover car;
            car.id = kCarId;
            car.kind = "vehicle";
            car.mobility = brief_.regiment.car_mobility;
            car.route = route;
            car.depart_s = runner_->Time();
            nav->AddMover(car, brief_.regiment.car_model);
        }
        return true;
    }
    bool CarArrived() const {
        const nav::SessionNav* nav = runner_->Nav();
        const nav::Mover* m = nav != nullptr ? nav->GetMovers().Find(kCarId) : nullptr;
        return m != nullptr && m->state == nav::MoverState::Arrived;
    }
    // The time the drive to the command post takes now (its route's), for when he leaves.
    double DriveS() {
        if (drive_s_ >= 0.0) return drive_s_;
        drive_s_ = 0.0;
        const nav::SessionNav* nav = runner_->Nav();
        const nav::Anchor* cp = nav != nullptr ? nav->GetAnchors().Find(CpPlace()) : nullptr;
        const nav::Mobility* mob = nav != nullptr ? nav->MobilityClasses().Find(brief_.regiment.car_mobility) : nullptr;
        if (cp == nullptr || mob == nullptr) return drive_s_;
        const Battery* b = runner_->GetBattery();
        const Vec3 post = b != nullptr && b->Own() != nullptr ? b->Own()->position : runner_->UnitPosition();
        nav::RouteRequest q;
        q.from = MapPoint{post.x, post.y};
        q.to = DriveTo(cp->at);
        q.mobility = mob;
        q.swim = false;
        const nav::Route route = nav->Graph().Find(q);
        if (route.found) drive_s_ = route.time_s;
        return drive_s_;
    }
    void StepBriefings() {
        if (!brief_.present) return;
        ScenarioRunner& r = *runner_;
        const double now = r.Time();
        const RegimentBriefingDef& rb = brief_.regiment;
        switch (trip_) {
            case Trip::AtPost: {
                if (now + DriveS() + rb.leave_margin_s >= next_brief_s_ && now < next_brief_s_ + rb.wait_s) {
                    r.NpcGoesToBriefing("the regiment's evening briefing at " + Clock(next_brief_s_) + ": he leaves to be there on time");
                }
                if (r.TakeBriefingTrip()) {
                    if (StartDrive(false)) {
                        trip_ = Trip::Driving;
                        r.SetCommanderAway(TripName(trip_));
                    }
                } else if (now >= next_brief_s_ + rb.wait_s) {
                    MissBriefing("he did not leave for it");
                }
                break;
            }
            case Trip::Driving:
                if (!CarArrived()) break;
                if (posts_on_ && SendOn()) break;  // the post is not where he believed: sent on
                if (posts_on_) KnowControlPost();
                drive_on_ = false;
                trip_ = Trip::AtCp;
                r.SetCommanderAway(TripName(trip_));
                if (now >= next_brief_s_ + rb.wait_s) {  // too late: the chief of staff went on without him
                    MissBriefing("he came after it was over");
                    if (StartDrive(true)) {
                        trip_ = Trip::Returning;
                        r.SetCommanderAway(TripName(trip_));
                    }
                }
                break;
            case Trip::AtCp:
                // Held a little after its hour, once the regiment has decided on the evening's picture (Step's tasking).
                if (!brief_held_ && now + 1e-9 >= next_brief_s_ + kDecideEveryS + 1.0) HoldBriefing();
                if (brief_held_ && now + 1e-9 >= brief_end_s_) {
                    if (!papers_given_) HandOutPapers();
                    if (StartDrive(true)) {
                        trip_ = Trip::Returning;
                        r.SetCommanderAway(TripName(trip_));
                    }
                }
                break;
            case Trip::Returning:
                if (!CarArrived()) break;
                trip_ = Trip::AtPost;
                r.SetCommanderAway(std::string());
                next_brief_s_ = NextHourS(now + 3600.0, rb.hour);
                brief_held_ = false;
                papers_given_ = false;
                drive_s_ = -1.0;
                break;
        }
        StepNews();
    }
    void MissBriefing(const std::string& why) {
        ++briefings_missed_;
        const std::string text = "the battery commander missed the regiment's briefing of " + Clock(next_brief_s_) + " (" + why +
                                 "): no task traced in person, no papers, no code table for tomorrow";
        Note(text);
        runner_->NoteInLog("Battery commander", "the regiment's briefing", text);
        next_brief_s_ = NextHourS(runner_->Time() + 3600.0, brief_.regiment.hour);
        brief_held_ = false;
        papers_given_ = false;
        drive_s_ = -1.0;
    }
    // ---- Track O, O6: the regiment moves with the division ----
    // The place of the regiment's command post now: its briefings are held there.
    const std::string& CpPlace() const {
        if (posts_on_) {  // the post in control: the ÐšÐŸ, or the Ð¢ÐŸÐ£ while the ÐšÐŸ moves
            if (const RegimentPost* c = posts_.Control()) return c->anchor;
        }
        return cp_place_.empty() ? brief_.regiment.place : cp_place_;
    }
    // A task that names another command post for the regiment (the division's move: the opening march): its column of
    // the command post leaves once the battery commander has left its briefing, goes there on the roads, and from its
    // arrival the regiment's post and its own radars stand there and its briefings are held there. The battery commander
    // knows where from the order; nobody is told the column's road.
    void FollowRegiment() {
        if (posts_on_) return;  // its commander moves the posts (StepPosts)
        ScenarioRunner& r = *runner_;
        nav::SessionNav* nav = r.MutableNav();
        if (nav == nullptr) return;
        if (!cp_going_.empty()) {
            if (cp_overland_s_ >= 0.0) {  // across country, no road: there at the reckoned time
                if (r.Time() < cp_overland_s_) return;
                cp_overland_s_ = -1.0;
            } else {
                const nav::Mover* m = nav->GetMovers().Find(kRegimentColumnId);
                if (m == nullptr || m->state != nav::MoverState::Arrived) return;
            }
            const nav::Anchor* at = nav->GetAnchors().Find(cp_going_);
            cp_place_ = cp_going_;
            cp_going_.clear();
            if (at != nullptr) r.MoveRegiment(at->at.east_m, at->at.north_m);
            drive_s_ = -1.0;  // the briefings' drive is from the battery to the new place
            Note("the regiment's command post has moved to " + r.PlaceNameOf(cp_place_));
            return;
        }
        if (!r.HasTask() || r.Task().regiment_cp.empty() || r.Task().regiment_cp == CpPlace()) return;
        if (brief_.present && (trip_ == Trip::AtCp || trip_ == Trip::Driving)) return;  // after its briefing
        SendCpColumn(r.Task().regiment_cp);
    }
    // The column of the regiment's command post sent from its place to `to` on the roads (across country without one).
    void SendCpColumn(const std::string& to) {
        ScenarioRunner& r = *runner_;
        nav::SessionNav* nav = r.MutableNav();
        if (nav == nullptr) return;
        nav::SessionMoverDef col;
        col.id = kRegimentColumnId;
        col.kind = "convoy";
        col.mobility = brief_.present ? brief_.regiment.car_mobility : std::string("truck");
        col.from = posts_on_ ? std::string(kKpPlaceId) : CpPlace();
        col.to = to;
        col.depart_s = r.Time();
        col.vehicles = kRegimentColumnVehicles;
        col.spacing_m = 50.0;
        if (nav::Mover* old = nav->GetMovers().Find(kRegimentColumnId)) {  // a move after an earlier one: the same column
            nav::RouteRequest q;
            const nav::Anchor* a = nav->GetAnchors().Find(col.from);
            const nav::Anchor* b = nav->GetAnchors().Find(col.to);
            const nav::Mobility* mob = nav->MobilityClasses().Find(col.mobility);
            if (a == nullptr || b == nullptr || mob == nullptr) return;
            q.from = a->at;
            q.to = b->at;
            q.mobility = mob;
            q.swim = false;
            const nav::Route route = nav->Graph().Find(q);
            if (!route.found) {
                Note("the regiment's column: no way by the roads from " + col.from + " to " + col.to);
                CpAcrossCountry(col);
                return;
            }
            old->route = route;
            old->depart_s = r.Time();
            old->state = nav::MoverState::Waiting;
            old->arc_m = 0.0;
            old->moved_s = 0.0;
            old->arrived_s = -1.0;
            old->halt_until_s = -1.0;
        } else {
            std::string why;
            if (!nav->AddMover(col, &why)) {
                Note("the regiment's column: " + why);
                CpAcrossCountry(col);
                return;
            }
        }
        cp_going_ = col.to;
        Note("the regiment's command post leaves " + r.PlaceNameOf(col.from) + " for " + r.PlaceNameOf(col.to));
    }
    // O6: no road for the regiment's column: it goes across country in a straight line at its class's cross-country pace,
    // and its post and radars stand at the new place from the reckoned arrival (as by the roads). Without a pace: at once.
    void CpAcrossCountry(const nav::SessionMoverDef& col) {
        ScenarioRunner& r = *runner_;
        const nav::SessionNav* nav = r.Nav();
        const nav::Anchor* a = nav != nullptr ? nav->GetAnchors().Find(col.from) : nullptr;
        const nav::Anchor* b = nav != nullptr ? nav->GetAnchors().Find(col.to) : nullptr;
        const nav::Mobility* mob = nav != nullptr ? nav->MobilityClasses().Find(col.mobility) : nullptr;
        if (a == nullptr || b == nullptr || mob == nullptr || !(mob->cross_country_mps > 0.0)) {
            if (posts_on_) return;  // the post's move ends at its reckoned time (RegimentPosts)
            cp_place_ = col.to;  // nothing to reckon with: the briefings, the post and its radars are there
            if (b != nullptr) r.MoveRegiment(b->at.east_m, b->at.north_m);
            return;
        }
        const double dist_m = std::hypot(b->at.east_m - a->at.east_m, b->at.north_m - a->at.north_m);
        cp_going_ = col.to;
        cp_overland_s_ = r.Time() + dist_m / mob->cross_country_mps;
        Note("the regiment's command post leaves " + r.PlaceNameOf(col.from) + " for " + r.PlaceNameOf(col.to) + " across country");
    }
    // ---- The regiment's posts, sited and moved by its commander (command/post_siting.hpp, campaign/regiment_posts.hpp) ----
    // At the start: each post sited against the regiment's battle formation (or where a save had it), its place on the
    // roads moved there, the ÐšÐŸ's radars and net with it, the battery commander knowing where it stands from his order.
    void SitePosts(const MissionSessionDef& d) {
        if (!posts_on_) return;
        nav::SessionNav* nav = runner_->MutableNav();
        if (nav == nullptr) {
            posts_on_ = false;
            return;
        }
        command::SitingGround g;
        g.graph = &nav->Graph();
        g.country = &nav->Country();
        posts_.Init(posts_data_, g, [this](const Vec3& a, const Vec3& b) { return PostDriveS(a, b); },
                    [this](const std::string& post, const Vec3& at, std::string& name) {
                        name = PlaceName(at);
                        const command::PostSitingRule* rule = posts_data_.Find(post);
                        return rule != nullptr && !rule->place.empty() ? rule->place : post;
                    });
        posts_.SetArrived([this](const RegimentPost& p) { return p.post != "regiment_kp" || ColumnThere(); });
        SiteDivisionPosts(d, g);
        if (div_on_) {
            // The division's ÐšÐŸ and its moves are told to the regiment (pl_rssp_1980 Â§ 84): its commander sites his ÐšÐŸ by it.
            posts_.SetSuperior([this](const std::string& post, Vec3& at) {
                const RegimentPost* q = div_posts_.Find(post);
                if (q == nullptr) return false;
                at = q->stage == PostStage::Open || q->stage == PostStage::Opening ? q->at : q->to;
                return true;
            });
            for (const command::PostSitingRule& rule : div_data_.posts) posts_.NameSuperior(rule.post, rule.abbr_ru.empty() ? rule.post : rule.abbr_ru);
        }
        // The direction away from the enemy where there is no line of contact: the mission's own, from the battery to the
        // regiment's command post its author put behind it.
        const Vec3 ours = OurBatteryAt();
        if (const nav::Anchor* a = nav->GetAnchors().Find(kKpPlaceId)) {
            const Vec3 d2{a->at.east_m - ours.x, a->at.north_m - ours.y, 0.0};
            const double n = std::hypot(d2.x, d2.y);
            if (n > 100.0) posts_away_ = d2 * (1.0 / n);
        }
        posts_raids_h_ = campaign_ ? campaign_->Now() : -1e18;  // the raids before the session were weighed before it
        const PostFormation f = Formation();
        const bool resumed = d.battery != nullptr && !d.battery->posts.empty();
        if (resumed) {
            std::vector<RegimentPost> ps;
            for (const BatteryState::SavedPost& sp : d.battery->posts) {
                if (posts_data_.Find(sp.post) == nullptr) continue;  // the division's (SiteDivisionPosts)
                RegimentPost p;
                p.post = sp.post;
                p.anchor = sp.anchor;
                p.name = sp.name;
                p.at = Vec3{sp.east_m, sp.north_m, 0.0};
                p.since_s = (sp.since_h - h0_) * 3600.0;
                p.moves = sp.moves;
                p.sited_for = f.Centre();
                p.reason = "where the regiment's commander had it";
                ps.push_back(p);
            }
            posts_.Restore(ps, &f);
        } else {
            posts_.SiteAll(f, 0.0);
        }
        for (const RegimentPost& p : posts_.Posts()) {
            PlacePost(p);
            Note("the regiment's " + posts_.Abbr(p.post) + (resumed ? " stands at " : " sited at ") + p.name + ": " + p.reason +
                 (p.has_reserve ? "; its reserve area " + p.reserve_name : std::string()));
        }
        FollowPostsStruck(true);
        if (resumed && !d.battery->believed_cp.empty()) {
            runner_->SetBelievedRegimentCp(d.battery->believed_cp, d.battery->believed_cp_name,
                                           Vec3{d.battery->believed_cp_e_m, d.battery->believed_cp_n_m, 0.0});
        } else if (const RegimentPost* kp = posts_.Find("regiment_kp")) {
            runner_->SetBelievedRegimentCp(kp->anchor, kp->name, kp->at);
        }
    }
    // A post's place on the session's roads at where it stands now: the ÐšÐŸ's radars and the regiment's net with it, the
    // chain's place moved for the pipeline.
    void PlacePost(const RegimentPost& p) {
        MoveTheatrePosts(p, posts_data_, "there");
        nav::SessionNav* nav = runner_->MutableNav();
        if (nav == nullptr) return;
        nav->MutableAnchors().Put(p.anchor, "place", MapPoint{p.at.x, p.at.y}, p.name);
        if (p.post == "regiment_kp") runner_->MoveRegiment(p.at.x, p.at.y);
        if (net_ && campaign_) net_->MovePlace(p.anchor, campaign_->Now(), ToTheatre(p.at));
        drive_s_ = -1.0;
    }
    // The commander decides on what reached him: the attacks reported since he last decided, the battery's new area.
    void PostsDecide(const RegimentPicture& pic) {
        if (!posts_on_ || !posts_.Ready()) return;
        std::vector<Vec3> attacks;
        double latest = posts_raids_h_;
        for (const RegimentPicture::Raid& x : pic.raids) {
            if (x.reached_h > posts_raids_h_ + 1e-9) attacks.push_back(x.at);
            latest = std::max(latest, x.reached_h);
        }
        posts_raids_h_ = latest;
        // Not in a decisive moment: a raid in the sky, or the battery commanders' briefing he is holding (or one coming to it).
        const bool briefing = brief_.present && (trip_ == Trip::AtCp || trip_ == Trip::Driving);
        const bool quiet = !(live_ && live_->Active()) && !briefing;
        // The division's commander first: the regiment's ÐšÐŸ moves at the same time as his (pl_rssp_1980 Â§ 83).
        if (div_on_ && div_posts_.Ready()) {
            for (const PostEvent& ev : div_posts_.Decide(DivisionFormation(), runner_->Time(), attacks, quiet)) Note("the division's posts: " + ev.text);
        }
        for (const PostEvent& ev : posts_.Decide(Formation(), runner_->Time(), attacks, quiet)) Note("the regiment's posts: " + ev.text);
    }
    // The moves carried out: the ÐšÐŸ's column on the roads, the net worked from the Ð¢ÐŸÐ£ while it moves, the battery told
    // on the regiment's net where the post in control is (pl_rssp_1980 Â§ 84).
    void StepPosts() {
        if (!posts_on_ || !posts_.Ready()) return;
        ScenarioRunner& r = *runner_;
        // The battery has set off for its task's area: the regiment's commander has it there from now (OurBatteryAt).
        if (const Battery* b = r.GetBattery(); b != nullptr && r.HasTask()) {
            const Battery::Mode m = b->CurrentMode();
            if (m == Battery::Mode::Forming || m == Battery::Mode::Marching) posts_march_to_ = r.Task().main;
        }
        if (div_on_ && div_posts_.Ready()) {
            for (const PostEvent& ev : div_posts_.Step(r.Time())) {
                Note("the division's posts: " + ev.text);
                const RegimentPost* p = div_posts_.Find(ev.post);
                if (p != nullptr && ev.kind == PostEvent::Kind::Arrived) PlaceDivisionPost(*p);
                if (p != nullptr && ev.kind == PostEvent::Kind::Closed) MoveTheatrePosts(*p, div_data_, "road");
            }
        }
        for (const PostEvent& ev : posts_.Step(r.Time())) {
            const RegimentPost* p = posts_.Find(ev.post);
            if (p == nullptr) continue;
            Note("the regiment's posts: " + ev.text);
            const bool kp = ev.post == "regiment_kp";
            if (ev.kind == PostEvent::Kind::Closed) MoveTheatrePosts(*p, posts_data_, "road");
            if (ev.kind == PostEvent::Kind::Closed && kp) {
                if (nav::SessionNav* nav = r.MutableNav()) nav->MutableAnchors().Put(kKpNextId, "point", MapPoint{p->to.x, p->to.y}, p->to_name);
                SendCpColumn(kKpNextId);
                const RegimentPost* c = posts_.Control();
                if (c != nullptr && c != p) {
                    r.SetRegimentNetFrom(&c->at);
                    TellControl(*c, "Regiment to the battery: the " + posts_.Abbr("regiment_kp") + " is closing down to move; control from the " +
                                        posts_.Abbr(c->post) + ", " + c->name + ".");
                }
            } else if (ev.kind == PostEvent::Kind::Arrived) {
                PlacePost(*p);
            } else if (ev.kind == PostEvent::Kind::Opened && kp && !p->out) {
                r.SetRegimentNetFrom(nullptr);
                TellControl(*p, "Regiment to the battery: the " + posts_.Abbr("regiment_kp") + " is open at " + p->name + "; work the " +
                                    posts_.Abbr("regiment_kp") + ".");
            }
        }
        FollowPostsStruck(false);
    }
    // 21.4: a post struck in the air war (an object of its own there at or below kStandsAbove) is out of action until
    // repaired: the other post takes control and tells the battery on the regiment's net; back, the ÐšÐŸ takes it again.
    // `start`: as the session begins or resumes, said only in the notes.
    void FollowPostsStruck(bool start) {
        if (!posts_on_ || !posts_.Ready() || !campaign_) return;
        const airwar::TheatreDef& th = campaign_->Data().theatre;
        bool changed = start;
        for (const RegimentPost& p : posts_.Posts()) {
            const command::PostSitingRule* rule = posts_data_.Find(p.post);
            std::vector<std::string> ids{p.anchor};
            if (rule != nullptr) ids.insert(ids.end(), rule->also_places.begin(), rule->also_places.end());
            bool any = false, out = false;
            for (const std::string& id : ids) {
                if (th.IndexOf(id) < 0) continue;
                any = true;
                out = out || Function(id) <= kStandsAbove;
            }
            if (!any || !posts_.SetOut(p.post, out)) continue;
            changed = true;
            const std::string abbr = posts_.Abbr(p.post);
            Note("the regiment's posts: the " + abbr + (out ? " struck out of action" : " repaired"));
            const RegimentPost* c = posts_.Control();
            if (c == nullptr) continue;
            if (out && c->post != p.post) {
                runner_->SetRegimentNetFrom(&c->at);
                if (!start) TellControl(*c, "Regiment to the battery: the " + abbr + " is out of action; control from the " + posts_.Abbr(c->post) + ", " +
                                    c->name + ".");
            } else if (!out && c->post == p.post) {
                runner_->SetRegimentNetFrom(nullptr);
                if (!start) TellControl(*c, "Regiment to the battery: the " + abbr + " is back in action at " + c->name + "; work the " + abbr + ".");
            }
        }
        // 21.5: with every post out of action nobody sends on the regiment's command net: the battery hears nothing.
        if (!changed) return;
        const RegimentPost* c = posts_.Control();
        const bool all_out = c == nullptr || c->out;
        if (runner_->SetRegimentOffAir(all_out, all_out ? "the regiment's ÐšÐŸ and Ð¢ÐŸÐ£ out of action" : "a post of the regiment's back in action"))
            Note(std::string("the regiment's posts: the command net ") + (all_out ? "silent: every post out of action" : "on the air again"));
    }
    void TellControl(const RegimentPost& c, const std::string& text) {
        if (!runner_->RegimentTellsControlPost(c.anchor, c.name, c.at, text, kRegimentTellsS)) Note("not told (no R-111 in the session): " + text);
    }
    // The ÐšÐŸ's column there (or never sent: its move ends at the reckoned time).
    bool ColumnThere() {
        if (cp_going_.empty()) return true;
        if (cp_overland_s_ >= 0.0) {
            if (runner_->Time() < cp_overland_s_) return false;
        } else {
            const nav::SessionNav* nav = runner_->Nav();
            const nav::Mover* m = nav != nullptr ? nav->GetMovers().Find(kRegimentColumnId) : nullptr;
            if (m != nullptr && m->state != nav::MoverState::Arrived) return false;
        }
        cp_going_.clear();
        cp_overland_s_ = -1.0;
        return true;
    }
    // The division's posts, sited and moved by its commander against his regiments where the ground war has them
    // (post_siting.json's "superior"): only with the ground war on, else they stand at their places as before.
    void SiteDivisionPosts(const MissionSessionDef& d, const command::SitingGround& g) {
        div_on_ = false;
        if (div_data_.posts.empty() || !campaign_ || campaign_->Ground() == nullptr || div_data_.unit.empty()) return;
        if (DivisionFormation().batteries.empty()) {
            Note("the division's posts: none of the " + div_data_.unit + "'s troops in the ground war; its posts stand at their places");
            return;
        }
        div_on_ = true;
        div_posts_.Init(div_data_, g, [this](const Vec3& a, const Vec3& b) { return PostDriveS(a, b); },
                        [this](const std::string& post, const Vec3& at, std::string& name) {
                            name = PlaceName(at);
                            const command::PostSitingRule* rule = div_data_.Find(post);
                            return rule != nullptr && !rule->place.empty() ? rule->place : "div_" + post;
                        });
        const PostFormation f = DivisionFormation();
        std::vector<RegimentPost> ps;
        if (d.battery != nullptr) {
            for (const BatteryState::SavedPost& sp : d.battery->posts) {
                if (div_data_.Find(sp.post) == nullptr) continue;
                RegimentPost p;
                p.post = sp.post;
                p.anchor = sp.anchor;
                p.name = sp.name;
                p.at = Vec3{sp.east_m, sp.north_m, 0.0};
                p.since_s = (sp.since_h - h0_) * 3600.0;
                p.moves = sp.moves;
                p.sited_for = f.Centre();
                p.reason = "where the division's commander had it";
                ps.push_back(p);
            }
        }
        if (!ps.empty()) {
            div_posts_.Restore(ps, &f);
        } else {
            div_posts_.SiteAll(f, 0.0);
        }
        Note("the division's commander has " + std::to_string(f.batteries.size()) + " of his regiments forward (the first echelon, or all where none is) round " + PlaceName(f.Centre()));
        for (const RegimentPost& p : div_posts_.Posts()) {
            PlaceDivisionPost(p);
            Note("the division's " + div_posts_.Abbr(p.post) + (ps.empty() ? " sited at " : " stands at ") + p.name + ": " + p.reason +
                 (p.has_reserve ? "; its reserve area " + p.reserve_name : std::string()));
        }
    }
    // A division's post's place on the session's roads and in the pipeline, with the places that stand with it.
    void PlaceDivisionPost(const RegimentPost& p) {
        nav::SessionNav* nav = runner_->MutableNav();
        const command::PostSitingRule* rule = div_data_.Find(p.post);
        std::vector<std::string> places{p.anchor};
        if (rule != nullptr) places.insert(places.end(), rule->also_places.begin(), rule->also_places.end());
        for (const std::string& id : places) {
            if (nav != nullptr) nav->MutableAnchors().Put(id, "place", MapPoint{p.at.x, p.at.y}, p.name);
            if (net_ && campaign_) net_->MovePlace(id, campaign_->Now(), ToTheatre(p.at));
        }
        MoveTheatrePosts(p, div_data_, "there");
    }
    // The air war's objects that are this post (its place and the places that stand with it, by id: the division's air
    // defence control point): where its commander has put it, or on the road. The enemy aims at what it last saw of them.
    void MoveTheatrePosts(const RegimentPost& p, const command::PostSitingData& data, const std::string& stage) {
        if (!campaign_) return;
        const command::PostSitingRule* rule = data.Find(p.post);
        std::vector<std::string> places{p.anchor};
        if (rule != nullptr) places.insert(places.end(), rule->also_places.begin(), rule->also_places.end());
        const airwar::TheatreDef& th = campaign_->Data().theatre;
        for (const std::string& id : places) {
            const int i = th.IndexOf(id);
            if (i < 0) continue;
            const airwar::ObjectState& st = campaign_->Truth()[static_cast<std::size_t>(i)];
            const Vec3 to = ToTheatre(p.at);
            // Already so (a load's replay put it there): nothing to record.
            if (stage == "there" ? st.march == 0 && std::hypot(st.pos.x - to.x, st.pos.y - to.y) < 50.0 : st.march == 2) continue;
            if (campaign_->MoveOwnPost(id, stage, to)) Note("the air war's " + th.objects[static_cast<std::size_t>(i)].name + (stage == "road" ? " on the road" : " moved with the post"));
        }
    }
    // The division's battle formation as its commander has it: his regiments where the ground war has them (a formation's
    // regiments, or a formation that is itself one), the direction away from the enemy.
    PostFormation DivisionFormation() const {
        PostFormation f;
        if (!campaign_ || campaign_->Ground() == nullptr) return f;
        const groundwar::GroundWar& w = *campaign_->Ground();
        const command::OrderOfBattle& oob = w.Data().ours.oob;
        // The posts' depth is from the forward edge (fm_100_2_1_1984 p. 3-11): sited by the first-echelon regiments where
        // there are any, not dragged back by a reserve; the artillery stands behind and is not counted.
        std::vector<Vec3> line, all;
        for (const groundwar::Formation& fm : w.Formations()) {
            if (fm.unit.side != groundwar::Side::Ours || fm.spent || !oob.Under(fm.unit.id, div_data_.unit)) continue;
            bool any = false;
            for (int k = 0; k < fm.regiment_count; ++k) {
                const groundwar::Regiment& rg = w.Regiments()[static_cast<std::size_t>(fm.first_regiment + k)];
                if (rg.support) continue;
                all.push_back(FromTheatre(rg.pos));
                if (rg.first) line.push_back(all.back());
                any = true;
            }
            if (any) continue;
            all.push_back(FromTheatre(fm.pos));
            if (fm.role == groundwar::DeployRole::FirstEchelon || fm.role == groundwar::DeployRole::FlankScreen) line.push_back(all.back());
        }
        f.batteries = line.empty() ? all : line;
        f.away = posts_away_;
        if (!f.batteries.empty() && !campaign_->FrontLine().Empty()) {
            const Vec3 c = f.Centre();
            const auto depth = [this](const Vec3& p) {
                const airwar::FrontPlace pl = campaign_->FrontLine().Place(ToTheatre(p));
                return pl.side * pl.distance_m;
            };
            const double gx = depth(c + Vec3{2000.0, 0.0, 0.0}) - depth(c - Vec3{2000.0, 0.0, 0.0});
            const double gy = depth(c + Vec3{0.0, 2000.0, 0.0}) - depth(c - Vec3{0.0, 2000.0, 0.0});
            const double n = std::hypot(gx, gy);
            if (n > 100.0) f.away = Vec3{gx / n, gy / n, 0.0};
            f.front_m = &FrontM;
            f.front_ctx = this;
        }
        return f;
    }
    // The regiment's battle formation as its commander has it: the battery played (OurBatteryAt) and the regiment's
    // other batteries within reach of a post's sets, and the direction away from the enemy (the line of contact's).
    PostFormation Formation() const {
        PostFormation f;
        const Vec3 ours = OurBatteryAt();
        f.batteries.push_back(ours);
        if (!OursAtRest()) f.positions.push_back(ours);
        if (campaign_) {
            const airwar::TheatreDef& th = campaign_->Data().theatre;
            for (const std::string& id : posts_data_.batteries) {
                for (std::size_t i = 0; i < th.objects.size(); ++i) {
                    if (th.objects[i].id != id) continue;
                    const Vec3 at = FromTheatre(campaign_->Truth()[i].pos);
                    if (std::hypot(at.x - ours.x, at.y - ours.y) > posts_data_.formation_m) continue;
                    f.batteries.push_back(at);
                    f.positions.push_back(at);
                }
            }
        }
        f.away = posts_away_;
        if (campaign_ && !campaign_->FrontLine().Empty()) {
            const Vec3 c = f.Centre();
            const auto depth = [this](const Vec3& p) {
                const airwar::FrontPlace pl = campaign_->FrontLine().Place(ToTheatre(p));
                return pl.side * pl.distance_m;
            };
            const double gx = depth(c + Vec3{2000.0, 0.0, 0.0}) - depth(c - Vec3{2000.0, 0.0, 0.0});
            const double gy = depth(c + Vec3{0.0, 2000.0, 0.0}) - depth(c - Vec3{0.0, 2000.0, 0.0});
            const double n = std::hypot(gx, gy);
            if (n > 100.0) f.away = Vec3{gx / n, gy / n, 0.0};
            f.front_m = &FrontM;
            f.front_ctx = this;
        }
        return f;
    }
    static double FrontM(const void* ctx, const Vec3& p) {
        const MissionSession* s = static_cast<const MissionSession*>(ctx);
        const airwar::FrontPlace pl = s->campaign_->FrontLine().Place(s->ToTheatre(p));
        return pl.side > 0.0 ? pl.distance_m : 0.0;
    }
    // Where the regiment's commander has the battery played: where it stands, or once it is on the march to its task's
    // area, that area (the ÐšÐŸ follows its batteries, pl_rssp_1980 Â§ 83: it is not sited at an area the battery has not
    // been ordered to, nor dragged along the march's every bound).
    Vec3 OurBatteryAt() const {
        const ScenarioRunner& r = *runner_;
        const nav::SessionNav* nav = r.Nav();
        if (r.HasTask() && nav != nullptr && !posts_march_to_.empty() && posts_march_to_ == r.Task().main) {
            if (const nav::Anchor* a = nav->GetAnchors().Find(r.Task().main)) return Vec3{a->at.east_m, a->at.north_m, 0.0};
        }
        const Vec3 c = BatteryCentre();
        return Vec3{c.x, c.y, 0.0};
    }
    // The battery relieved and gone to rest at the regiment's rear (on its way there, resting, or rested and not yet given
    // another task): not a firing position the posts keep clear of, for it rests by the Ð¢ÐŸÐ£. Before it sets off it stands
    // at its firing position still.
    bool OursAtRest() const {
        const ScenarioRunner& r = *runner_;
        if (!r.HasTask() || relief_d_.task.id.empty() || r.Task().id != relief_d_.task.id) return false;
        return relief_state_ == Relief::None || rest_until_s_ >= 0.0 || posts_march_to_ == r.Task().main;
    }
    // A post's drive between two places on the roads (the staff's cars), else across country.
    double PostDriveS(const Vec3& a, const Vec3& b) const {
        const nav::SessionNav* nav = runner_->Nav();
        const nav::Mobility* mob =
            nav != nullptr ? nav->MobilityClasses().Find(brief_.present ? brief_.regiment.car_mobility : std::string("truck")) : nullptr;
        const double straight = std::hypot(b.x - a.x, b.y - a.y);
        if (mob == nullptr) return straight / kPostOverlandMps;
        nav::RouteRequest q;
        q.from = MapPoint{a.x, a.y};
        q.to = MapPoint{b.x, b.y};
        q.mobility = mob;
        q.swim = false;
        const nav::Route route = nav->Graph().Find(q);
        if (route.found) return route.time_s;
        return straight / (mob->cross_country_mps > 0.0 ? mob->cross_country_mps : kPostOverlandMps);
    }
    // A place as the staff writes it: "the woods 2.3 km north-east of Lazne".
    std::string PlaceName(const Vec3& at) const {
        const nav::SessionNav* nav = runner_->Nav();
        if (nav == nullptr) return "a place";
        command::SitingGround g;
        g.graph = &nav->Graph();
        g.country = &nav->Country();
        const std::string ground = command::detail::GroundAt(g, at.x, at.y) == nav::Ground::Woods ? "the woods" : "open ground";
        const CountrySettlementDef* best = nullptr;
        double bd = 1e18;
        for (const CountrySettlementDef& st : nav->Country().settlements) {
            const double dd = std::hypot(at.x - st.centre.east_m, at.y - st.centre.north_m);
            if (dd < bd) {
                bd = dd;
                best = &st;
            }
        }
        if (best == nullptr) return ground;
        static const char* const kPoints[8] = {"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"};
        double az = RadToDeg(std::atan2(at.x - best->centre.east_m, at.y - best->centre.north_m));
        if (az < 0.0) az += 360.0;
        const int k = static_cast<int>(std::lround(az / 45.0)) % 8;
        char b[200];
        std::snprintf(b, sizeof(b), "%s %.1f km %s of %s", ground.c_str(), bd / 1000.0, kPoints[k], best->name.c_str());
        return b;
    }
    // Where the battery commander drives to for the briefing: where he believes the post in control is.
    MapPoint DriveTo(const MapPoint& actual) const {
        if (!posts_on_ || drive_on_ || runner_->BelievedRegimentCp().empty()) return actual;
        const Vec3& b = runner_->BelievedRegimentCpAt();
        return MapPoint{b.x, b.y};
    }
    // He came to where he believed the post was and it is not there: a guide left at its old place sends him on, else he
    // asks the way on the regiment's net. True: on the road again.
    bool SendOn() {
        const nav::SessionNav* nav = runner_->Nav();
        const nav::Anchor* cp = nav != nullptr ? nav->GetAnchors().Find(CpPlace()) : nullptr;
        if (cp == nullptr || drive_on_) return false;
        if (std::hypot(cp->at.east_m - drive_to_.east_m, cp->at.north_m - drive_to_.north_m) < kFoundPostM) return false;
        const RegimentPost* guide = posts_.GuideAt(Vec3{drive_to_.east_m, drive_to_.north_m, 0.0}, runner_->Time(), kFoundPostM);
        Note(std::string("the battery commander found the regiment's post gone from ") + runner_->BelievedRegimentCpName() +
             (guide != nullptr ? ": the guide left there sends him on to " : ": nobody there; he asks the way on the regiment's net and drives on to ") +
             cp->name);
        ++sent_on_;
        drive_on_ = true;
        if (StartDrive(false)) return true;
        drive_on_ = false;
        return false;
    }
    // At the post in control: he knows where it stands now.
    void KnowControlPost() {
        if (const RegimentPost* c = posts_.Control()) runner_->SetBelievedRegimentCp(c->anchor, c->name, c->at, true);
    }

    // The briefing as a scene: its items in order, each said by its officer, heard by the battery commander there.
    void HoldBriefing() {
        brief_held_ = true;
        ++briefings_held_;
        ScenarioRunner& r = *runner_;
        std::map<std::string, std::string> f;
        const int day = static_cast<int>(std::floor((std::max(0.0, r.Def().clock_start_s) + r.Time()) / 86400.0)) + 1;
        f["summary"] = day <= 1 ? std::string("The regiment is at war from today.") : "Day " + std::to_string(day) + " of the war; the batteries' combat reports are in.";
        f["enemy"] = r.HasTask() && !r.Task().habits.empty() ? r.Task().habits : std::string("as on your situation maps.");
        f["task"] = r.HasTask() ? r.Task().task_text : std::string("your task stands");
        f["area"] = r.HasTask() ? r.PlaceNameOf(r.Task().main) : std::string("as it is");
        f["ready"] = r.HasTask() && r.TaskReceivedS() >= 0.0 ? Clock(r.TaskPlan().ready_by_s) : std::string("as ordered");
        f["own_air"] = "Our aviation flies by the plan of cooperation: its corridors and hours are on it.";
        f["code_changes"] = CodeChanges(r.Time());
        double t = r.Time();
        if (net_ && campaign_ && campaign_->Lines().Enabled()) {
            const auto word=net_->LastSignals("rgt_commander",campaign_->Now());
            r.AddSceneLine({"regiment_briefing",t,Speaker("rgt_commander"),"signals_watch",
                word.empty()?"No current sector return on file.":word});
            t+=brief_.regiment.line_s;
        }
        for (const BriefingItem& it : brief_.regiment.items) {
            r.AddSceneLine({"regiment_briefing", t, Speaker(it.by), it.id, FillLine(it.en, f)});
            t += brief_.regiment.line_s;
            if (it.id != "summing_up") continue;
            for (const std::string& l : summing_lines_) {  // O5: the battery's marks, each with its reason
                r.AddSceneLine({"regiment_briefing", t, Speaker(r.Grading().speaker), "summing_up_grade", l});
                t += brief_.regiment.line_s;
            }
            if (seams_ && summing_lines_.empty()) {
                r.AddSceneLine({"regiment_briefing",t,Speaker(it.by),"works_return",r.Positions().Summary(h0_+r.Time()/3600.)});
                t+=brief_.regiment.line_s;
            }
            summing_lines_.clear();
        }
        brief_end_s_ = t;
    }
    std::string CodeChanges(double now_s) const {
        const command::IffSchedule* codes = runner_->IffCodes();
        if (codes == nullptr) return "the times on the table";
        const double now_h = (std::max(0.0, runner_->Def().clock_start_s) + now_s) / 3600.0;
        std::string out;
        for (const command::IffSchedule::Change& c : codes->Changes()) {
            if (c.from_h <= now_h || c.from_h > now_h + 30.0) continue;
            const long long m = static_cast<long long>(std::llround(c.from_h * 60.0)) % (24 * 60);
            char b[16];
            std::snprintf(b, sizeof(b), "%02lld:%02lld", m / 60, m % 60);
            out += (out.empty() ? "" : ", ") + std::string(b);
        }
        return out.empty() ? std::string("the times on the table") : out;
    }
    // The papers handed to him at the briefing's end (D5: the code table only so): into his map case; the code table
    // carries the battery to the end of tomorrow.
    void HandOutPapers() {
        papers_given_ = true;
        ScenarioRunner& r = *runner_;
        const double now = r.Time();
        table_until_s_ = NextHourS(now + 1.0, 0.0) + 86400.0;
        if (seams_) r.GivePaper({"works_return:"+std::to_string(briefings_held_),r.Cmdr(),now,
            "Evening assessment / works",r.Positions().Summary(h0_+now/3600.),"Regiment duty officer"});
        for (const BriefingPaper& pp : brief_.regiment.papers) {
            HeldPaper paper;
            paper.id = pp.id + ":" + std::to_string(briefings_held_);
            paper.station = r.Cmdr();
            paper.time_s = now;
            paper.title = pp.title;
            paper.from = Speaker(pp.by) + ", at the regiment's briefing";
            if (pp.id == "code_table") {
                paper.text = "Kremniy-2M: the filters change at " + CodeChanges(now) + ". Valid to 24:00 tomorrow. Signed for.";
            } else if (pp.id == "cooperation_plan") {
                paper.text = "Our aviation: corridors and hours as drawn; the sky shared with the fighter regiments by the regiment's order.";
            } else {
                paper.text = "The battery net and the regiment's command net: call signs and frequencies of the day.";
            }
            r.GivePaper(paper);
        }
        r.SetCodeTableUntil(table_until_s_);
    }
    // The state radio's morning news: a broadcast to whoever hears a radio, in each of our runners.
    double NextNewsS(double t) const {
        double best = -1.0;
        for (double h : brief_.news.at_local_h) {
            const double s = NextHourS(t, h);
            if (best < 0.0 || s < best) best = s;
        }
        return best;
    }
    void StepNews() {
        ScenarioRunner& r = *runner_;
        const double now = r.Time();
        if (next_news_s_ < 0.0 || now + 1e-9 < next_news_s_) return;
        std::string items;
        for (const DeliveryDef& d : r.Deliveries()) {
            if (d.means != DeliveryMeans::Broadcast || d.after_s <= last_news_s_ || d.after_s > now) continue;
            items += (items.empty() ? "" : " ") + d.words;
        }
        DeliveryDef d;
        d.id = "news:" + std::to_string(++news_given_);
        d.after_s = now;
        d.means = DeliveryMeans::Broadcast;
        d.from = brief_.news.from;
        d.words = brief_.news.opening + " " + (items.empty() ? brief_.news.quiet : items);
        r.AddDeliveries({d});
        if (osa_) osa_->AddDeliveries({d});
        last_news_s_ = now;
        next_news_s_ = NextNewsS(now + 60.0);
    }
    // The Osa beside the post (O3): one sky, the post's (its targets copied in order and followed); the battery's net
    // between them as BatteryLink has it; the combat order as it reached the Osa's commander (his card in person only if
    // he came to the battery commander; his notes of the radio's order); the regiment's code table with the card.
    void SyncOsa() {
        ScenarioRunner& post = *runner_;
        ScenarioRunner& osa = *osa_;
        osa.KeepRunningTo(post.Def().time_limit_s);  // O7: a later task lengthens the post's session; the Osa's with it
        const std::vector<ScenarioTarget>& pt = post.Def().targets;
        if (pt.size() > osa.Def().targets.size()) {
            std::vector<ScenarioTarget> add(pt.begin() + static_cast<std::ptrdiff_t>(osa.Def().targets.size()), pt.end());
            std::string why;
            if (!osa.AddTargets(add, "the post's sky", &why)) Note("the Osa's sky: " + why);
        }
        osa.MirrorTargets(post);
        for (const ScenarioRunner::LinkedDesignation& d : post.TakeLinkedDesignations()) {
            if (d.callsign == osa_callsign_) osa.RelayDesignation(d.mark, d.start_s, d.end_s);
        }
        osa.SetPostNetUp(post.PostBatteryNetUp());
        post.SetExternalOnNet(osa_callsign_, osa.HearsBatteryNet());  // 21.5: the post's clock for it
        for (const auto& m : post.TakeMessengerTold()) {
            if (m.first == osa_callsign_) osa.HearMessengerFromPost(m.second);
        }
        osa.HearPostOutOfAction(post.PostCommandLost());  // 21.5: the next senior
        for (const std::string& cs : osa.TakeCommandTaken()) post.ExternalTookCommand(cs);
        for (const std::string& cs : post.TakeCommandTaken()) osa.HearCommandTaken(cs);
        for (int to : post.TakeBatteryNetOrders()) osa.HearBatteryNetOrder(to);
        osa.HearLinkedOrderEvents(post.TakeLinkedOrderEvents());  // Â«Ðš Ð¼Ð°Ñ€ÑˆÑƒ!Â» and the rest, to its commander
        for (const EmissionRegime& er : post.TakeBatteryEmissionOrders()) osa.HearBatteryEmissionOrder(er);
        for (const std::string& az : osa.TakeArmAttackReports()) post.HearArmAttackReport(osa_callsign_, az);
        for (int number : osa.TakeReadbacks()) post.HearReadback(osa_callsign_, number);
        for (const ScenarioRunner::LinkReport& rep : osa.TakeOwnReports()) {
            if (rep.kind == BatteryFire::Event::Kind::Hit) post.DestroyTarget(rep.target, osa_callsign_);
            post.HearBatteryReport(rep);
        }
        for (const ScenarioRunner::LinkReport& rep : post.TakeNetReports()) {
            if (rep.kind == BatteryFire::Event::Kind::Hit) osa.DestroyTarget(rep.target, rep.callsign);
            osa.HearBatteryReport(rep);
        }
        const Launcher* l = osa.GetLauncher();
        std::string target = osa.BatteryTarget();
        if (!target.empty() && !osa.TargetAlive(target)) target.clear();
        post.SetExternalLauncherState(osa_callsign_, l != nullptr ? l->LoadedCount() : -1, target, osa.Tracking());
        // The Osa stands where the post's battery has its launcher (the battery's moves are the post's).
        if (const Battery* b = post.GetBattery()) {
            if (const Battery::Vehicle* v = b->Find(osa_callsign_)) {
                const Vec3 d = v->position - osa.UnitPosition();
                if (d.HorizontalLength() > (v->bay.assigned ? .001 : 1.0)) osa.SetUnitPosition(v->position);
                // Its hull faces the way it drives, and moving it is not halted: the halt's Qc and orientation go with the
                // move, and the crew chief surveys again at the next halt. Before, the march carried it with
                // vehicle_stopped still set, the first halt's Qc 00-00 kept for ever, and the gyro set to it never agreed
                // with the hull's new heading: Â«ÐžÑ€Ð¸ÐµÐ½Ñ‚Ð¸Ñ€Ð¾Ð²Ð°Ñ‚ÑŒ Ð¼Ð°ÑˆÐ¸Ð½Ñƒ!Â» every two minutes (the owner's campaign, 2 Dec 2026).
                if (v->speed_mps > 0.1) osa.SetUnitHeading(v->heading_deg);
                ConsoleData& oc = osa.Console();
                if (oc.equipment.HasInput("vehicle_stopped")) oc.equipment.SetInput("vehicle_stopped", v->speed_mps <= 0.1);
            }
        }
        // Track O, O4: the fire mode said on the net; the spot its commander chose (the post's battery drives it there), its
        // place in the formation and whether it is deployed, and his report of his spot on the net.
        for (const std::string& mode : post.TakeFireModeOrders()) osa.HearFireModeOrder(mode);
        for (const Vec3& p : osa.TakeSpotMoves()) post.MoveLauncherSpot(osa_callsign_, p);
        if (const Battery* b = post.GetBattery()) {
            if (const Battery::Vehicle* v = b->Find(osa_callsign_)) osa.SetFormationPlace(v->deployed, v->has_slot, v->slot);
        }
        for (const std::string& grid : osa.TakeSpotReports()) post.HearLauncherSpot(osa_callsign_, grid);
        // The combat order's gathering: the Osa's commander called over, the lines he hears there, his card at its end.
        const ScenarioRunner::Gathering& g = post.CurrentGathering();
        const double near_m = std::max(brief_.battery.gather_m, 1.0);
        if (g.id != gathering_seen_ && g.end_s >= 0.0) {
            gathering_seen_ = g.id;
            osa.GoToGathering(g.at, "the combat order " + g.way, g.call_from, g.call);
        }
        // He is seen coming: the battery commander waits for him (capped) before he begins.
        post.ComingToGathering(osa_callsign_, g.end_s >= 0.0 && osa.CommanderGoingToGathering() && !osa.CommanderNear(g.at, near_m));
        const std::vector<SceneLine>& lines = post.SceneLines();
        for (; scene_seen_ < lines.size(); ++scene_seen_) {
            const SceneLine& sl = lines[scene_seen_];
            if (sl.scene != "battery_order" || !osa.CommanderNear(g.at, near_m)) continue;
            SceneLine heard = sl;
            heard.at_s = osa.Time();
            osa.AddSceneLine(heard);
        }
        // O2: the battery's march the post planned: the Osa's route card from it.
        if (const nav::MarchPlan* mp = post.MarchPlanned()) {
            if (mp->move_off_s != osa_route_s_ || mp->end_s != osa_route_end_s_) {
                osa_route_s_ = mp->move_off_s;
                osa_route_end_s_ = mp->end_s;
                osa.TakeRouteCard(*mp);
            }
        }
        const command::SectorCard* c = post.SectorCardOf(osa_callsign_);
        if (c != nullptr && c->given_s > osa_card_s_ + 1e-9) {
            osa_card_s_ = c->given_s;
            if (c->written) {
                osa.TakeSectorCard(*c, "written down by himself from the battery net");
            } else if (g.end_s >= 0.0 && std::fabs(g.end_s - c->given_s) < 1.0) {
                if (osa.CommanderNear(g.at, near_m)) {
                    osa.TakeSectorCard(*c, "the battery commander, in person (" + g.way + ")");
                    osa.SetCodeTableUntil(table_until_s_);
                } else {
                    const std::string text = "the commander of " + osa_callsign_ + " was not at the battery commander's: no card, no code table";
                    Note(text);
                    osa.NoteInLog(osa.Cmdr(), "the combat order", text);
                }
                osa.GatheringOver();
            } else {
                osa.TakeSectorCard(*c, "the battery commander, with the combat order");
            }
        }
        if (!osa_table_out_ && osa.CodeTableRunOut()) {
            osa_table_out_ = true;
            Note("the Osa's identification code table ran out at " + Clock(osa.Time()) + ": its crew stays on the table's last code");
        }
        // The combat order said by radio in short form: the enemy's radio intercept may hear it.
        for (int n = post.TakeRadioOrders(); n > 0; --n) {
            Note("the combat order said by radio in short form at " + Clock(post.Time()) + ": the enemy's intercept may hear it");
            if (campaign_) {
                airwar::Transmission tx;
                tx.h = campaign_->Now();
                tx.intercept = 1.0;
                tx.key = "battery_combat_order_" + std::to_string(++radio_orders_heard_);
                tx.extra = true;
                campaign_->NoteTransmissions({tx});
            }
        }
    }

    // ---- Track O, O7: the officers' redeployments in the session.
    static constexpr const char* kReserveId = "regiment_reserve_battery";  // the reserve battery's column among the movers
    static constexpr int kReserveVehicles = 6;      // sam3d: four launchers, the PU-12M and the TZM (a game value)
    static constexpr double kReserveSpacingM = 50.0;  // sam3d: as the regiment's column
    static constexpr double kRestReadyM = 1500.0;   // sam3d: at the rest place within this, the battery rests

    // The facts the officers' redeployments read, in the session's frame: the war's enemy (the doctrine profile's key);
    // where the regiment has the battery (the held task's main position); the raids, the counterattack and a threatened
    // sector as the watch had them reach the regiment; the battery's ready report as the post sent it; and its radars off
    // the air as the regiment knows it (RadarWord: their reports wrecked, or their silence).
    void FillO7(RegimentPicture& p) const {
        if (!runner_) return;
        const ScenarioRunner& r = *runner_;
        p.now_h = campaign_ ? campaign_->Now() : h0_ + r.Time() / 3600.0;
        p.adversary = faction_;
        if (r.HasTask()) {
            const nav::SessionNav* nav = r.Nav();
            if (const nav::Anchor* a = nav != nullptr ? nav->GetAnchors().Find(r.Task().main) : nullptr) {
                p.has_battery_at = true;
                p.battery_at = Vec3{a->at.east_m, a->at.north_m, 0.0};
            }
        }
        if (campaign_) {
            for (RegimentPicture::Raid& x : p.raids) x.at = FromTheatre(x.at);
            if (p.has_counterattack_at) p.counterattack_at = FromTheatre(p.counterattack_at);
            if (p.has_threatened_at) p.threatened_at = FromTheatre(p.threatened_at);
        }
        FillRebuilds(p);
        p.ready_report_h = in_line_h_;
        p.missiles_reported = r.LastReportMissiles();
        radar_word_.Fill(p, p.now_h);  // our radars off the air as their reports and their silence told the regiment
    }
    // 14.6: the session's road bridges down and being rebuilt, as the regiment has them: the word that one is down reaches
    // it as the word it passes to the battery does (kRegimentTellsS after), and the engineers' expected end is the war's
    // repair rule with full means (air_war/campaign.hpp's Repair: a wreck back at repair.restored_function after its
    // repair_h, then 1 / repair_h an hour) to the supply lines' bridge_open. One the war never repairs is no rebuild.
    void FillRebuilds(RegimentPicture& p) const {
        if (!campaign_) return;
        const airwar::AirWarData& d = campaign_->Data();
        const double open_at = d.tuning.Get("logistics.bridge_open");
        const double restored = d.tuning.Get("repair.restored_function");
        for (const OurBridge& b : bridges_) {
            if (b.open || b.down_s < 0.0) continue;
            const airwar::TheatreObject& o = d.theatre.objects[b.index];
            const airwar::ObjectState& st = campaign_->Truth()[b.index];
            if (o.repair_h <= 0.0) continue;
            RegimentPicture::Rebuild x;
            x.object = b.object;
            x.name = b.name;
            if (const nav::SessionNav* nav = runner_->Nav()) {  // the place standing at it (the chain's, kesmark_bridges)
                for (const nav::Anchor& a : nav->GetAnchors().All()) {
                    if (a.theatre_object == b.object && x.place.empty()) x.place = a.id;
                }
            }
            x.at = FromTheatre(st.pos);
            x.down_h = h0_ + b.down_s / 3600.0;
            x.reached_h = x.down_h + kRegimentTellsS / 3600.0;
            if (x.reached_h > p.now_h + 1e-9) continue;  // the word not at the regiment yet
            double f = st.function, done = p.now_h;
            if (f <= 0.0 && st.wrecked_h >= 0.0) {
                done = std::max(p.now_h, st.wrecked_h + o.repair_h);
                f = restored;
            }
            x.done_h = done + std::max(0.0, open_at - f) * o.repair_h;
            p.rebuilds.push_back(x);
        }
    }
    // The battery's first ready report at a position since it last rested is when it went into line there.
    void FollowReadyReports() {
        const double s = runner_->LastReportS();
        if (s < 0.0 || s <= report_seen_s_ + 1e-9) return;
        report_seen_s_ = s;
        if (relief_state_ != Relief::None) return;  // its report at the rest place: not in line
        if (in_line_h_ < 0.0) in_line_h_ = h0_ + s / 3600.0;
    }
    // The regiment sends its reserve battery to relieve ours (sam3d after vr_1982_volny_ad_restoration: units moved from
    // depth to restore a worn one): its column on the roads from where it stands to our battery's position, the
    // regiment's word on its net; our battery gets the march to rest once the reserve is there. No road: no relief.
    bool StartRelief(const TaskingDecision& d, double fact_s) {
        ScenarioRunner& r = *runner_;
        nav::SessionNav* nav = r.MutableNav();
        const auto no = [this](const std::string& why) {
            Note("the regiment's relief not sent: " + why);
            regiment_->ReliefDone();
            return false;
        };
        if (nav == nullptr || !r.HasTask()) return no("no roads in the session");
        if (relief_state_ != Relief::None) return no("a relief is under way already");
        nav::SessionMoverDef col;
        col.id = kReserveId;
        col.kind = "convoy";
        col.mobility = ScenarioRunner::kLauncherMobility;
        col.from = d.reserve_from;
        col.to = r.Task().main;
        col.depart_s = r.Time();
        col.vehicles = kReserveVehicles;
        col.spacing_m = kReserveSpacingM;
        if (nav->GetMovers().Find(kReserveId) != nullptr) return no("the reserve is out already");
        std::string why;
        if (!nav->AddMover(col, &why)) return no("the reserve has no way from " + r.PlaceNameOf(col.from) + ": " + why);
        relief_state_ = Relief::Coming;
        relief_d_ = d;
        relief_fact_s_ = fact_s;
        const std::string text = "Regiment to the battery: " + d.reserve_unit + " is on its way from " + r.PlaceNameOf(col.from) + " to relieve you at " +
                                 r.PlaceNameOf(col.to) + ". Hand over the position when it arrives, then march to " + r.PlaceNameOf(d.task.main) +
                                 " to rest and repair.";
        if (!r.RegimentSays(text, kRegimentTellsS)) Note("not told (no R-111 in the session): " + text);
        Note("the regiment sends " + d.reserve_unit + " from " + r.PlaceNameOf(col.from) + " to relieve the battery (" + d.rule + ")");
        return true;
    }
    // Resumed with a relief under way: the reserve's march made again from where it set off (once the battery holds its
    // task again), or the battery resting at the rest place until the saved hour.
    void ResumeRelief(const RegimentMemory& m) {
        if (m.relief_stage.empty()) return;
        relief_d_ = TaskingDecision();
        relief_d_.give = true;
        relief_d_.relief = true;
        relief_d_.rule = m.relief_rule;
        relief_d_.task = m.relief_task;
        relief_d_.reserve_unit = m.relief_unit;
        relief_d_.reserve_from = m.relief_from;
        relief_d_.rest_h = m.relief_rest_h;
        if (m.relief_stage == "resting") {
            relief_state_ = Relief::Resting;
            rest_until_s_ = m.rest_until_h >= 0.0 ? (m.rest_until_h - h0_) * 3600.0 : -1.0;
        } else {
            relief_resume_ = true;
        }
    }
    // The reserve's column there: it takes over the position (a fighting neighbour from now) and our battery is given the
    // march to rest; at the rest place, after the rule's hours, it is rested and repaired and its launchers loaded.
    void StepRelief() {
        if (!regiment_) return;
        ScenarioRunner& r = *runner_;
        if (relief_resume_ && r.HasTask()) {
            relief_resume_ = false;
            StartRelief(relief_d_, -1.0);
        }
        if (relief_state_ == Relief::None) return;
        nav::SessionNav* nav = r.MutableNav();
        if (nav == nullptr) return;
        if (relief_state_ == Relief::Coming) {
            nav::Mover* m = nav->GetMovers().Find(kReserveId);
            if (m == nullptr || m->state != nav::MoverState::Arrived) return;
            const MapPoint at = nav::PointAlong(m->route, m->arc_m);
            ScenarioNeighbour nb;
            nb.id = kReserveId;
            nb.name = relief_d_.reserve_unit;
            nb.system = "osa_ak";
            nb.position = Vec3{at.east_m, at.north_m, 0.0};
            nb.radius_m = 10000.0;  // sam3d: the Osa's reach in round figures, as the scenarios' neighbours are written
            nb.fights = true;
            r.AddFightingNeighbour(nb);
            std::string why;
            regiment_->ReliefDone();
            if (!r.GiveTask(relief_d_.task, "radio", &why)) {
                Note("the march to rest not given: " + why);
                relief_state_ = Relief::None;
                return;
            }
            given_.push_back({r.Time(), relief_d_.rule, relief_d_.task.id, relief_fact_s_, -1.0});
            arrived_h_ = kNeverH;
            relief_state_ = Relief::Resting;
            rest_until_s_ = -1.0;
            Note(relief_d_.reserve_unit + " has taken over the position; the battery marches to " + r.PlaceNameOf(relief_d_.task.main) + " to rest");
            return;
        }
        // Resting: from its arrival at the rest place, the rule's hours.
        if (!r.HasTask()) return;  // resumed: the task held is given again
        if (r.Task().id != relief_d_.task.id) {  // given another task meanwhile: the rest is over
            relief_state_ = Relief::None;
            return;
        }
        if (rest_until_s_ < 0.0) {
            const nav::Anchor* a = nav->GetAnchors().Find(relief_d_.task.main);
            const Vec3 c = BatteryCentre();
            if (a == nullptr || std::hypot(c.x - a->at.east_m, c.y - a->at.north_m) > kRestReadyM) return;
            const Battery* b = r.GetBattery();
            if (b != nullptr && (b->CurrentMode() == Battery::Mode::Marching || b->CurrentMode() == Battery::Mode::Halted)) return;
            rest_until_s_ = r.Time() + std::max(0.0, relief_d_.rest_h) * 3600.0;
            Note("the battery at " + r.PlaceNameOf(relief_d_.task.main) + ": resting and repairing until " + Clock(rest_until_s_));
            return;
        }
        if (r.Time() + 1e-9 < rest_until_s_) return;
        const int load = r.Def().logistics.launcher_missiles > 0 ? static_cast<int>(r.Def().logistics.launcher_missiles) : 4;
        r.RestAndRepair(load);
        in_line_h_ = -1.0;
        relief_state_ = Relief::None;
        Note("the battery rested and repaired at " + r.PlaceNameOf(relief_d_.task.main) + ": its faults mended, every launcher loaded");
    }
    // What a detached launcher's own crew learns (O3's Osa beside the post): its detachment and its fire mode, and the
    // notes of the session.
    void TellDetachments() {
        ScenarioRunner& r = *runner_;
        for (const ScenarioRunner::DetachNews& n : r.TakeDetachNews()) {
            Note(n.detached ? "launcher " + n.vehicle + " detached to " + n.place_name : "launcher " + n.vehicle + " back with the battery");
            if (!osa_ || n.vehicle != osa_callsign_) continue;
            ScenarioRunner& osa = *osa_;
            if (n.detached) {
                osa.HearFireModeOrder("independent");
                osa.AddSceneLine({"battery_order", osa.Time(), "Battery commander", "detached",
                                  "You go on your own to " + n.place_name + " and cover it. You are the senior man there: choose your spot, deploy, "
                                  "search and fire on your own, and report on the battery net."});
            } else {
                osa.HearFireModeOrder(r.HasTask() && !r.Task().limits.fire.empty() ? r.Task().limits.fire : std::string("designation"));
                osa.AddSceneLine({"battery_order", osa.Time(), "Battery commander", "detached", "Back with the battery: on the post's designations again."});
            }
        }
    }

    // The regiment's evening briefing fell in the last minute of the session's clock (none without a clock).
    bool BriefingNow() {
        const ScenarioRunner& r = *runner_;
        if (r.Def().clock_start_s < 0.0) return false;
        const double now = std::fmod((r.Def().clock_start_s + r.Time()) / 3600.0, 24.0);
        double before = now - kDecideEveryS / 3600.0;
        if (before < 0.0) before += 24.0;
        const double bh = regiment_->Rules().briefing_hour;
        return before <= now ? (before < bh && bh <= now) : (bh > before || bh <= now);
    }
    void Note(const std::string& n) {
        if (notes_.empty() || notes_.back() != n) notes_.push_back(n);
    }
    void MakeSeam(const char* kind) {
        if (!campaign_) return;
        seam_.kind = kind;
        seam_.at_s = runner_->Time();
        seam_.air_war = airwar::SaveCampaignJson(*campaign_, theatre_file_, faction_file_);
        seam_.battery = BatteryNow();
        seam_.standing = standing_;
        // A task's start: the task is given again a minute into the session a load starts, so its time to ready (and its
        // end) are what was left of them, and the ready-by stays where the regiment put it.
        if (seam_.kind == "task" && seam_.battery.has_task && !seam_.battery.task_ready) {
            const double gone = runner_->Time() - runner_->Def().task_given_s + kTaskGivenAgainS;
            BatteryTask& t = seam_.battery.task;
            t.ready_in_s = std::max(kTaskSeamFloorS, t.ready_in_s - gone);
            if (t.lasts_s >= 0.0) t.lasts_s = std::max(t.ready_in_s, t.lasts_s - gone);
        }
        seam_ready_ = true;
        ++seams_taken_;
    }
    // O1: a save at a task's start. A task given outside the evening briefing (the regiment's own decision, a relief's
    // march to rest, one given in play) is a seam too, taken once the sky is clear of the enemy's packages, as the
    // briefing's is, within kTaskSeamWaitS of the order; a task given at the briefing is decided again on its load.
    static constexpr double kTaskSeamWaitS = 3600.0;
    void WatchTaskStart() {
        if (!seams_ || !campaign_) return;
        const ScenarioRunner& r = *runner_;
        if (r.HasTask() && r.Def().task_given_s != task_seen_given_s_) {
            task_seen_given_s_ = r.Def().task_given_s;
            task_seam_due_ = true;
        }
        if (!task_seam_due_) return;
        if (live_ && live_->Active()) {
            if (r.Time() - task_seen_given_s_ > kTaskSeamWaitS) {
                task_seam_due_ = false;
                Note("no save at the start of " + r.Task().id + ": the sky was not clear of the enemy's packages");
            }
            return;
        }
        task_seam_due_ = false;
        MakeSeam("task");
    }

    // Where the battery stands in the session: the middle of its launchers (our vehicle without a battery).
    Vec3 BatteryCentre() const {
        const Battery* b = runner_->GetBattery();
        Vec3 sum;
        int n = 0;
        if (b != nullptr) {
            for (const Battery::Vehicle& v : b->Vehicles()) {
                if (v.def.kind != BatteryVehicleKind::Launcher) continue;
                sum += v.position;
                ++n;
            }
        }
        return n > 0 ? sum / static_cast<double>(n) : runner_->UnitPosition();
    }
    // Our radars and warning posts (see the header): joined at the start, then followed each minute.
    void JoinOurPosts() {
        ScenarioRunner& r = *runner_;
        const airwar::TheatreDef& th = campaign_->Data().theatre;
        const Vec3 centre = BatteryCentre();
        for (std::size_t i = 0; i < th.objects.size(); ++i) {
            const airwar::TheatreObject& o = th.objects[i];
            if (o.regiment_radar.empty()) continue;
            const Vec3 at = FromTheatre(campaign_->Truth()[i].pos);
            if (std::hypot(at.x - centre.x, at.y - centre.y) >= kOurRadarsM) continue;
            if (r.AddRegimentRadar(o.id, o.regiment_radar, Vec3{at.x, at.y, kRadarUpM})) ours_.push_back({o.id, o.name, true, true});
        }
        for (const C2SourceDef& s : r.Def().c2_sources) {
            for (const airwar::TheatreObject& o : th.objects) {
                if (o.id == s.id) ours_.push_back({o.id, o.name, false, true});
            }
        }
        FollowOurPosts(true);
        // Those struck before the session were in the situation the regiment gave its task on: contact lost only on an
        // outage it learns of from now (O7; its post still talks, and with no picture on the board the battery commander
        // puts his launchers on their own anyway, 21.5).
        if (regiment_) {
            RegimentPicture p;
            const double now_h = campaign_ ? campaign_->Now() : h0_ + runner_->Time() / 3600.0;
            radar_word_.Fill(p, now_h);
            regiment_->RadarsOutBefore(p.radars_out_h);
        }
    }
    PostRelay post_relay_;
    void ForwardPostSlips() {
        if (!campaign_->Lines().Enabled()) return;
        const auto h=campaign_->Now();
        const auto* active=posts_on_?posts_.Control():nullptr;
        const auto origin=active?ToTheatre(active->at):net_?net_->PlacePos(net_->Data().PlaceIndex("rgt_cp"),h):ToTheatre(BatteryCentre());
        post_relay_.Copy(*runner_->Post(),!posts_on_ || active,h0_,origin,[this](Vec3 pos){return ToTheatre(pos);});
        post_relay_.Deliver(h,[this](const std::string& slip,Vec3 from,Vec3 at,double observed){
            campaign_->NotePlotSlip(slip,from,at,observed);
        });
    }
    void FollowOurPosts(bool start) {
        if (!start && runner_->Time() + 1e-9 < next_posts_s_) return;
        next_posts_s_ = runner_->Time() + kDecideEveryS;
        if (net_ && campaign_ && campaign_->Lines().Enabled()) {
            const int cp=net_->Data().PlaceIndex("rgt_cp");
            const int battery=net_->Data().PlaceIndex("bty21_cp");
            const auto h=campaign_->Now();
            const auto& plant=campaign_->Lines();
            const auto* active=posts_on_?posts_.Control():nullptr;
            const auto place=active?ToTheatre(active->at):net_->PlacePos(cp,h);
            runner_->SetRegimentLine(net_->Landline(cp,battery,h,true) &&
                plant.Route(place,ToTheatre(BatteryCentre()),h,false,true).by!=command::Bearer::Out);
        }
        std::vector<std::string> out, back;
        for (OurPost& p : ours_) {
            const bool stands = Function(p.object) > kStandsAbove;
            if (stands == p.stands) continue;
            p.stands = stands;
            const std::string why = stands ? "repaired" : start ? "struck before the mission" : "struck";
            const bool changed = p.radar ? runner_->SetRegimentRadarDown(p.object, !stands, why) : runner_->SetC2SourceDown(p.object, !stands, why);
            if (changed && p.radar) (stands ? back : out).push_back(p.name);
        }
        // O7: what the regiment hears of them. A radar on the air is heard (its reports on the regiment's net); one struck
        // before the mission has long been silent (the regiment tells the battery so at the start); the wrecks reported
        // through the pipeline as each reached the regiment.
        const double now_h = campaign_ ? campaign_->Now() : h0_ + runner_->Time() / 3600.0;
        for (const OurPost& p : ours_) {
            if (!p.radar) continue;
            if (start) radar_word_.Add(p.object, p.stands ? now_h : now_h - RadarWord::kSilentH);
            if (p.stands) radar_word_.Heard(p.object, now_h);
        }
        if (watch_.Bound()) {
            const auto& wrecks = watch_.RadarWrecks();
            for (; radar_wrecks_read_ < wrecks.size(); ++radar_wrecks_read_) {
                const RegimentWatch::RadarWreck& w = wrecks[radar_wrecks_read_];
                radar_word_.Reported(w.object, w.wrecked_h, w.reached_h);
            }
        }
        const auto told = [this, start](const std::vector<std::string>& names, const char* one, const char* many) {
            if (names.empty()) return;
            std::string list;
            for (std::size_t i = 0; i < names.size(); ++i) list += (i == 0 ? "" : i + 1 == names.size() ? " and " : ", ") + names[i];
            const std::string text = "Regiment to the battery: " + list + (names.size() == 1 ? one : many);
            if (!runner_->RegimentSays(text, start ? kToldAtStartS : kRegimentTellsS)) Note("not told (no R-111 in the session): " + text);
        };
        told(out, " is out of action; the regiment's picture is thinner.", " are out of action; the regiment's picture is thinner.");
        told(back, " is on the air again.", " are on the air again.");
    }
    // The theatre's road bridges on the session's roads, joined at the start and followed each minute: a bridge is down
    // below the supply lines' rule (logistics.bridge_open, air_war/logistics.hpp), and so in the truth of the session's
    // roads at once; the regiment tells the battery of those near it, a while after.
    void JoinOurBridges() {
        const nav::SessionNav* nav = runner_->Nav();
        if (nav == nullptr) return;
        const airwar::TheatreDef& th = campaign_->Data().theatre;
        const Vec3 centre = BatteryCentre();
        for (std::size_t i = 0; i < th.objects.size(); ++i) {
            const airwar::TheatreObject& o = th.objects[i];
            if (o.kind != airwar::ObjectKind::Bridge) continue;
            const Vec3 at = FromTheatre(campaign_->Truth()[i].pos);
            double d = 0.0;
            const nav::NavCrossing* c = nav->Graph().NearestCrossing({at.x, at.y}, &d);
            if (c == nullptr || d > kBridgeOnCrossingM) continue;
            OurBridge b;
            b.object = o.id;
            b.name = o.name;
            b.crossing = c->id;
            b.index = i;
            b.told = std::hypot(at.x - centre.x, at.y - centre.y) <= kRegimentRoadsM;
            bridges_.push_back(b);
        }
        FollowOurBridges(true);
    }
    void FollowOurBridges(bool start) {
        if (!start && runner_->Time() + 1e-9 < next_bridges_s_) return;
        next_bridges_s_ = runner_->Time() + kDecideEveryS;
        const double open_at = campaign_->Data().tuning.Get("logistics.bridge_open");
        for (OurBridge& b : bridges_) {
            const bool open = Function(b.object) >= open_at;
            if (open == b.open) continue;
            b.open = open;
            if (!open) {
                ++b.downs;
                b.down_s = runner_->Time();
                const double wrecked_h = campaign_->Truth()[b.index].wrecked_h;
                // One entry for each time down: a bridge back in use before its repair is done keeps its wreck hour.
                b.entry = (wrecked_h >= 0.0 ? "wreck:" + b.object + ":" + std::to_string(static_cast<long long>(std::llround(wrecked_h * 100.0))) + ":"
                                            : "cut:" + b.object + ":") +
                          std::to_string(b.downs);
            }
            if (!runner_->SetCrossingDown(b.crossing, !open, b.entry, b.entry) || !b.told) continue;
            if (!runner_->RegimentTellsRoad(b.crossing, b.name, !open, b.entry, start ? kToldAtStartS : kRegimentTellsS)) {
                Note("not told (no R-111 in the session): the " + b.name + (open ? " is open again" : " is down"));
            }
        }
    }
    // The regiment's other Osa batteries within kNeighboursM, joined at the start as fighting neighbours of the session
    // (a raid's neighbours, raid_scenario.hpp, as the runner fights them: ScenarioRunner::AddFightingNeighbour); one the
    // scenario has already is followed as it is.
    void JoinOurNeighbours() {
        ScenarioRunner& r = *runner_;
        const airwar::TheatreDef& th = campaign_->Data().theatre;
        const Vec3 centre = BatteryCentre();
        for (std::size_t i = 0; i < th.objects.size(); ++i) {
            const airwar::TheatreObject& o = th.objects[i];
            if (!o.defence.present || o.defence.system != "osa" || o.player || o.decoy) continue;
            const airwar::ObjectState& st = campaign_->Truth()[i];
            const Vec3 at = FromTheatre(st.pos);
            if (std::hypot(at.x - centre.x, at.y - centre.y) >= kNeighboursM) continue;
            OurNeighbour n;
            n.object = o.id;
            n.name = o.name;
            n.index = i;
            n.at = at;
            const ScenarioNeighbour* had = nullptr;
            for (const ScenarioNeighbour& s : r.Neighbours()) {
                if (s.id == o.id) had = &s;
            }
            if (had != nullptr) {  // the scenario's own (or a session resumed): followed from what it has
                n.launchers = had->launchers;
                if (had->fights) nb_.push_back(n);
                continue;
            }
            ScenarioNeighbour nb;
            nb.id = o.id;
            nb.name = o.name;
            nb.system = o.defence.system;
            nb.position = at;
            nb.radius_m = o.defence.radius_m;
            nb.fights = true;
            nb.launchers = n.launchers = NeighbourFit(n, st);
            nb.missiles = st.missiles < 0 ? -1 : std::min(kNeighbourMissiles, st.missiles);
            if (r.AddFightingNeighbour(nb)) nb_.push_back(n);
        }
    }
    // Its launchers fit by the war's damage (four at full function, as a raid's neighbour), none on the march or moved
    // from where it was joined (a mobile unit gone to another of its positions); and, while no package is in the session,
    // its missiles ready as the war's stocks have them (spent in the session's raids, resupplied by the war's logistics).
    void FollowOurNeighbours() {
        if (runner_->Time() + 1e-9 < next_neighbours_s_) return;
        next_neighbours_s_ = runner_->Time() + kDecideEveryS;
        const bool quiet = !(live_ && live_->Active());
        for (OurNeighbour& n : nb_) {
            const airwar::ObjectState& st = campaign_->Truth()[n.index];
            const double h = h0_ + runner_->Time() / 3600.0;
            const auto* trip = campaign_->RoadTrip(n.index, h);
            const bool travelling = trip && h < trip->arrive_h;
            if (trip && !travelling && st.march == 0 && (FromTheatre(st.pos) - n.at).HorizontalLength() > .1) {
                n.at = FromTheatre(st.pos);
                runner_->ParkNeighbour(n.object, n.at);
            }
            const int fit = travelling ? 0 : NeighbourFit(n, st);
            const int stock = st.missiles < 0 ? -1 : std::min(kNeighbourMissiles, st.missiles);
            const int have = runner_->NeighbourMissiles(n.object);
            // What its fit launchers can hold of the stock (six each) against what they hold.
            const bool restock = quiet && stock >= 0 && have >= 0 && std::min(stock, 6 * fit) != have;
            const Vec3 now = FromTheatre(st.pos);
            const bool gone = travelling || st.march != 0 || std::hypot(now.x - n.at.x, now.y - n.at.y) > kNeighbourMovedM;
            if (fit == n.launchers && !restock) {
                if (fit) runner_->SetRoster(n.object,st.equipment,quiet);
                n.gone = gone;
                continue;
            }
            const std::string why = fit < n.launchers ? (st.march != 0 ? "on the march" : gone ? "gone to another position" : "struck")
                                    : fit > n.launchers ? (n.gone && !gone ? "back at its position" : "repaired")
                                                        : "its missiles as the war's stocks have them";
            if (!runner_->SetNeighbourStrength(n.object, fit, restock ? stock : -1, why)) continue;
            if (fit) runner_->SetRoster(n.object,st.equipment,quiet);
            if (fit != n.launchers) Note(n.name + ": " + std::to_string(fit) + " launchers fit (" + why + ")");
            n.launchers = fit;
            n.gone = gone;
        }
    }
    // Our doctrine changed by the regiment's picture (roadmap 21.3): once our side has seen the enemy fire ARMs at our
    // radars, a column searching in its turns searches only under a raid warning; the regiment says so on its command net
    // (known before the session: so from its start).
    void FollowDoctrine(bool start) {
        if (!has_doctrine_ || doctrine_.march_search != Battery::MarchSearch::Turns || !campaign_->ArmsExpected()) return;
        doctrine_.march_search = Battery::MarchSearch::Warned;
        doctrine_.reason = "the enemy fires anti-radiation missiles: the column searches only under a raid warning";
        if (start) {
            runner_->SetMarchSearch(Battery::MarchSearch::Warned);
        } else if (!runner_->RegimentTellsMarchSearch(kRegimentTellsS)) {
            Note("not told (no R-111 in the session): the column's search only under a raid warning");
            return;
        }
        Note("the regiment's doctrine: " + doctrine_.reason);
    }
    // Our threat estimate (roadmap 21.2) from the raids the regiment holds: where the doctrine does not hold the columns
    // for the dark, once enough raids have come the regiment tells the battery the quietest part of the day for its
    // marches, and again when that changes.
    void FollowThreat(const RegimentPicture& pic) {
        if (!campaign_) return;
        const Vec3 at = BatteryCentre();
        threat_ = EstimateThreat(pic, campaign_->Data().theatre, pic.now_h, kThreatWindowH, &at, kNeighboursM);
        if ((has_doctrine_ && doctrine_.night_marches) || !threat_.Known(kThreatEnough)) return;
        const int quiet = static_cast<int>(threat_.Quietest());
        if (quiet == told_quiet_) return;
        told_quiet_ = quiet;
        // airwar::DayPart (night, dawn, day, dusk) to the runner's LightPhase (day, dawn, dusk, night).
        const LightPhase phase[] = {LightPhase::Night, LightPhase::Dawn, LightPhase::Day, LightPhase::Dusk};
        if (!runner_->RegimentTellsQuiet(phase[quiet], threat_.Words(), kRegimentTellsS)) {
            Note("not told (no R-111 in the session): the quietest part of the day by the regiment's estimate");
            return;
        }
        Note("the regiment's threat estimate: " + threat_.Words() + "; the battery to march by " + airwar::DayPartName(threat_.Quietest()));
    }
    const ThreatEstimate& Threat() const { return threat_; }
    static constexpr double kThreatWindowH = 72.0;  // sam3d: the last three days' raids
    static constexpr int kThreatEnough = 6;         // sam3d: as many before the regiment calls the hours
    // The analysts' double taps (roadmap 18.3): once they hold that the enemy strikes his targets again soon after, the
    // regiment tells the battery to hold the covered troops' warning that long after a raid (known before the session:
    // from its start).
    void FollowReturns(bool start) {
        const double hold_s = campaign_->ReturnsHoldS();
        if (returns_told_ || hold_s <= 0.0) return;
        returns_told_ = true;
        if (start) {
            runner_->SetCoveredHold(hold_s);
        } else if (!runner_->RegimentTellsReturns(hold_s, kRegimentTellsS)) {
            Note("not told (no R-111 in the session): the enemy strikes again soon after a raid");
            return;
        }
        Note("the regiment's analysts: the enemy strikes his targets again; the covered troops' warning held " +
             std::to_string(static_cast<long long>(std::llround(hold_s / 60.0))) + " min after a raid");
    }
    // The enemy's aim by our analysts' reading of his raids (roadmap 13.1, 18.2): told the battery on the regiment's net,
    // and again when the reading changes (known before the session: soon after its start).
    void FollowAim(bool start) {
        if (!campaign_) return;
        const airwar::WarAim* aim = campaign_->ToldAim();
        if (aim == nullptr || aim->estimate == aim_told_) return;
        aim_told_ = aim->estimate;
        if (!runner_->RegimentTellsAim(aim_told_, start ? kToldAtStartS + 30.0 : kRegimentTellsS)) {
            Note("not told (no R-111 in the session): the enemy is " + aim_told_);
            return;
        }
        Note("the regiment's analysts: the enemy is " + aim_told_);
    }
    // The crews' experience (pillar 5, docs/campaign/06 section 5): the air war counts a tier up for every three aircraft
    // the battery downs (AirCampaign::CrewProgress, from the class2 it starts at); the crews at their posts carry it.
    void FollowExperience() {
        static const char* const tiers[] = {"recruit", "class3", "class2", "class1", "master"};
        const std::string tier = campaign_->CrewTier();
        int k = 2;
        for (int t = 0; t < 5; ++t) k = tier == tiers[t] ? t : k;
        const int steps = k > 2 ? k - 2 : 0;
        if (steps == runner_->CrewExperience()) return;
        runner_->SetCrewExperience(steps);
        if (osa_) osa_->SetCrewExperience(steps);
        Note("the battery's experience shows: its crews work " + std::to_string(steps) + (steps == 1 ? " class" : " classes") + " higher");
    }
    // The crews' needs (roadmap 19.2): at the start as the save had them, lived through to now, else rested at this
    // morning's end of sleep; stepped a quarter of an hour at a time with the war's night raids near the battery, the crews
    // awake while any vehicle of the battery drives, else sleeping in the routine's night.
    double LocalOfCampaign(double campaign_h) const { return campaign_h + needs_offset_h_; }
    std::vector<double> Alarms(double from_h, double to_h) const {
        std::vector<double> out;
        for (const airwar::ObservedRaid& o : campaign_->ObservedRaids()) {
            const double t = LocalOfCampaign(o.h);
            if (o.near_battery && t >= from_h - needs_rules_.raid_h && t <= to_h) out.push_back(t);
        }
        return out;
    }
    void StartNeeds(const MissionSessionDef& d) {
        if (!campaign_) return;
        const double local0 = runner_->Def().clock.LocalHourAt(0.0);
        needs_offset_h_ = std::fmod(local0 - std::fmod(h0_, 24.0) + 48.0, 24.0);
        const double now = LocalOfCampaign(h0_);
        double from = std::floor((now - needs_rules_.sleep_to_h) / 24.0) * 24.0 + needs_rules_.sleep_to_h;  // the last reveille
        crew_needs_ = CrewNeeds{0.0, 0.0, 0.0, false, needs_rules_.morale_start};
        if (d.battery != nullptr && d.battery->has_needs) {
            crew_needs_ = d.battery->needs;
            from = std::min(now, LocalOfCampaign(d.battery->campaign_h));
        }
        from = std::max(0.0, from);
        LiveThrough(crew_needs_, needs_rules_, from, now, false, Alarms(from, now));
        needs_at_h_ = now;
        needs_on_ = true;
        if (seams_) {
            runner_->RestoreSleep(d.battery ? d.battery->post_sleep : WatchRest{},crew_needs_.awake_h,crew_needs_.debt_h);
            if (osa_) osa_->RestoreSleep(d.battery ? d.battery->osa_sleep : WatchRest{},crew_needs_.awake_h,crew_needs_.debt_h);
        }
        morale_raids_ = campaign_->ObservedRaids().size();  // what came before the session is in the morale it starts with
        morale_lost_ = VehiclesLost();
        morale_kills_ = campaign_->KillsByPlayer();
        ApplyNeeds();
    }
    int VehiclesLost() const {
        int n = 0;
        if (runner_->GetBattery() != nullptr) {
            for (const Battery::Vehicle& v : runner_->GetBattery()->Vehicles()) n += v.destroyed ? 1 : 0;
        }
        return n;
    }
public:
    // Crews can be well away from the nominal point on a card even in a deployed battery.
    static bool WithBattery(const Battery::Vehicle* v) {
        return v && v->deployed && !v->absent && !v->away && !v->broken && !v->destroyed &&
               !v->detached && std::abs(v->speed_mps)<.1;
    }
    // Only current returns count. A duty crew needs both an alternate and a duty unit left on station.
    static bool ConfirmedShift(const std::vector<LauncherStatus>& board,const std::string& own,
                               double now,double given,std::string& by,
                               const ScenarioRunner* post=nullptr,bool duty=false) {
        by.clear();
        std::string watch,alternate;
        for (const auto& row:board) {
            if (row.callsign.empty() || row.callsign==own || row.out_of_action || row.missiles<=0 ||
                row.state!=LauncherStatus::State::Ready || row.reported_s<given ||
                row.reported_s<0. || row.reported_s>now || now-row.reported_s>1800.) continue;
            if (!post) { by=row.callsign; return true; }
            const auto* peer=post->SectorCardOf(row.callsign);
            if (!peer || peer->given_s!=given || !post->GetBattery() ||
                !WithBattery(post->GetBattery()->Find(row.callsign))) continue;
            if (peer->duty) watch=row.callsign;
            else if (alternate.empty()) alternate=row.callsign;
        }
        if (watch.empty() || (duty && alternate.empty())) return false;
        by=duty ? alternate : watch;
        return true;
    }
private:
    void StepRoster() {
        auto& post=*runner_;
        const double now=post.Time();
        if (!campaign_ || !seams_ || now<roster_at_) return;
        roster_at_=now+10.;
        const double hour=h0_+now/3600.;
        auto& stance=campaign_->Posture();
        stance.field_program=true;
        auto& ledger=post.Positions();
        stance.field_supply=true;
        stance.field_used=ledger.used;
        ledger.farm.active=true;
        ledger.available=campaign_->FieldStores(ledger.used)+int(ledger.farm.carried);
        if (post.WorksReportedAt()>last_return_s_) {
            last_return_s_=post.WorksReportedAt();
            ledger.received=post.ReceivedWorks();
            ledger.received_h=h0_+last_return_s_/3600.;
            ledger.received_place=reported_area_;
        }
        const auto* card=osa_ ? post.SectorCardOf(osa_callsign_) : nullptr;
        // Size the work when the order is drafted. The time left falls while it is being done.
        // Never change its design on the way to the site or downgrade a signed card mid-job.
        int instruction=0;
        double stamp=post.TaskReceivedS();
        for (const auto& c:post.SectorCards()) {
            if (c.given_s<stamp || c.work_limit<=0) continue;
            stamp=c.given_s;
            instruction=c.work_limit;
        }
        const bool issued=instruction>0;
        const bool arrived=post.HasTask() && post.TaskReceivedS()>=0. && at_==post.Task().main && !at_.empty();
        const bool quiet=post.FieldQuiet();
        if (auto* battery=post.MutableBattery())
            battery->HoldParking(post.ParkingAlarm());
        const bool rear=rest_until_s_>now && OursAtRest();
        const bool granted=arrived && issued && post.WorksLimit()>0 && !post.PostCommandLost();
        const int order=granted ? instruction : 0;
        const bool delivered=card && osa_->HasFieldCard(card->given_s) && card->given_s>=post.TaskReceivedS();
        // The Osa's detail is under its own commander. Its seat does not magically receive a new card.
        const bool linked=delivered && post.PostBatteryNetUp() && osa_->FieldLink();
        const bool present=linked && osa_->FieldQuiet() && post.GetBattery() &&
                           WithBattery(post.GetBattery()->Find(osa_callsign_));
        std::string by;
        const bool relief=granted && present && quiet &&
                          ConfirmedShift(post.StatusBoards(),osa_callsign_,now,card->given_s,by,&post,card->duty);
        const bool post_turn=static_cast<int>(std::floor(hour))%2==0;
        const bool post_rest=quiet && (rear || (relief && post_turn));
        const bool osa_rest=present && (rear || (relief && !post_turn));
        auto words=[&](bool off) ->std::string {
            if (off && rear) return "Rest area - reserve in place";
            if (off) return "Released this hour - "+by+" on watch";
            if (!issued) return "On watch - await combat order";
            if (!linked) return "Independent watch - no relief";
            return relief ? "On watch - alternate next hour" : "On watch - relief unconfirmed";
        };
        post.SetFieldWatch(order,post_rest,words(post_rest),post.WorksLimit()>0 && !issued);
        if (osa_) {
            const int local=delivered && arrived && order>0 ? card->work_limit : 0;
            osa_->SetFieldWatch(local,osa_rest,words(osa_rest),false);
        }
        const double local_hour=std::fmod(LocalOfCampaign(hour),24.);
        const bool routine=crew_needs_.rest_by_day ?
            InWindow(local_hour,needs_rules_.day_sleep_from_h,needs_rules_.day_sleep_to_h) :
            InWindow(local_hour,needs_rules_.sleep_from_h,needs_rules_.sleep_to_h);
        post.ScheduleSleep(routine,rear);
        if (osa_) osa_->ScheduleSleep(routine,rear);
        const bool working=post.Party().Active() || (osa_ && osa_->Party().Active());
        duty_busy_=duty_busy_ || working || (!post_rest && !osa_rest);
        stance.field_order=order;
        stance.field_labour=order>1 && quiet && !working && !rear;
        std::string condition;
        if (order==0 || (!ledger.farm.Near(post.UnitPosition(),180.) &&
                         (!osa_ || !ledger.farm.Near(osa_->UnitPosition(),180.)))) {
            ledger.farm.office=false;
            ledger.farm.park=false;
        }
        if (order>0) {
            post.ParkFarm();
            condition=post.PlaceNameOf(at_)+". ";
            if (const auto* site=campaign_->HeldPosition()) {
                post.PositionTeam(*site);
                condition+=works::Spec(site->design).name;
                condition+=site->condition<.99 ? " damaged" : site->Ready() ? " serviceable" : " in hand";
            } else condition+=order==1 ? "mobile halt, no digging" : "inspection pending";
            // The post can vouch for a local cut or a jointly signed return, never the other crew's private work.
            const auto& cut=post.Party().site;
            if (cut.marked && (cut.frame.origin-post.Pose().origin).HorizontalLength()<110.) {
                if (cut.broken) condition+=". Roof damaged";
                else if (cut.Pit()) condition+=cut.Roof() ? ". Crew shelter covered" : ". Open cut";
            }
            if (ledger.farm.office && ledger.farm.Near(post.UnitPosition(),180.))
                condition+=ledger.farm.cached ? ". Farm post, one load stored" : ". Farm post";
            condition+=relief ? ". Relief reported by "+by : ". Relief unconfirmed";
            reported_area_=at_;
        }
        post.ObserveWorks(condition);
    }
    double roster_at_=0., last_return_s_=-1.;
    std::string reported_area_;
    bool duty_busy_=false;

    void StepNeeds() {
        const double now = LocalOfCampaign(h0_ + runner_->Time() / 3600.0);
        if (now < needs_at_h_ + 0.25) return;
        bool driving = false;
        if (runner_->GetBattery() != nullptr) {
            for (const Battery::Vehicle& v : runner_->GetBattery()->Vehicles()) driving = driving || v.speed_mps > 0.5;
        }
        // The regiment's word of the enemy's quiet part (21.2), once heard: quiet by day means he comes by night, and the
        // battery rests by day.
        const int quiet = runner_->MarchQuiet();
        if (quiet >= 0 && crew_needs_.rest_by_day != (quiet == static_cast<int>(LightPhase::Day))) {
            crew_needs_.rest_by_day = !crew_needs_.rest_by_day;
            Note(crew_needs_.rest_by_day ? "the battery rests by day from now: the enemy comes by night"
                                         : "the battery rests by night again");
        }
        LiveThrough(crew_needs_, needs_rules_, needs_at_h_, now, driving || duty_busy_, Alarms(needs_at_h_, now));
        duty_busy_=false;
        needs_at_h_ = now;
        // What happened to the battery since (19.2's morale): the raids near it, its vehicles struck out, its kills.
        int raids = 0;
        const std::vector<airwar::ObservedRaid>& seen = campaign_->ObservedRaids();
        for (; morale_raids_ < seen.size(); ++morale_raids_) raids += seen[morale_raids_].near_battery ? 1 : 0;
        const int lost = VehiclesLost();
        const int kills = campaign_->KillsByPlayer();
        // Keep the common ledger for the kitchen, morale and abstract launchers.
        // The battery's fatigue return summarises actual sleep by the two staffed crews.
        double hours=0.,debt=0.;
        int count=0;
        const auto collect=[&](const ScenarioRunner& unit) {
            for (const auto& p:unit.RestBook().people) {
                hours+=p.awake_h;
                debt+=p.debt_h;
                ++count;
            }
        };
        collect(*runner_);
        if (osa_) collect(*osa_);
        if (count>0) {
            crew_needs_.debt_h=debt/count;
            crew_needs_.awake_h=hours/count;
        }
        MoraleEvents(crew_needs_, needs_rules_, raids, std::max(0, lost - morale_lost_), std::max(0, kills - morale_kills_));
        morale_lost_ = lost;
        morale_kills_ = kills;
        ApplyNeeds();
    }
    void ApplyNeeds() {
        const double f = NeedsFactor(crew_needs_, needs_rules_, needs_at_h_);
        runner_->SetNeedsFactor(f);
        if (osa_) osa_->SetNeedsFactor(f);
        const auto rate=[&](const WatchRest::Person& p) {
            auto personal=crew_needs_;
            personal.awake_h=p.awake_h;
            personal.debt_h=p.debt_h;
            return NeedsFactor(personal,needs_rules_,needs_at_h_);
        };
        runner_->PersonalPace(rate);
        if (osa_) osa_->PersonalPace(rate);
        const std::string words = NeedsWords(crew_needs_, needs_rules_);
        if (!needs_said_ && !words.empty() && f >= needs_rules_.report_at) {
            SayTired(words);
            needs_said_ = true;
        } else if (needs_said_ && f <= needs_rules_.rested_at) {
            needs_said_ = false;
        }
    }
    // Needs heard, not shown (roadmap 19.6): a launcher's commander reports his men to the battery commander on the
    // battery net, once when their work is slowed enough to say (report_at), and again only after they have rested.
    void SayTired(const std::string& words) {
        Note("the battery's crews are tired: " + words + " (their work slowed)");
        if (runner_->GetBattery() == nullptr) return;
        for (const Battery::Vehicle& v : runner_->GetBattery()->Vehicles()) {
            if (v.def.kind != BatteryVehicleKind::Launcher || v.def.own || v.def.callsign.empty()) continue;
            if (osa_ && v.def.callsign == osa_callsign_) continue;  // the player's Osa beside the post: nobody speaks for it
            runner_->SayOnBatteryNet(v.def.callsign, "Comrade captain, the crews: " + words + ". Expect slower work.", kTiredSaidS);
            needs_reports_++;
            return;
        }
    }

public:
    static constexpr double kTiredSaidS = 45.0;  // the report comes on the net this long after the needs cross the line
    int TiredReports() const { return needs_reports_; }
    const std::string& AimTold() const { return aim_told_; }  // the analysts' reading last passed to the battery
    const CrewNeeds& Needs() const { return crew_needs_; }
    bool NeedsOn() const { return needs_on_; }

private:
    int NeighbourFit(const OurNeighbour& n, const airwar::ObjectState& st) const {
        const Vec3 now = FromTheatre(st.pos);
        if (st.march != 0 || std::hypot(now.x - n.at.x, now.y - n.at.y) > kNeighbourMovedM) return 0;
        if (st.overrun || st.function<=.05) return 0;
        if (st.equipment.Detailed()) {
            int ready=0;
            for (const auto& x:st.equipment.parts) if (x.role=="telar" && !x.disabled) ++ready;
            return std::min(4,ready);
        }
        return std::max(0, std::min(4, static_cast<int>(std::lround(4.0 * st.function))));
    }
    // The battery's fuel depots (supply.fuel_depots) that are objects of the war's theatre, joined at the start and followed
    // each minute: one worked below kStandsAbove is destroyed in the session's truth at once (the ATZ there finds nothing to
    // fill), and the regiment tells the battery a while after (the depot's people report to the rear, the rear to the
    // regiment: sam3d, as a bridge's word).
    void JoinOurDepots() {
        if (campaign_->Supply().Rear().On()) {
            runner_->depot_issue = [war = campaign_.get()](const std::string& depot, const std::string& goods, int count) {
                return war->IssueStores(depot, goods, count);
            };
        }
        const airwar::TheatreDef& th = campaign_->Data().theatre;
        for (const std::string& id : runner_->Def().fuel_depots) {
            const int i = th.IndexOf(id);
            if (i < 0) continue;
            OurDepot d;
            d.place = id;
            d.name = th.objects[static_cast<std::size_t>(i)].name;
            depots_.push_back(d);
        }
        // The technical battery: the war's depot nearest the siding's place, within kSidingObjectM.
        if (const nav::SessionNav* nav = runner_->Nav()) {
            if (const nav::Anchor* a = nav->GetAnchors().Find(runner_->Def().supply_siding)) {
                double best = kSidingObjectM;
                for (std::size_t i = 0; i < th.objects.size(); ++i) {
                    if (th.objects[i].kind != airwar::ObjectKind::Depot) continue;
                    const Vec3 at = FromTheatre(campaign_->Truth()[i].pos);
                    const double d = std::hypot(at.x - a->at.east_m, at.y - a->at.north_m);
                    if (d >= best) continue;
                    best = d;
                    siding_object_ = th.objects[i].id;
                }
            }
        }
        if (!siding_object_.empty()) siding_function_ = Function(siding_object_);  // the stock at the start is the day's, after it
        const std::string& rear = runner_->Def().supply_rear;
        if (!siding_object_.empty() && !rear.empty() && th.IndexOf(rear) >= 0 && campaign_->Data().country) rear_object_ = rear;
        if (!rear.empty() && rear_object_.empty()) Note("the rear's trains: no rail way from '" + rear + "' to the technical battery in the war");
        FollowOurDepots(true);
    }
    // The rear's trains (18.4): their arrivals told the battery by the regiment, and the next ordered when the stock is low.
    CountryRoute RailRoute(const MapPoint& from) const {
        const airwar::AirWarData& d = campaign_->Data();
        const Vec3 to = campaign_->Truth()[static_cast<std::size_t>(d.theatre.IndexOf(siding_object_))].pos;
        return d.country->Network(CountryNet::Rail).Route(from, MapPoint{to.x, to.y}, campaign_->Supply().Cut(), d.tuning.Get("logistics.snap_m"));
    }
    // Where a train is s_m along its way (theatre ENU), and how far along its way a point is (m).
    static MapPoint AlongPath(const std::vector<MapPoint>& path, double s_m) {
        double at = 0.0;
        for (std::size_t k = 1; k < path.size(); ++k) {
            const double seg = std::hypot(path[k].east_m - path[k - 1].east_m, path[k].north_m - path[k - 1].north_m);
            if (s_m <= at + seg && seg > 0.0) {
                const double f = (s_m - at) / seg;
                return MapPoint{path[k - 1].east_m + (path[k].east_m - path[k - 1].east_m) * f, path[k - 1].north_m + (path[k].north_m - path[k - 1].north_m) * f};
            }
            at += seg;
        }
        return path.empty() ? MapPoint{} : path.back();
    }
    static double DistanceAlong(const std::vector<MapPoint>& path, const MapPoint& p) {
        double at = 0.0, best = 1e18, best_at = 0.0;
        for (std::size_t k = 1; k < path.size(); ++k) {
            const Vec3 a{path[k - 1].east_m, path[k - 1].north_m, 0.0}, b{path[k].east_m, path[k].north_m, 0.0};
            const double seg = std::hypot(b.x - a.x, b.y - a.y);
            const double dd = airwar::SegmentDistance2d(Vec3{p.east_m, p.north_m, 0.0}, a, b);
            if (dd < best) {
                best = dd;
                const double f = seg > 0.0 ? std::max(0.0, std::min(1.0, ((p.east_m - a.x) * (b.x - a.x) + (p.north_m - a.y) * (b.y - a.y)) / (seg * seg))) : 0.0;
                best_at = at + f * seg;
            }
            at += seg;
        }
        return best_at;
    }
    // 18.4: a rail bridge down ahead of a train on its way: it stops short of it and goes round from there by the
    // railways, or waits there until a way is open again (the bridge repaired). The battery hears only that it is in.
    void FollowTrainsOnTheirWay() {
        const std::set<std::string>& cut = campaign_->Supply().Cut();
        const double now = runner_->Time();
        const double mps = runner_->Def().logistics.train_kmh / 3.6;
        for (RearTrain& t : trains_) {
            if (t.index < 0 || t.told || t.path.empty() || now < t.set_off_s || now >= t.arrive_s) continue;
            const bool was_held = t.held_s >= 0.0;
            MapPoint here = t.path.front();
            if (!was_held) {
                const double gone_m = (now - t.set_off_s) * mps;
                bool ahead = false;
                for (const std::string& c : t.crossings) {
                    if (cut.count(c) == 0) continue;
                    const CountryCrossing* x = campaign_->Data().country->Crossing(c);
                    ahead = ahead || x == nullptr || DistanceAlong(t.path, x->at) > gone_m;
                }
                if (!ahead) continue;
                here = AlongPath(t.path, gone_m);
            }
            const CountryRoute r = RailRoute(here);
            if (!r.found) {
                if (!was_held) {
                    t.held_s = now;
                    t.path = std::vector<MapPoint>{here};
                    t.arrive_s = campaign::TechnicalBattery::kHeld;
                    runner_->SidingTrainReschedule(t.index, t.arrive_s);
                    Note("the rear's train held short of a rail bridge down: no way round");
                }
                continue;
            }
            t.held_s = -1.0;
            t.path = r.path;
            t.crossings = r.crossings;
            t.set_off_s = now;
            t.arrive_s = now + r.length_m / mps;
            ++t.rerouted;
            runner_->SidingTrainReschedule(t.index, t.arrive_s);
            char text[200];
            std::snprintf(text, sizeof(text), "the rear's train %s: %.0f km more by rail, in at %.1f h", was_held ? "on its way again" : "round a rail bridge down",
                          r.length_m / 1000.0, t.arrive_s / 3600.0);
            Note(text);
        }
    }
    void FollowRearTrains(bool start) {
        if (rear_object_.empty()) return;
        FollowTrainsOnTheirWay();
        const int in = runner_->SidingTrainsIn();
        const int missiles = static_cast<int>(runner_->Def().logistics.train_missiles);
        for (RearTrain& t : trains_) {
            if (t.told || trains_told_ >= in) continue;
            t.told = true;
            ++trains_told_;
            if (!runner_->RegimentTellsTrain(missiles, start ? kToldAtStartS : kRegimentTellsS)) Note("not told (no R-111 in the session): a train in at the technical battery");
        }
        const campaign::LogisticsValues& v = runner_->Def().logistics;
        if (runner_->SidingTrainsDue() > 0 || runner_->SidingStock() > static_cast<int>(v.train_when_below) ||
            runner_->SidingWorking() <= campaign::TechnicalBattery::kOutOfAction) {
            return;
        }
        const airwar::AirWarData& d = campaign_->Data();
        const Vec3 from = campaign_->Truth()[static_cast<std::size_t>(d.theatre.IndexOf(rear_object_))].pos;
        const CountryRoute r = RailRoute(MapPoint{from.x, from.y});
        if (!r.found) {
            if (!rail_cut_noted_) Note("the rear's train to the technical battery: no way through on the railways");
            rail_cut_noted_ = true;
            return;
        }
        rail_cut_noted_ = false;
        RearTrain t;
        t.ordered_s = runner_->Time();
        t.depart_s = t.ordered_s + v.request_answer_s;
        t.length_m = r.length_m;
        t.arrive_s = t.depart_s + r.length_m / (v.train_kmh / 3.6);
        t.crossings = r.crossings;
        t.path = r.path;
        t.set_off_s = t.depart_s;
        t.index = runner_->SidingTrainDue(t.depart_s, t.arrive_s - t.depart_s);
        char text[200];
        std::snprintf(text, sizeof(text), "the regiment orders the rear's train: %.0f km by rail, %d bridges, in at %.1f h", r.length_m / 1000.0,
                      static_cast<int>(r.crossings.size()), t.arrive_s / 3600.0);
        Note(text);
        trains_.push_back(t);
    }
    void FollowOurDepots(bool start) {
        if (!start && runner_->Time() + 1e-9 < next_depots_s_) return;
        next_depots_s_ = runner_->Time() + kDecideEveryS;
        for (OurDepot& d : depots_) {
            const bool open = Function(d.place) > kStandsAbove;
            if (open == d.open) continue;
            d.open = open;
            if (!runner_->SetDepotDown(d.place, !open)) continue;
            if (!runner_->RegimentTellsDepot(d.place, d.name, !open, start ? kToldAtStartS : kRegimentTellsS)) {
                Note("not told (no R-111 in the session): the fuel depot at " + d.name + (open ? " is issuing again" : " is destroyed"));
            }
        }
        if (siding_object_.empty()) return;
        const double share = Function(siding_object_);
        // Each share of its working lost destroys that share of what it holds (sam3d): what the trains must replace.
        if (share < siding_function_ - 1e-9) runner_->SidingDestroyed(siding_function_ - share);
        siding_function_ = share;
        if (campaign_->Supply().Rear().On()) {
            // The train is already a real, targetable column. Its cargo reached the siding before this handoff.
            const auto& rule = runner_->Def().logistics;
            const int load = static_cast<int>(rule.train_missiles);
            if (runner_->Def().has_supply && runner_->SidingTrainsDue() == 0 &&
                runner_->SidingStock() <= static_cast<int>(rule.train_when_below) &&
                campaign_->IssueStores(siding_object_, "osa", load)) {
                runner_->SidingTrainDue(runner_->Time(), 0.0);
                runner_->RegimentTellsTrain(load, start ? kToldAtStartS : kRegimentTellsS);
            }
        } else {
            FollowRearTrains(start);
        }
        if (!runner_->SetSidingWorking(share)) return;
        const bool open = share > campaign::TechnicalBattery::kOutOfAction;
        if (open == siding_open_) return;
        siding_open_ = open;
        if (!runner_->RegimentTellsSiding(!open, start ? kToldAtStartS : kRegimentTellsS)) {
            Note(std::string("not told (no R-111 in the session): the technical battery ") + (open ? "issuing again" : "out of action"));
        }
    }
    static constexpr double kSidingObjectM = 1500.0;  // sam3d: the war's technical battery this near the session's siding
    static constexpr double kBridgeOnCrossingM = 100.0;  // sam3d: a bridge on the road crossing this near (the rail bridges lie
                                                         // kilometres from any but the capital's, 134 m from its road bridge)
    static constexpr double kRegimentRoadsM = 50000.0;   // sam3d: the bridges the regiment tells the battery of, this near it
    static constexpr double kStandsAbove = 0.3;      // as raid_scenario.hpp's: at or below it a post is out of action
    static constexpr double kOurRadarsM = 250000.0;  // as raid_scenario.hpp's: the regiment's radars this near the battery
    static constexpr double kNeighboursM = 60000.0;     // sam3d: the regiment's other batteries this near ours fight in the session
                                                        // (the raids in the session come within 70 km: scenario.clip_m)
    static constexpr double kNeighbourMovedM = 500.0;   // sam3d: one this far from where it was joined has gone elsewhere
    static constexpr int kNeighbourMissiles = 24;       // a battery's four launchers' six (raid_scenario.hpp's cap)
    static constexpr double kRadarUpM = 2.0;         // as raid_scenario.hpp's radar positions
    static constexpr double kToldAtStartS = 90.0;    // sam3d: after the regiment's first word to the battery
    static constexpr double kRegimentTellsS = 180.0; // sam3d: the radar company reports up, the regiment passes it on

    // F5.2 (see the header): U2 and the front from afar, read every kUnitsEveryS and the fx values' every_s of the session.
    void StartGroundUnits() {
        if (!campaign_ || campaign_->Ground() == nullptr || runner_->MutableNav() == nullptr) return;
        units_.Start(campaign_->Ground()->Data());
        StepGroundUnits(true);
    }
    void StepGroundUnits(bool start) {
        if (!units_.Started()) return;
        const double t = runner_->Time();
        const groundwar::GroundWar& w = *campaign_->Ground();
        const airwar::LineOfContact& line = campaign_->FrontLine();
        const Vec3 centre = BatteryCentre();
        if (start || t + 1e-9 >= next_units_s_) {
            next_units_s_ = t + kUnitsEveryS;
            std::vector<groundwar::U2Unit> now = groundwar::U2Near(w, line, ToTheatre(centre), u2_radius_m_, units_.OurTypeList(), campaign_->Now());
            for (groundwar::U2Unit& u : now) u.place = FromTheatre(u.place);
            units_.Apply(now, *runner_->MutableNav(), t, runner_->LightNow().dark);
        }
        if (!start && t + 1e-9 < next_fire_s_) return;
        next_fire_s_ = t + front_fx_.every_s;
        std::vector<groundwar::FrontContact> contacts = groundwar::FrontContacts(w, line);
        if (contacts.empty()) return;
        for (groundwar::FrontContact& c : contacts) c.at = FromTheatre(c.at);
        const ScenarioDef& def = runner_->Def();
        groundwar::FrontAir air;
        if (def.has_weather) {
            air.temperature_k = def.weather.surface_temperature_c + 273.15;
            air.rh_pct = fx::RelativeHumidityPct(def.weather.surface_temperature_c, def.weather.surface_dewpoint_c);
            air.pressure_pa = def.weather.qnh_hpa * 100.0;
        }
        for (const fx::Event& e : groundwar::DistantFire(contacts, centre, t, fire_step_, air, front_fx_, seed_)) {
            runner_->Fx().Push(e);
            ++salvos_;
        }
        ++fire_step_;
        if (t + 1e-9 < next_glow_s_) return;
        next_glow_s_ = t + front_fx_.glow_every_s;
        const double visibility_m = def.weather.visibility_km * 1000.0;
        for (const fx::Event& e : groundwar::FireGlows(contacts, centre, t, glow_step_, runner_->LightNow().dark, visibility_m, front_fx_, seed_)) {
            runner_->Fx().Push(e);
            ++glows_;
        }
        ++glow_step_;
    }
    static constexpr double kUnitsEveryS = 60.0;  // sam3d: U2's places read every minute of the session

    // A theatre point in the session's frame (on the ground).
    Vec3 FromTheatre(const Vec3& theatre_enu) const {
        Vec3 to = airwar::MoveFrame(LocalFrame(campaign_->Data().theatre.origin), LocalFrame(runner_->Def().origin), theatre_enu);
        to.z = 0.0;
        return to;
    }
    // A session point in the theatre's frame (on the ground).
    Vec3 ToTheatre(const Vec3& session_enu) const {
        Vec3 to = airwar::MoveFrame(LocalFrame(runner_->Def().origin), LocalFrame(campaign_->Data().theatre.origin), session_enu);
        to.z = 0.0;
        return to;
    }

    std::unique_ptr<airwar::AirCampaign> campaign_;
    std::string theatre_file_;      // the war's data files, for its save (O1)
    std::string faction_file_;
    bool seams_ = false;
    bool briefing_due_ = false;     // the briefing's hour has come; held once the sky is clear
    Seam seam_;
    bool seam_ready_ = false;
    double task_seen_given_s_ = -1.0;  // the task's given time the last seam watch saw (WatchTaskStart)
    bool task_seam_due_ = false;
    // O5: the summing up.
    RegimentStanding standing_;
    std::vector<SummingUp> summings_;
    std::vector<std::string> summing_lines_;  // to be said at the next briefing
    double summed_from_s_ = 0.0;              // the next day's record starts here
    bool summed_once_ = false;                // resumed at a briefing: its summing up was made before the save
    std::vector<CrewGrade> prior_crew_grades_;
    int seams_taken_ = 0;
    std::unique_ptr<command::InfoNet> net_;          // F4.4: the campaign's pipeline (the fronts on)
    std::unique_ptr<command::CampaignFeed> feed_;
    command::OwnAirDef own_air_;                     // F5.1: the sky's sharing, for the situation maps' layout
    RegimentWatch watch_;
    double pumped_h_ = -1.0;
    double split_m_ = 5000.0;
    std::unique_ptr<ScenarioRunner> runner_;
    std::unique_ptr<ScenarioRunner> osa_;  // O3: the battery's Osa beside the post (null none)
    std::string osa_callsign_;
    BriefingsData brief_;                 // O3 (present: the orders as people give them)
    Trip trip_ = Trip::AtPost;
    double next_brief_s_ = -1.0;
    bool brief_held_ = false;
    bool papers_given_ = false;
    double brief_end_s_ = -1.0;
    double drive_s_ = -1.0;
    int briefings_held_ = 0;
    int briefings_missed_ = 0;
    double table_until_s_ = -1.0;
    bool osa_table_out_ = false;
    double next_news_s_ = -1.0;
    double last_news_s_ = -1.0;
    int news_given_ = 0;
    int gathering_seen_ = 0;
    std::size_t scene_seen_ = 0;
    double osa_card_s_ = -1e18;
    double osa_route_s_ = -1e18;      // O2: the post's march plan the Osa has its route card from
    double osa_route_end_s_ = -1e18;
    int radio_orders_heard_ = 0;
    // O6: the regiment's command post (a place: its briefings there) and where its column is going ("" not moving).
    std::string cp_place_;
    std::string cp_going_;
    // The regiment's posts (command/post_siting.hpp, campaign/regiment_posts.hpp; posts_on_ false: none).
    static constexpr const char* kKpPlaceId = "rgt_cp";          // the chain's place the ÐšÐŸ is
    static constexpr const char* kKpNextId = "rgt15_kp_next";    // where the ÐšÐŸ's column is going
    static constexpr double kFoundPostM = 1000.0;                 // he finds the post when he comes this near it
    command::PostSitingData posts_data_;
    RegimentPosts posts_;
    bool posts_on_ = false;
    // The division's posts its commander sites and moves (post_siting.json's "superior"; div_on_ false: they stand still).
    command::PostSitingData div_data_;
    RegimentPosts div_posts_;
    bool div_on_ = false;
    // The regiment's tracing's own marks, drawn when the task was handed over (keyed by its hour).
    mutable double tracing_key_s_ = -1e18;
    mutable std::vector<command::HeldMark> tracing_;
    double posts_raids_h_ = -1e18;  // the latest report of a raid the commander has weighed (campaign hours)
    Vec3 posts_away_{0.0, -1.0, 0.0};
    bool drive_on_ = false;         // the battery commander sent on from where he believed the post was
    MapPoint drive_to_;             // where his car is driving to for the briefing
    int sent_on_ = 0;               // times he found the post gone from where he believed it
    std::string posts_march_to_;    // the task's area the battery has set off for ("" not on its way to one)
    static constexpr double kPostOverlandMps = 5.0;  // sam3d: a post's vehicles with no mobility class known
    double merge_read_s_ = -1.0;        // 21.6: the battery's report the regiment last read for a merge
    double fell_recorded_s_ = -1.0;     // 21.6: the runner's commander's fall recorded in the chain
    double arrived_recorded_s_ = -1.0;  // and his replacement's arrival
    double cp_overland_s_ = -1.0;  // O6: across country, the reckoned arrival (< 0: by the roads, or not moving)
    FlightLine line_;
    double next_support_s_ = 0.;
    bool support_due_ = false;
    Vec3 support_point_;
    // A reported opponent and our own formation in the same sector. Use the
    // reported front, never a hidden formation's position.
    bool SupportRequest() {
        const auto* g = campaign_->Ground();
        if (!g) return false;
        const auto& line = campaign_->FrontLine();
        const auto& pic = g->Picture(groundwar::Side::Ours);
        const auto& shares = campaign_->FighterShares();
        double best=-1.;
        for (std::size_t sector = 0; sector < line.SectorCount(); ++sector) {
            double ours=0., theirs=0.;
            for (std::size_t i=0; i<pic.units.size(); ++i) {
                const auto& u = pic.units[i];
                if (u.out || u.sector != static_cast<int>(sector) || campaign_->Now()-u.observed_h > 6. ||
                    u.source == groundwar::PictureSource::None || u.source == groundwar::PictureSource::Prior) continue;
                const double weight=1./(1.+std::max(0.,campaign_->Now()-u.observed_h));
                if (g->Formations()[i].unit.side == groundwar::Side::Ours) ours+=weight;
                else theirs+=weight;
            }
            if (ours<=0. || theirs<=0.) continue;
            const double urgency=theirs/(1.+ours)+(sector<shares.size() ? shares[sector] : 0.);
            if (urgency<=best) continue;
            const auto& sec = line.Sector(sector);
            const double a = .5*(sec.from_m+sec.to_m);
            if (pic.line_m.empty()) continue;
            const auto k = std::min(pic.line_m.size()-1,static_cast<std::size_t>(std::max(0.,a/line.StationSpacing())));
            const Vec3 point=FromTheatre(line.PointAt(a)+line.InwardNormal(a)*pic.line_m[k]);
            if (line_.Danger(point)) continue;
            best=urgency;
            support_point_=point;
        }
        return best>=0.;
    }
    std::unique_ptr<airwar::LivePackages> live_;
    std::unique_ptr<RegimentTasking> regiment_;
    double h0_ = 0.0;
    std::string at_;                // the task's position the campaign has our battery at ("": where it started)
    int moves_ = 0;
    double arrived_h_ = kNeverH;    // the campaign hour the battery came to the position it holds
    double next_decide_s_ = 0.0;
    std::vector<GivenTask> given_;
    std::vector<OurPost> ours_;
    double next_posts_s_ = 0.0;
    RadarWord radar_word_;          // O7: what the regiment hears of its radars
    std::size_t radar_wrecks_read_ = 0;
    bool relief_resume_ = false;    // O7: resumed with the reserve on its way: its march made again
    // O7: the officers' redeployments in the session.
    std::string faction_;
    double in_line_h_ = -1.0;       // the battery's first ready report at a position since it last rested (campaign hours)
    double report_seen_s_ = -1.0;
    enum class Relief { None, Coming, Resting };
    Relief relief_state_ = Relief::None;
    TaskingDecision relief_d_;
    double relief_fact_s_ = -1.0;
    double rest_until_s_ = -1.0;
    std::vector<OurBridge> bridges_;
    std::vector<OurNeighbour> nb_;
    DoctrineProfile doctrine_;
    bool has_doctrine_ = false;
    static constexpr const char* kDoctrineFile = "campaign/doctrine.json";
    double next_neighbours_s_ = 0.0;
    double next_bridges_s_ = 0.0;
    std::vector<OurDepot> depots_;
    double next_depots_s_ = 0.0;
    std::string siding_object_;
    bool siding_open_ = true;
    double siding_function_ = 1.0;
    std::string rear_object_;
    std::vector<RearTrain> trains_;
    int trains_told_ = 0;
    bool rail_cut_noted_ = false;
    std::vector<std::string> notes_;
    unsigned seed_ = 1;
    groundwar::SessionUnits units_;      // F5.2: U2
    double u2_radius_m_ = 20000.0;       // MissionSessionDef::u2_radius_m
    groundwar::FrontFxValues front_fx_;
    double next_units_s_ = 0.0;
    double next_fire_s_ = 0.0;
    double next_glow_s_ = 0.0;
    std::uint64_t fire_step_ = 0;
    std::uint64_t glow_step_ = 0;
    int salvos_ = 0;
    int glows_ = 0;
    OutcomeLedger outcomes_;
    std::string covered_place_;     // the task's covered place the ledger has
    std::string column_task_;       // the covered march the ledger has (14.6)
    int column_struck0_ = 0;        // the battery's vehicles struck before its order
    bool returns_told_ = false;     // 18.3: the analysts' double taps passed to the battery
    std::string aim_told_;          // 13.1: the analysts' reading of the enemy's aim passed to the battery
    NeedsRules needs_rules_;        // 19.2: the crews' needs (crew_needs.hpp)
    CrewNeeds crew_needs_;
    bool needs_on_ = false, needs_said_ = false;
    std::size_t morale_raids_ = 0;  // the raids counted, and the vehicles lost and aircraft downed counted (19.2's morale)
    int morale_lost_ = 0, morale_kills_ = 0;
    int needs_reports_ = 0;
    double needs_offset_h_ = 0.0;   // campaign hours to hours from the first day's local midnight
    double needs_at_h_ = 0.0;       // lived through to here (those hours)
    ThreatEstimate threat_;         // 21.2: the regiment's, at its last decision
    int told_quiet_ = -1;           // ... the quietest part of the day told the battery (an airwar::DayPart; < 0: none)
    std::string covered_object_;    // its theatre object
    std::string covered_name_;      // its name, as the regiment says it
    int covered_band_ = -1;         // its state as the battery was last told (CoveredBand), -1 no covered object
    int covered_told_ = 0;          // the regiment's words on it said this session
    std::size_t ledgered_ = 0;      // played packages in the ledger
    double next_seen_s_ = 0.0;
    command::InterceptData idata_;       // our radio intercept service (roadmap B9)
    command::InterceptDesk desk_;
    command::InterceptBridge ibridge_;
    bool intercept_on_ = false;
    struct Dummy {
        std::string post;      // its transmitter in the session's air radio
        std::string corridor;  // the false corridor
        int day = 0;           // the campaign day of its use
        double until_s = 0.0;  // the session time its hours end
        bool told = false;     // the campaign has the enemy's word on it
    };
    std::vector<Dummy> dummies_;  // our dummy transmitters (roadmap S6's follow-ups)
    std::vector<Told> told_;
    std::set<std::string> told_calls_;  // the calls the fast road has told already
    double next_watch_s_ = 0.0;
    double next_summary_s_ = 0.0;
    double summary_from_s_ = 0.0;
    int summaries_ = 0;
};

}  // namespace campaign
}  // namespace simcore
