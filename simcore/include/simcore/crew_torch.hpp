// simcore/crew_torch.hpp — the crew's hand torches at night (roadmap R8, docs/crew/17_TORCH.md).
//
// Each crewman carries the army's flat signal torch (data/crew/torch.json: the KSF-1 on the 4.5 V battery 3336, with
// coloured filters). A man lights it only out of the vehicle (on the ground or the hull) in the battery's dark, and
// under light discipline through its blue filter, held low and pointed at the ground a few steps ahead; inside, the
// cabin's own lamps serve. An NPC lights his by that rule as he walks out (the crew chief to the aiming circle, a
// crewman paying out a line) and puts it out as he climbs back in. The player switches his own and may change its
// filter; it goes out when he is back inside.
//
// What it lights is drawn by Unreal (USimCrewTorchComponent). What the enemy may see of it is a point light at night
// (Allard's law at the ICAO night threshold): PerceptionFeed::Torch puts it before the pilots' eyes
// (air_war/perception_feed.hpp). Presentation and perception only: no crewman's knowledge comes from a torch.
#pragma once

#include <cmath>
#include <string>
#include <vector>

#include "simcore/console_data.hpp"
#include "simcore/crew_data.hpp"  // detail::ReadTextFile
#include "simcore/crew_mobility.hpp"
#include "simcore/json.hpp"
#include "simcore/light.hpp"

namespace simcore {

struct TorchFilter {
    std::string id;
    double transmittance = 1.0;  // the filter's share of the lamp's light (luminous)
    double r = 1.0, g = 1.0, b = 1.0;  // the light's colour through it
};

struct TorchDef {
    std::string model = "КСФ-1";
    double lamp_lumens = 7.6;
    double axial_cd = 200.0;             // white, on the beam's axis
    double beam_half_angle_deg = 14.0;
    double spill_half_angle_deg = 45.0;
    double aim_down_deg = 35.0;          // held low: the beam's axis this far below the horizontal
    double seen_white_cd = 4.7;          // what a watcher off the beam sees of the white torch held low
    double night_threshold_lux = 8e-7;   // the eye's threshold for a point light at night (ICAO)
    double run_time_h = 2.0;
    std::vector<TorchFilter> filters{{"white", 1.0, 1.0, 0.86, 0.68}, {"blue", 0.06, 0.25, 0.45, 1.0}};
    std::string discipline_filter = "blue";

    const TorchFilter* Filter(const std::string& id) const {
        for (const TorchFilter& f : filters) {
            if (f.id == id) return &f;
        }
        return nullptr;
    }
};

// Allard's law: the range at which a point light of `intensity_cd` gives the eye `threshold_lux` through air of
// `visibility_m` (Koschmieder: an extinction of 3.912 over the visibility), E = I exp(-sigma R) / R^2. 0 if it cannot
// reach the threshold at 1 m.
inline double AllardRangeM(double intensity_cd, double threshold_lux, double visibility_m) {
    if (intensity_cd <= 0.0 || threshold_lux <= 0.0) return 0.0;
    const double sigma = visibility_m > 0.0 ? 3.912 / visibility_m : 0.0;
    const auto e_at = [&](double r) { return intensity_cd * std::exp(-sigma * r) / (r * r); };
    if (e_at(1.0) < threshold_lux) return 0.0;
    double lo = 1.0, hi = std::sqrt(intensity_cd / threshold_lux);  // in a vacuum: the farthest it can be
    for (int i = 0; i < 60; ++i) {
        const double mid = 0.5 * (lo + hi);
        (e_at(mid) >= threshold_lux ? lo : hi) = mid;
    }
    return lo;
}

// How far an eye at night sees the torch through a filter (held low, off its beam).
inline double TorchSeenRangeM(const TorchDef& d, const TorchFilter& f, double visibility_m) {
    return AllardRangeM(d.seen_white_cd * f.transmittance, d.night_threshold_lux, visibility_m);
}

// The light on the ground a few steps ahead, in lux: the beam's axis on level ground from a hand at `hand_m`.
inline double TorchSpotLux(const TorchDef& d, const TorchFilter& f, double hand_m) {
    const double s = std::sin(DegToRad(d.aim_down_deg));
    const double range = hand_m / (s > 0.05 ? s : 0.05);
    return d.axial_cd * f.transmittance * s / (range * range);  // the light falls at the aim's angle on the ground
}

// When an NPC crewman lights his torch: out of the vehicle on the ground or the hull (a man in a hatch has the
// vehicle's lamps at hand) and the battery dark.
inline bool NpcLightsTorch(const MoverView& v, const SunLight& light) {
    return light.dark && !v.inside && (v.place == BodyPlace::Ground || v.place == BodyPlace::Hull);
}

struct TorchState {
    std::string station;
    bool on = false;
    bool player = false;
    std::string filter;     // the filter lit now
    Vec3 hand_enu;          // where the light is: his hand, at his side in front of him
    double heading_rad = 0.0;
};

// The crew's torches, one a man, updated from their bodies and the light each fixed step.
class CrewTorches {
public:
    CrewTorches() = default;
    explicit CrewTorches(const TorchDef& def) : def_(def) {}

