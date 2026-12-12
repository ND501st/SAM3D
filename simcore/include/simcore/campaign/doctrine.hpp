// simcore/campaign/doctrine.hpp — our doctrine against each enemy (roadmap 21.3, first form;
// docs/campaign/08_COMMAND_DOCTRINE_AND_REACH.md section 2).
//
// A doctrine profile is data (data/campaign/doctrine.json), one per adversary: what the regiment and the battery
// commander do differently against it. Its items so far: the search on the march, in the march order's turns, or in
// them only under a raid warning, the launchers' equipment off otherwise (against an enemy whose ELINT finds a radar on
// the road); and the road discipline's columns by night, the battery commander's plan holding a march for the dark when
// the ready-by leaves the time (battery_plan.hpp). The other items of section 2 (readiness by hour, emission, moves,
// deception, what to cover first, ambushes, rest windows, radio discipline) come with their readers; the profile
// changing with the regiment's picture at its officers' pace is left.
#pragma once

#include <string>
#include <vector>

#include "simcore/battery.hpp"
#include "simcore/console_data.hpp"
#include "simcore/json.hpp"

namespace simcore {
namespace campaign {

struct DoctrineProfile {
    std::string adversary;  // the air war's faction id (rebels, neutral, warsaw_pact, nato)
    Battery::MarchSearch march_search = Battery::MarchSearch::Turns;
    bool night_marches = false;  // columns by night: a march held for the dark when the ready-by leaves the time
    std::string reason;     // why, in a line (the debrief and the order's reasons)
};

struct Doctrine {
    std::vector<DoctrineProfile> profiles;
    const DoctrineProfile* Find(const std::string& adversary) const {
        for (const DoctrineProfile& p : profiles) {
            if (p.adversary == adversary) return &p;
        }
        return nullptr;
    }
};

namespace detail {

class DoctrineLoader : public simcore::detail::ConsoleLoader {
public:
    bool Load(const json::Value& root, Doctrine& out) {
        if (!Keys(root, "", {"doctrine_id", "status", "notes", "source", "confidence", "profiles"}) || !Provenance(root, "")) return false;
        const json::Value* ps = root.Find("profiles");
        if (ps == nullptr || !ps->Is(json::Type::Object)) return Fail("profiles", "required, an object by adversary");
        for (std::size_t i = 0; i < ps->keys.size(); ++i) {
            const std::string p = Join("profiles", ps->keys[i]);
            const json::Value& v = ps->items[i];
            if (!v.Is(json::Type::Object)) return Fail(p, "an object");
            if (!Keys(v, p, {"march_search", "marches", "reason", "source", "confidence", "notes"}) || !Provenance(v, p)) return false;
            DoctrineProfile d;
            d.adversary = ps->keys[i];
            std::string search;
            if (!RequireString(v, p, "march_search", search) || !OptionalString(v, p, "reason", d.reason)) return false;
            if (search == "turns") {
                d.march_search = Battery::MarchSearch::Turns;
            } else if (search == "warned") {
                d.march_search = Battery::MarchSearch::Warned;
            } else {
                return Fail(Join(p, "march_search"), "turns or warned");
            }
            std::string marches = "any";
            if (!OptionalString(v, p, "marches", marches)) return false;
            if (marches != "any" && marches != "night") return Fail(Join(p, "marches"), "any or night");
            d.night_marches = marches == "night";
            out.profiles.push_back(d);
        }
        return true;
    }
};

}  // namespace detail

inline bool LoadDoctrine(const std::string& data_dir, const std::string& rel, Doctrine& out, std::string* error = nullptr) {
    std::string text;
    if (!simcore::detail::ReadTextFile(data_dir + "/" + rel, text)) {
        if (error != nullptr) *error = "doctrine: cannot read " + rel;
        return false;
    }
    json::Value root;
    std::string e;
    if (!json::Parse(text, root, &e)) {
        if (error != nullptr) *error = "doctrine: " + e;
        return false;
    }
    detail::DoctrineLoader loader;
    if (!loader.Load(root, out)) {
        if (error != nullptr) *error = "doctrine: " + loader.Message();
        return false;
    }
    return true;
}

}  // namespace campaign
}  // namespace simcore
