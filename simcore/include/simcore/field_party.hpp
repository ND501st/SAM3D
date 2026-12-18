// Field work at a halt. Times and the locally attached works lorry are gameplay estimates.
// Movement and earshot are supplied by ScenarioRunner. Only earned construction survives a relief.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include "simcore/field_journey.hpp"
#include "simcore/field_work.hpp"
#include "simcore/watch_rest.hpp"

namespace simcore {
enum class FieldAct {
    Left, Right, Ahead, Rejoin, Abandon, Confirm, PostFirst, PitFirst, Post, Dig, Call, Unload, Roof,
    Relief, Request, Machine, Enter, Leave, Rest, Dominoes, Pass, Sticks, One, Two, Three, Pause, Return, Clear, Rhythm, Beat, Assist, Watch, Directive, Nap, Tile, LastTile = Tile + 13
};
struct FieldChoice { FieldAct act; std::string label; };

struct FieldSite {
    bool marked = false;
    std::string holder;  // whose map case carries the pencil mark
    VehiclePose frame;  // map table, fixed in the scenario frame even when the vehicle leaves
    double post_s = 0., dig_s = 0., unload_s = 0., roof_s = 0.;
    // One jointly signed issue per halt. Progress and expenditure survive a change of crew.
    bool joint = false, issued = false;
    double plant_s = 0.;  // fuel already spent on the single machine shift, including setting up
    static constexpr double setup_s = 90., powered_s = 480.;
    int priority = 0;  // read back at the map case: 1 canvas first, 2 shovel work first
    double respite_s = 0.;  // cooldown on campaign recovery
    static constexpr double post_time = 300., dig_time = 1800., unload_time = 120., roof_time = 600.;
    bool Post() const { return post_s >= post_time; }
    bool Pit() const { return dig_s >= dig_time; }
    bool Timber() const { return unload_s >= unload_time; }
    // Bits run from entrance to back wall. A breach leaves neighbouring
    // sections standing. A replacement issue needs another joint receipt.
    int broken = 0;
    bool reissue = false;
    double cleared_s = 0.;
    int Bays() const { return (broken&1)+((broken>>1)&1)+((broken>>2)&1); }
    double ClearTime() const { return Bays()*120.; }
    bool Debris() const { return cleared_s<ClearTime(); }
    bool Roof() const { return !broken && roof_s >= roof_time; }
    static int Bay(double y) { return std::clamp(int((y-7.5)*3./3.5),0,2); }
    bool Covered(double y) const { return Roof() || (broken && !(broken & (1<<Bay(y)))); }
    void Breach(double y) {
        if (!Covered(y)) return;
        broken|=1<<Bay(y);
        roof_s=std::min(roof_s,roof_time-Bays()*180.);
        unload_s=0.;
        reissue=joint;
    }
    // The visible cut and the first-person floor use this same profile. Local x is
    // across the entrance, y along the walk from the map case. Game geometry in metres.
    double Depth() const { return 1.85 * std::clamp((dig_s - 120.) / 1380., 0., 1.); }
    double Floor(double x, double y) const {
        const double ramp = std::clamp((y - 4.) / 3.5, 0., 1.);
        return std::abs(x) <= 1.65 && y < 11. ? -Depth() * ramp : 0.;
    }
    bool Walkable(const Vec3& a, const Vec3& b) const {
        if (Depth() < .01) return true;
        const int n = 1 + static_cast<int>((b-a).HorizontalLength() / .15);
        Vec3 last = a;
        for (int i = 1; i <= n; ++i) {
            const Vec3 next = a + (b - a) * (double(i) / n);
            if (std::abs(Floor(last.x,last.y) - Floor(next.x,next.y)) > .14) return false;
            last = next;
        }
        return true;
    }
    // Game exposure states. Only the interior is under the roof. A player on
    // the ramp, or a partner still outside, has a separate result.
    enum class Cover { Open, Below, Inside };
    Cover Shelter(const Vec3& enu) const {
        const Vec3 q=frame.ToBody(enu);
        if (!marked || !Pit() || std::abs(q.x)>1.65 || q.y<7.5 || q.y>=11.) return Cover::Open;
        return Covered(q.y) ? Cover::Inside : Cover::Below;
    }
    // Route guided walkers through the entrance, including a recall to the vehicle.
    std::vector<Vec3> AroundCut(const Vec3& a, const Vec3& b) const {
        std::vector<Vec3> path;
        if (!marked || Depth()<.01) return path;
        const auto from=frame.ToBody(a), to=frame.ToBody(b);
        if ((from-to).HorizontalLength()<.01 || (std::min(from.y,to.y)>11.) || std::max(from.y,to.y)<4.) return path;
        auto portal=[&](const Vec3& q) {
            if (q.y<4.) return;
            const double side=q.x<0. ? -1. : 1.;
            if (q.y>=11. && std::abs(q.x)<2.7) path.push_back(frame.ToEnu({side*2.8,q.y+.15,0.}));
            const bool in=std::abs(q.x)<=1.65 && q.y<11.;
            path.push_back(frame.ToEnu({in ? std::clamp(q.x,-.9,.9) : side*2.8,3.55,0.}));
        };
        if (!Walkable(from,to)) {
            portal(from);
            const auto last=path.size();
            portal(to);
            std::reverse(path.begin()+last,path.end());
        }
        return path;
    }
    Vec3 Point(int place) const {
        if (place == 3) return frame.ToEnu(Vec3{-3., 6., 0.});
        if (place == 4) return frame.ToEnu(Vec3{0., 9.5, 0.});
        return frame.ToEnu(Vec3{0., place == 1 ? 8. : place == 2 ? -6. : 0., 0.});
    }
};

// Double-six block dominoes. Seven each, no draw, both ends playable. On a block
// the lower pip count wins. The opponent sees only his own rack and the ends.
struct TableGame {
    std::vector<int> hands[2];
    int ends[2] = {-1,-1};
    bool passed = false;
    int left = 0;
    double reply_s = 0.;
    std::string last;
    std::uint32_t seed = 1;
    int Sample(int count) {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<int>((seed >> 8) % static_cast<unsigned>(count)) + 1;
    }
    void Deal() {
        std::vector<int> bag;
        for (int a = 0; a <= 6; ++a)
            for (int b = a; b <= 6; ++b) bag.push_back(a * 7 + b);
        for (auto& hand : hands) for (int i = 0; i < 7; ++i) {
            auto it = bag.begin() + Sample(static_cast<int>(bag.size())) - 1;
            hand.push_back(*it);
            bag.erase(it);
        }
    }
    static std::string Tile(int t) { return "[" + std::to_string(t/7) + "|" + std::to_string(t%7) + "]"; }
    static int Pips(int t) { return t/7 + t%7; }
    static int Sum(const std::vector<int>& hand) {
        int total = 0;
        for (int t : hand) total += Pips(t);
        return total;
    }
    std::vector<int> Options(int player) const {
        std::vector<int> moves;
        int index = 0;
        for (int t : hands[player]) {
            for (int edge = 0; edge < (ends[0] == ends[1] ? 1 : 2); ++edge)
                if (ends[edge] < 0 || t/7 == ends[edge] || t%7 == ends[edge]) moves.push_back(2 * index + edge);
            ++index;
        }
        return moves;
    }
    int Turn(bool npc, int take) {
        const std::string who = npc ? "Mate" : "You";
        reply_s = npc ? 0. : 3.;
        if (left > 0) {
            if (npc) {
                take = (left - 1) % 4;
                if (!take || Sample(4) == 1) take = Sample(std::min(3, left));
            }
            left -= take;
            last = who + " took " + std::to_string(take);
            return left ? 0 : npc ? 1 : -1;
        }
        auto& hand = hands[npc ? 1 : 0];
        const auto moves = Options(npc ? 1 : 0);
        if (moves.empty()) {
            last = who + " passed";
            if (passed) {
                int diff = Sum(hands[1]) - Sum(hands[0]);
                return diff == 0 ? 2 : diff > 0 ? 1 : -1;
            }
            passed = true;
            return 0;
        }
        if (npc) {
            take = moves.front();
            for (int i : moves) if (Pips(hand[i/2]) > Pips(hand[take/2])) take = i;
        }
        passed = false;
        const int t = hand[take/2];
        hand.erase(hand.begin() + take/2);
        int& edge = ends[take%2];
        if (edge < 0) { ends[0] = t/7; ends[1] = t%7; }
        else edge = edge == t/7 ? t%7 : t/7;
        last = who + " played " + Tile(t);
        return hand.empty() ? (npc ? -1 : 1) : 0;
    }
};

// Archives belong to the campaign, irrespective of the current vehicle.
// One authored, vacated farm in fictional Pannonia. Other town meshes
// have no surveyed doors, ownership or room plan and remain scenery.
struct Farmstead {
    bool active=false, office=false, cached=false, carried=false, park=false;
    static constexpr double heading=300.0;
    static VehiclePose Barn() { return {{9986.3976592429,-8529.4813220625,0.},DegToRad(heading)}; }
    static VehiclePose House() { auto f=Barn(); f.origin=f.ToEnu({12.0,0.,0.}); return f; }
    bool Near(const Vec3& p,double d) const { return active && (Barn().origin-p).HorizontalLength()<d; }
    bool Inside(const Vec3& p) const {
        const auto q=Barn().ToBody(p);
        return active && std::abs(q.x)<1.1 && std::abs(q.y)<3.;
    }
    enum class Station { Outside, Barn, Desk, Store, Room };
    Station At(const Vec3& p) const {
        if (!Near(p,21.)) return Station::Outside;
        auto q=Barn().ToBody(p);
        if (std::abs(q.x)<5. && std::abs(q.y)<10.) return Station::Barn;
        q=House().ToBody(p);
        if (std::abs(q.x)>=3.5 || std::abs(q.y)>=4.) return Station::Outside;
        if (q.y>1.25 && std::abs(q.x)<1.8) return Station::Desk;
        if (q.x>1.45 && std::abs(q.y)<1.2) return Station::Store;
        return Station::Room;
    }
    bool Walk(const Vec3& a,const Vec3& b) const {
        if (!active || !Near(a,25.+(b-a).HorizontalLength())) return true;
        const int steps=1+static_cast<int>((b-a).HorizontalLength()*6.);
        for (int i=1;i<=steps;++i) {
            const auto p=a+(b-a)*(double(i)/steps);
            auto q=Barn().ToBody(p);
            const double x=std::abs(q.x), y=std::abs(q.y);
            if ((std::abs(x-5.)<.4 && y<10.3) || (x>3.15 && x<5.3 && std::abs(y-10.)<.42) ||
                (x>3.55 && x<5. && y<6.)) return false;
            q=House().ToBody(p);
            const double side=std::abs(q.x);
            if ((std::abs(side-3.5)<.4 && std::abs(q.y)<4.35) ||
                (side<3.85 && (std::abs(q.y-4.)<.4 || (side>.82 && std::abs(q.y+4.)<.4))) ||
                (side<1.45 && q.y>2.35 && q.y<3.8) ||
                (std::abs(q.x-2.95)<.7 && std::abs(q.y)<1.5) ||
                (std::abs(q.x+2.95)<.7 && std::abs(q.y)<1.6)) return false;
        }
        return true;
    }
    bool Transfer(int& ready,int& issued) {
        if (!office) return false;
        if (cached) { cached=false; carried=true; ++ready; return true; }
        if (ready<1) return false;
        --ready;
        if (!carried) ++issued;
        carried=false;
        cached=true;
        return true;
    }
};
struct FieldRecord {
    Farmstead farm;
    std::vector<FieldSite> vacant;
    int used=0, available=0;  // cumulative signed issues and the last spendable balance
    // A straight drive-through cut. In body space x is lateral, y is along the ramps.
    // Five planar faces meet without a vertical step at the lip. Dimensions are game clearances.
    struct Stand {
        Vec3 point;
        double heading=0., cover=0., screen=0.;
        int design=0;
        double dug=0.;
        static constexpr double half_width=4.5, half_length=16., side=1.8, ramp=10., stop=23.;
        VehiclePose Frame() const { return {point,DegToRad(heading)}; }
        double Depth() const {
            const double depth=design==4 ? 1.45 : design==3 ? 1.2 : design==2 ? .72 : .40;
            return depth*std::floor(std::clamp(dug,0.,1.)*8.+1e-6)/8.;
        }
        double Floor(double x,double y) const {
            return -Depth()*std::clamp(std::min((half_width-std::abs(x))/side,
                                                (half_length-std::abs(y))/ramp),0.,1.);
        }
        bool Fits(const Vec3& at) const {
            const auto p=Frame().ToBody(at);
            return std::abs(p.x)<=1. && std::abs(p.y)<=2.5;
        }
    };
    double Floor(double x,double y) const {
        for (const auto& k:stands) {
            if (std::abs(k.point.x-x)>18. || std::abs(k.point.y-y)>18.) continue;
            const auto p=k.Frame().ToBody({x,y,0.});
            const double z=k.Floor(p.x,p.y);
            if (z<0.) return z;
        }
        return 0.;
    }
    std::vector<Stand> stands;
    std::string received, received_place;
    double received_h=-1.;
    void File(const FieldSite& site) {
        if (!site.marked || (site.dig_s<=0. && site.post_s<=0.)) return;
        auto copy=site;
        copy.holder.clear();
        // Personal authorisations and machine time do not renew when a crew moves on.
        copy.joint=false;
        for (auto& prior:vacant) {
            if ((prior.frame.origin-copy.frame.origin).HorizontalLength()<.5) { prior=copy; return; }
        }
        vacant.push_back(copy);
    }
    bool Find(const Vec3& pos,FieldSite& site) {
        auto best=vacant.end();
        double d=90.;
        for (auto it=vacant.begin();it!=vacant.end();++it) {
            const double gap=(it->frame.origin-pos).HorizontalLength();
            if (gap<d) { d=gap; best=it; }
        }
        if (best==vacant.end()) return false;
        site=*best;
        vacant.erase(best);
        return true;
    }
    std::string Summary(double now) const {
        if (received_h<0. || received_h>now+1e-6) return "Works unconfirmed. No return received.";
        const auto age=static_cast<int>((now-received_h)*60.);
        return "Battery return, "+std::to_string(age)+" min ago"+(age>=180 ? " (stale)":"")+". "+received;
    }
};
struct FieldParty {
    bool campaign=false, off_watch=false, issue=false;
    std::string roster, directive;
    FieldSite site;
    std::string leader, partner, note;
    FieldAct task = FieldAct::Pause;
    TableGame game;
    double elapsed_s = 0., recovery = 0.;
    FieldJourney journey;
    FieldHaul haul;
    FieldRhythm rhythm;
    bool LiftJob() const { return task==FieldAct::Unload || (task==FieldAct::Post && site.post_s>=60. && site.post_s<210.); }
    bool HandsOn() const { return task==FieldAct::Post || task==FieldAct::Unload || task==FieldAct::Roof; }
    bool NeedsVisitor() const { return task==FieldAct::Relief || (linked && task==FieldAct::Roof); }
    double shaken_s = 0.;
    bool truck = false, together = false, met = false, lane = false;
    bool linked = false, machinery = false, loan_here = false;
    bool machine = false;
    bool OnSite() const { return machine && journey.Waiting() && site.dig_s < 1500.; }
    std::string liaison, source;
    int place = 0;
    bool confirm = false;
    bool Active() const { return !leader.empty(); }
    bool Playing() const { return task == FieldAct::Sticks || task == FieldAct::Dominoes; }
    bool Parked() const { return truck && journey.Waiting() && !site.Timber(); }
    Vec3 Meeting() const { return site.frame.ToEnu(Vec3{-1.4, -.8, 0.}); }
    Vec3 At(bool mate) const {
        return site.Point(place) + (site.frame.ToEnu(Vec3{mate ? 0.9 : -0.9, 0., 0.}) - site.frame.origin);
    }
    std::string Destination() const { return "field_" + std::to_string(place); }
    void Pause(const std::string& why) {
        rhythm={};
        task = FieldAct::Pause;
        note = why;
        elapsed_s = 0.;
    }
    void FinishGame(int result) {
        if (!result) return;
        Pause(game.last + (result == 2 ? "  /  Draw" : result > 0 ? "  /  You won" : "  /  Mate won"));
        Recover(0.01);
    }
    void Recover(double amount) {
        if (site.respite_s > 0.) return;
        recovery += amount;
        site.respite_s = 3600.;
    }
    static std::string Clock(double seconds) {
        const int s = static_cast<int>(std::ceil(std::max(0., seconds)));
        return std::to_string(s / 60) + (s % 60 < 10 ? ":0" : ":") + std::to_string(s % 60);
    }
    std::vector<FieldChoice> Choices() const {
        using A = FieldAct;
        if (!Active()) {
            std::vector<FieldChoice> result;
            if (site.marked) result={{A::Rejoin,"Rejoin the work party"},
                {confirm ? A::Confirm : A::Abandon,confirm ? "Confirm handover - works stay" : "Leave site for the next crew"}};
            else result={{A::Left,"Survey left of vehicle"},{A::Right,"Survey right of vehicle"},{A::Ahead,"Survey ahead"}};
            if (campaign) result.push_back({A::Watch,"Read duty and works slip"});
            if (issue) result.push_back({A::Directive,"Next works order / "+directive});
            return result;
        }
        std::vector<FieldChoice> v;
        if (shaken_s > 0.) {
            if (site.Roof() && place!=4) v.push_back({A::Enter, "Take shelter together"});
            v.push_back({A::Return, "Stand down and board"});
            return v;
        }
        if (task == A::Dominoes && game.reply_s <= 0.) {
            for (int move : game.Options(0)) {
                const auto tile = static_cast<A>(static_cast<int>(A::Tile) + move);
                v.push_back({tile, "Play " + game.Tile(game.hands[0][move/2]) +
                    (game.ends[0] == game.ends[1] ? "" : move%2 ? " on right" : " on left")});
            }
            if (v.empty()) v.push_back({A::Pass, "Pass - no match"});
        }
        if (task == A::Sticks && game.reply_s <= 0.) {
            v.push_back({A::One, "Take one"});
            if (game.left >= 2) v.push_back({A::Two, "Take two"});
            if (game.left >= 3) v.push_back({A::Three, "Take three"});
        }
        if (HandsOn() && together && (!NeedsVisitor() || loan_here)) {
            if (rhythm.Active()) {
                v.push_back({A::Beat, rhythm.Lift() ? "Hold to lift, release to lower" : "Strike between partner blows"});
                v.push_back({A::Assist, "Let the pair set the pace"});
            } else v.push_back({A::Rhythm, LiftJob() ? "Take the weight together" : "Match your partner's hammer"});
        }
        if (task != A::Pause) v.push_back({A::Pause, Playing() ? "Leave game" : "Pause work"});
        else {
            if (!site.priority) {
                v.push_back({A::PostFirst, "Brief pair - post shelter first"});
                v.push_back({A::PitFirst, "Brief pair - dugout first"});
            } else {
                if (!site.Post() && (site.priority == 1 || site.Pit()))
                    v.push_back({A::Post, site.post_s < 60. ? "Peg out command post shelter" : site.post_s < 210. ? "Raise poles and canvas" : "Fit map board and log"});
                if (linked && (!site.joint || site.reissue) && !machine && !truck)
                    v.push_back({A::Relief, site.reissue ? "Countersign replacement timber" : "Ask other crew to sign the work sheet"});
                if (machinery && site.joint && !machine && !truck && !journey.Busy() && site.dig_s >= 120. && site.dig_s < 1500.)
                    v.push_back({A::Request, "Book EOV-4421 and operator"});
                if (OnSite()) v.push_back({A::Machine, "Guide the operator from the marker"});
                if (!machine && !site.Pit() && (site.priority == 2 || site.Post()))
                    v.push_back({A::Dig, site.dig_s < 120. ? "Mark cut and lift turf" : site.dig_s < 1500. ? "Dig in pairs with shovels" : "Dress the banks"});
                if (lane && site.Post() && !haul.Busy() && (!linked || (site.joint && !site.reissue)) && !machine && !truck && !journey.Busy() && !site.Timber()) v.push_back({A::Call, "Arrange timber delivery"});
                if (Parked()) v.push_back({A::Unload, "Meet driver and unload timber"});
                if (site.Debris()) v.push_back({A::Clear,"Clear broken timbers in pairs"});
                if (site.Pit() && site.Timber() && !site.Roof() && !site.Debris())
                    v.push_back({A::Roof, site.broken ? "Refit damaged roof sections" : "Line dugout and lay roof"});
                if (site.Roof() && place != 4) v.push_back({A::Enter, "Walk down into the dugout"});
                if (place == 4) v.push_back({A::Leave, "Walk up to the map case"});
                if (site.Pit() && !site.broken && (!site.Roof() || place == 4))
                    v.push_back({A::Rest, site.Roof() ? (campaign ? "Sleep in shelter / up to 45 min" : "Rest in the dugout") : "Rest by earth bank"});
            }
            if (!campaign || off_watch) {
                v.push_back({A::Dominoes, "Block dominoes - empty your rack"});
                v.push_back({A::Sticks, "Matches - last one loses"});
            } else v.push_back({A::Watch,"Read duty and works slip"});
        }
        v.push_back({A::Return, "Stand down and board"});
        return v;
    }