    const TorchDef& Def() const { return def_; }
    void SetDef(const TorchDef& def) { def_ = def; }

    // The player's seat ("" none): his torch is his to switch, never the NPC rule's.
    void SetPlayerStation(const std::string& station) { player_station_ = station; }
    const std::string& PlayerStation() const { return player_station_; }

    // The player's switch: what he wants; it is lit only while he is out of the vehicle. Returns what he now wants.
    bool TogglePlayer() {
        player_wants_ = !player_wants_;
        return player_wants_;
    }
    void SetPlayerWants(bool on) { player_wants_ = on; }
    bool PlayerWants() const { return player_wants_; }
    // The player's filter: the next one in the torch's list (white, blue, red, green). Returns its id.
    const std::string& CyclePlayerFilter() {
        if (def_.filters.empty()) return player_filter_;
        std::size_t i = 0;
        for (; i < def_.filters.size(); ++i) {
            if (def_.filters[i].id == PlayerFilter()) break;
        }
        player_filter_ = def_.filters[(i + 1) % def_.filters.size()].id;
        return player_filter_;
    }
    const std::string& PlayerFilter() const { return player_filter_.empty() ? def_.discipline_filter : player_filter_; }

    // Each step: who has his torch lit, and where.
    void Update(const std::vector<MoverView>& bodies, const SunLight& light) {
        torches_.clear();
        for (const MoverView& v : bodies) {
            TorchState t;
            t.station = v.station;
            t.player = !player_station_.empty() && v.station == player_station_;
            const bool outside = !v.inside && (v.place == BodyPlace::Ground || v.place == BodyPlace::Hull);
            t.on = t.player ? (player_wants_ && outside) : NpcLightsTorch(v, light);
            t.filter = t.player ? PlayerFilter() : def_.discipline_filter;
            t.heading_rad = v.heading_rad;
            // His hand at his right side, a little in front, at the hip (0.9 m up).
            const double fwd = 0.25, right = 0.2;
            t.hand_enu = v.feet_enu + Vec3{fwd * std::sin(v.heading_rad) + right * std::cos(v.heading_rad),
                                           fwd * std::cos(v.heading_rad) - right * std::sin(v.heading_rad), 0.9};
            torches_.push_back(t);
        }
    }

