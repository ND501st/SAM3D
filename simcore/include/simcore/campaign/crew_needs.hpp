#pragma once

// The crew's needs (roadmap 19.2, docs/campaign/06_THE_CREW_AS_PEOPLE.md section 3), first form: how long they have been
// awake, the sleep they are owed and the hours since a meal, carried through the campaign from task to task, and what they
// do to the pace of their work: one factor on every delay and chance, as stress is. In the field they sleep in the night's
// routine window, less a night raid near the battery, and eat at the meal hours; while the battery drives they do not.
// Rules from data/gameplay/crew_needs.json (game values until research step 19.0 finds sourced figures).
//
// Hours are counted from local midnight of the war's first day, so local_h = fmod(t, 24).

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "simcore/json.hpp"
#include "simcore/scenario.hpp"

namespace simcore {
namespace campaign {

struct NeedsRules {
    double awake_free_h = 16.0;  // awake this long without slowing
    double awake_per_h = 0.04;   // slower by this a further hour awake
    double sleep_need_h = 7.0;   // a day's
    double debt_free_h = 5.5;  // an ordinary day owes about this by its evening
    double debt_per_h = 0.03;    // slower by this an hour of sleep owed
    double meal_free_h = 6.0;
    double meal_per_h = 0.02;    // slower by this a further hour without a meal
    double night_from_h = 2.0;   // the body's low hours
    double night_to_h = 6.0;
    double night_add = 0.1;
    double max_factor = 2.0;
    double sleep_from_h = 22.0;  // the field routine's night
    double sleep_to_h = 5.0;
    double sleep_quality = 0.85; // how much of an hour's sleep in the field counts
    double raid_h = 1.0;         // the sleep a night raid near the battery costs
    std::vector<double> meals_h = {7.0, 13.0, 19.0};
};

struct CrewNeeds {
    double awake_h = 2.0;
    double debt_h = 0.0;
    double since_meal_h = 1.0;
};

// Is the local hour `local` in the window from `from` to `to` (over midnight when from > to)?
inline bool InWindow(double local, double from, double to) {
    return from <= to ? (local >= from && local < to) : (local >= from || local < to);
}

// Live through [from_h, to_h] (hours from the first day's local midnight), a quarter of an hour at a time: asleep in the
// night's window unless on duty or a night alarm (`alarms_h`, the hour it came) holds them up; fed at the meal hours when
// awake. Sleep owed grows with every hour at sleep_need_h a day and is paid by the sleep, never below none.
inline void LiveThrough(CrewNeeds& n, const NeedsRules& r, double from_h, double to_h, bool on_duty,
                        const std::vector<double>& alarms_h = std::vector<double>()) {
    constexpr double kStep = 0.25;
    for (double t = from_h; t < to_h - 1e-9;) {
        const double dt = std::min(kStep, to_h - t);
        const double local = std::fmod(t, 24.0);
        bool asleep = !on_duty && InWindow(local, r.sleep_from_h, r.sleep_to_h);
        for (double a : alarms_h) asleep = asleep && !(t + 1e-9 >= a && t < a + r.raid_h - 1e-9);
        n.debt_h += dt * r.sleep_need_h / 24.0;
        n.since_meal_h += dt;
        if (asleep) {
            n.debt_h -= dt * r.sleep_quality;
            n.awake_h = 0.0;
        } else {
            n.awake_h += dt;
            for (double m : r.meals_h) {
                if (local <= m + 1e-9 && m < local + dt - 1e-9) n.since_meal_h = local + dt - m;
            }
        }
        n.debt_h = std::max(0.0, std::min(n.debt_h, 48.0));
        t += dt;
    }
}

// What their needs multiply their delays and chances by at the local hour `local`: 1 rested and fed.
inline double NeedsFactor(const CrewNeeds& n, const NeedsRules& r, double local) {
    double f = 1.0;
    f += std::max(0.0, n.awake_h - r.awake_free_h) * r.awake_per_h;
    f += std::max(0.0, n.debt_h - r.debt_free_h) * r.debt_per_h;
    f += std::max(0.0, n.since_meal_h - r.meal_free_h) * r.meal_per_h;
    if (InWindow(std::fmod(local, 24.0), r.night_from_h, r.night_to_h)) f += r.night_add;
    return std::max(1.0, std::min(f, r.max_factor));
}

// What a commander would say of them, when it is worth saying ("" when not).
inline std::string NeedsWords(const CrewNeeds& n, const NeedsRules& r) {
    std::string s;
    const auto add = [&s](const std::string& w) { s += (s.empty() ? "" : ", ") + w; };
    if (n.awake_h > r.awake_free_h + 2.0) add("awake " + std::to_string(static_cast<int>(n.awake_h + 0.5)) + " h");
    if (n.debt_h > r.debt_free_h + 2.0) add(std::to_string(static_cast<int>(n.debt_h + 0.5)) + " h of sleep owed");
    if (n.since_meal_h > r.meal_free_h + 2.0) add("no meal for " + std::to_string(static_cast<int>(n.since_meal_h + 0.5)) + " h");
    return s;
}

inline bool LoadNeedsRules(const std::string& data_dir, const std::string& rel, NeedsRules& out, std::string* error = nullptr) {
    const auto fail = [&](const std::string& w) {
        if (error != nullptr) *error = rel + ": " + w;
        return false;
    };
    std::string text, e;
    if (!simcore::detail::ReadTextFile(data_dir + "/" + rel, text)) return fail("cannot read it");
    json::Value root;
    if (!json::Parse(text, root, &e)) return fail(e);
    out = NeedsRules();
    struct Field {
        const char* key;
        double* v;
        double lo, hi;
    };
    const Field fields[] = {{"awake_free_h", &out.awake_free_h, 0.0, 48.0},  {"awake_per_h", &out.awake_per_h, 0.0, 1.0},
                            {"sleep_need_h", &out.sleep_need_h, 0.0, 12.0},  {"debt_free_h", &out.debt_free_h, 0.0, 48.0},
                            {"debt_per_h", &out.debt_per_h, 0.0, 1.0},       {"meal_free_h", &out.meal_free_h, 0.0, 48.0},
                            {"meal_per_h", &out.meal_per_h, 0.0, 1.0},       {"night_from_h", &out.night_from_h, 0.0, 24.0},
                            {"night_to_h", &out.night_to_h, 0.0, 24.0},      {"night_add", &out.night_add, 0.0, 1.0},
                            {"max_factor", &out.max_factor, 1.0, 10.0},      {"sleep_from_h", &out.sleep_from_h, 0.0, 24.0},
                            {"sleep_to_h", &out.sleep_to_h, 0.0, 24.0},      {"sleep_quality", &out.sleep_quality, 0.0, 1.0},
                            {"raid_h", &out.raid_h, 0.0, 8.0}};
    for (const Field& f : fields) {
        const json::Value* v = root.Find(f.key);
        if (v == nullptr || !v->Is(json::Type::Number) || v->number < f.lo || v->number > f.hi) {
            return fail(std::string(f.key) + ": a number from " + std::to_string(f.lo) + " to " + std::to_string(f.hi));
        }
        *f.v = v->number;
    }
    const json::Value* meals = root.Find("meals_h");
    if (meals == nullptr || !meals->Is(json::Type::Array)) return fail("meals_h: a list of local hours");
    out.meals_h.clear();
    for (const json::Value& m : meals->items) {
        if (!m.Is(json::Type::Number) || m.number < 0.0 || m.number >= 24.0) return fail("meals_h: local hours, 0 to 24");
        out.meals_h.push_back(m.number);
    }
    return true;
}

}  // namespace campaign
}  // namespace simcore