    void Begin(FieldAct a) {
        using A = FieldAct;
        if (a == A::Pause) { Pause("Off duty"); return; }
        if (Playing()) {
            FinishGame(game.Turn(false, a == A::One ? 1 : a == A::Two ? 2 : a == A::Three ? 3 : int(a) - int(A::Tile)));
            return;
        }
        place = a == A::Enter || (a == A::Rest && site.Roof()) ? 4 :
                a == A::Machine || a == A::Clear ? 3 : a == A::Dig || a == A::Roof || a == A::Rest ? 1 : a == A::Unload ? 2 : 0;
        task = a;
        elapsed_s = 0.;
        together = false;
        if (Playing()) {
            const auto seed = game.seed;
            game = TableGame{};
            game.seed = seed;
            if (a == A::Sticks) game.left = 16;
            else game.Deal();
        }
        note.clear();
    }
    void Tick(double dt, double effort, bool ready) {
        using A = FieldAct;
        site.respite_s = std::max(0., site.respite_s - dt);
        shaken_s=std::max(0.,shaken_s-dt);
        if ((truck && site.Timber()) || (machine && site.dig_s>=1500.)) {
            journey.Recall();
            truck=machine=false;
        }
        together = ready;
        if (!ready || task == A::Pause || (linked && task==A::Roof && !loan_here)) {
            if (!ready) rhythm={};
            return;
        }
        if (Playing()) {
            if (game.reply_s > 0. && (game.reply_s -= dt) <= 0.) FinishGame(game.Turn(true, 0));
            return;
        }
        elapsed_s += dt;
        auto work = [&](double& value, double end, const char* done) {
            value = std::min(end, value + rhythm.Step(dt) * effort);
            if (value >= end) Pause(done);
        };
        switch (task) {
        case A::Relief:
            if (!loan_here) elapsed_s = 0.;
            if (elapsed_s >= 45.) { site.joint = true; site.reissue=false; Pause("Both crews signed - stores released"); }
            break;
        case A::Request:
            if (elapsed_s >= 60.) { machine = true; site.issued = true; Pause("Engineer crew on the way"); }
            break;
        case A::Machine: {
            if (!OnSite()) { Pause("Wait for the driver"); break; }
            const double before = site.plant_s;
            site.plant_s = std::min(FieldSite::setup_s + FieldSite::powered_s, before + dt);
            const double used = std::max(0., site.plant_s - std::max(FieldSite::setup_s, before));
            site.dig_s = std::min(1500., site.dig_s + used * 1380. / FieldSite::powered_s);
            if (site.plant_s >= FieldSite::setup_s + FieldSite::powered_s) site.dig_s = 1500.;
            if (site.dig_s >= 1500.) Pause("Machine clear shortly - finish with shovels");
            break;
        }
        case A::Enter: Pause("Under cover - both inside"); break;
        case A::Leave: Pause("Back at the map case"); break;
        case A::PostFirst: case A::PitFirst:
            if (elapsed_s >= 30.) {
                site.priority = task == A::PostFirst ? 1 : 2;
                Pause(site.priority == 1 ? "Read back - command post first" : "Read back - dugout first");
            }
            break;
        case A::Post:
            if (site.post_s < 60.) work(site.post_s, 60., "Corners pegged");
            else if (site.post_s < 210.) work(site.post_s, 210., "Canvas up");
            else work(site.post_s, site.post_time, "Post shelter open - book timber");
            break;
        case A::Dig:
            if (site.dig_s < 120.) work(site.dig_s, 120., "Turf lifted");
            else if (site.dig_s < 1500.) work(site.dig_s, 1500., "Cut complete");
            else work(site.dig_s, site.dig_time, "Earth banks ready for a break");
            break;
        case A::Call:
            if (elapsed_s >= 30.) { truck = true; Pause("Load booked with the works crew"); }
            break;
        case A::Unload: work(site.unload_s, site.unload_time, "Timber received - driver released"); break;
        case A::Clear: work(site.cleared_s,site.ClearTime(),"Debris cleared - check replacement stores"); break;
        case A::Roof:
            work(site.roof_s, site.roof_time, "Dugout covered - rest under cover");
            if (site.roof_s>=site.roof_time) { site.broken=0; site.cleared_s=0.; }
            break;
        case A::Rest:
            if (elapsed_s >= (campaign && site.Roof() ? 2700. : 300.)) { Recover(site.Roof() ? .04 : .015); Pause("Break over"); }
            break;
        default: break;
        }
    }
    std::string Status() const {
        using A = FieldAct;
        if (!Active()) return note.empty() ? "Form a pair from your seat at a halt" : note;
        if (!together) return "Meet at " + std::string(place == 4 ? "the dugout" : place == 3 ? "the marker" : place == 1 ? "the cut" : place == 2 ? "the lorry" : "the map case") + " in earshot";
        if (shaken_s>0.) return "Recovering from shock   " + Clock(shaken_s);
        if (Playing()) {
            const std::string turn = game.reply_s > 0. ? "Mate" : "You";
            return task == A::Sticks ? turn + "  /  " + std::to_string(game.left) + " left   /   last loses" :
                turn + "   /   " + (game.ends[0] < 0 ? "lead any tile" :
                "ends " + std::to_string(game.ends[0]) + " ... " + std::to_string(game.ends[1])) +
                "   /   mate holds " + std::to_string(game.hands[1].size());
        }
        switch (task) {
        case A::PostFirst: case A::PitFirst:
            if (elapsed_s < 10.) return "Map case open - watch stays aboard";
            if (elapsed_s < 20.) return task == A::PostFirst ? "First raise canvas, then dig" : "First dig, then raise canvas";
            return "Read back - halt work on recall";
        case A::Relief: return loan_here ? "Signing together   " + Clock(45.-elapsed_s) : "Waiting for the other crew at the case";
        case A::Request: return "Releasing machine and fuel   " + Clock(60.-elapsed_s);
        case A::Machine: return site.plant_s < FieldSite::setup_s ? "Operator setting up   " + Clock(FieldSite::setup_s-site.plant_s)
            : "Operator and guides   " + Clock((1500.-site.dig_s) * FieldSite::powered_s / 1380.);
        case A::Post: return "Canvas and fittings   " + Clock(site.post_time - site.post_s);
        case A::Dig: return "Cut and banks   " + Clock(site.dig_time - site.dig_s);
        case A::Clear: return "Clearing debris   " + Clock(site.ClearTime()-site.cleared_s);
        case A::Roof:
            if (linked && !loan_here) return "Waiting for a third hand";
            return "Timber lining   " + Clock(site.roof_time - site.roof_s);
        case A::Call: return "Arranging delivery   " + Clock(30. - elapsed_s);
        case A::Unload: return "Receiving timber   " + Clock(site.unload_time - site.unload_s);
        case A::Rest: return "Resting   " + Clock((campaign && site.Roof() ? 2700. : 300.) - elapsed_s);
        default: return note;
        }
    }
};
}  // namespace simcore