    const std::vector<TorchState>& Torches() const { return torches_; }
    const TorchState* Of(const std::string& station) const {
        for (const TorchState& t : torches_) {
            if (t.station == station) return &t;
        }
        return nullptr;
    }
    int LitCount() const {
        int n = 0;
        for (const TorchState& t : torches_) n += t.on ? 1 : 0;
        return n;
    }

private:
    TorchDef def_;
    std::string player_station_;
    bool player_wants_ = false;
    std::string player_filter_;
    std::vector<TorchState> torches_;
};

// ---------------------------------------------------------------------------------------------- loading

namespace detail {

class TorchLoader : public ConsoleLoader {
public:
    bool Load(const json::Value& root, TorchDef& out) {
        if (!Keys(root, "", {"torch_id", "status", "notes", "source", "confidence", "model", "battery", "values", "filters", "discipline_filter"}) ||
            !Provenance(root, "")) {
            return false;
        }
        TorchDef d;
        std::string text;
        if (!RequireString(root, "", "model", d.model)) return false;
        const json::Value* values = root.Find("values");
        if (values == nullptr) return Fail("values", "required");
        struct Entry {
            const char* key;
            double* to;
            double lo;
            double hi;
        };
        const Entry each[] = {{"lamp_lumens", &d.lamp_lumens, 0.1, 1000.0},          {"axial_cd", &d.axial_cd, 0.1, 100000.0},
                              {"beam_half_angle_deg", &d.beam_half_angle_deg, 1.0, 60.0}, {"spill_half_angle_deg", &d.spill_half_angle_deg, 1.0, 89.0},
                              {"aim_down_deg", &d.aim_down_deg, 0.0, 90.0},           {"seen_white_cd", &d.seen_white_cd, 0.0, 10000.0},
                              {"night_threshold_lux", &d.night_threshold_lux, 1e-9, 1e-3}, {"run_time_h", &d.run_time_h, 0.0, 100.0}};
        if (!Keys(*values, "values",
                  {"lamp_lumens", "axial_cd", "beam_half_angle_deg", "spill_half_angle_deg", "aim_down_deg", "seen_white_cd", "night_threshold_lux",
                   "run_time_h"})) {
            return false;
        }
        for (const Entry& e : each) {
            const std::string p = Join("values", e.key);
            const json::Value* v = values->Find(e.key);
            if (v == nullptr) return Fail(p, "required");
            if (!Keys(*v, p, {"value", "source", "confidence", "notes"}) || !Provenance(*v, p)) return false;
            const json::Value* n = v->Find("value");
            if (n == nullptr || !n->Is(json::Type::Number) || !(n->number >= e.lo && n->number <= e.hi)) return Fail(Join(p, "value"), "out of range");
            *e.to = n->number;
        }
        if (d.spill_half_angle_deg < d.beam_half_angle_deg) return Fail("values.spill_half_angle_deg.value", "must be at least the beam's");
        for (const char* k : {"battery", "discipline_filter"}) {
            const json::Value* v = root.Find(k);
            if (v == nullptr) return Fail(k, "required");
            if (!Keys(*v, k, {"value", "source", "confidence", "notes"}) || !Provenance(*v, k) || !RequireString(*v, k, "value", text)) return false;
            if (std::string(k) == "discipline_filter") d.discipline_filter = text;
        }
        const json::Value* arr = OptionalArray(root, "", "filters");
        if (arr == nullptr || arr->items.empty()) return Fail("filters", "required, at least one");
        d.filters.clear();
        for (std::size_t i = 0; i < arr->items.size(); ++i) {
            const std::string p = Index("filters", i);
            const json::Value& f = arr->items[i];
            if (!Keys(f, p, {"id", "transmittance", "rgb", "source", "confidence", "notes"}) || !Provenance(f, p)) return false;
            TorchFilter tf;
            if (!RequireString(f, p, "id", tf.id)) return false;
            const json::Value* tr = f.Find("transmittance");
            if (tr == nullptr || !tr->Is(json::Type::Number) || !(tr->number > 0.0 && tr->number <= 1.0)) return Fail(Join(p, "transmittance"), "0 to 1");
            tf.transmittance = tr->number;
            const json::Value* rgb = f.Find("rgb");
            if (rgb == nullptr || !rgb->Is(json::Type::Array) || rgb->items.size() != 3) return Fail(Join(p, "rgb"), "three numbers 0 to 1");
            double* c[3] = {&tf.r, &tf.g, &tf.b};
            for (std::size_t k = 0; k < 3; ++k) {
                const json::Value& n = rgb->items[k];
                if (!n.Is(json::Type::Number) || !(n.number >= 0.0 && n.number <= 1.0)) return Fail(Join(p, "rgb"), "three numbers 0 to 1");
                *c[k] = n.number;
            }
            if (d.Filter(tf.id) != nullptr) return Fail(Join(p, "id"), "repeated");
            d.filters.push_back(tf);
        }
        if (d.Filter(d.discipline_filter) == nullptr) return Fail("discipline_filter.value", "not one of the filters");
        out = d;
        return true;
    }
};

}  // namespace detail

inline bool LoadTorchDef(const std::string& data_dir, const std::string& rel, TorchDef& out, std::string* error = nullptr) {
    std::string text;
    if (!detail::ReadTextFile(data_dir + "/" + rel, text)) {
        if (error != nullptr) *error = "torch: cannot read " + rel;
        return false;
    }
    json::Value root;
    std::string e;
    if (!json::Parse(text, root, &e)) {
        if (error != nullptr) *error = "torch: " + e;
        return false;
    }
    detail::TorchLoader loader;
    if (!loader.Load(root, out)) {
        if (error != nullptr) *error = "torch: " + loader.Message();
        return false;
    }
    return true;
}

}  // namespace simcore
