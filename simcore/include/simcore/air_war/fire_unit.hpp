// Equipment within a campaign air-defence site. All mounts draw from the site's single
// ready-round total. Attribution within a salvo is a deterministic game convention.
#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "simcore/command/oob.hpp"

namespace simcore {
namespace airwar {

struct FireEquipment {
    std::string id;       // stable across redeployment and rearming
    std::string model;    // the order of battle's equipment type
    std::string role;
    int capacity = 0;
    int loaded = 0;
    int fired = 0;
    bool disabled = false;
};

struct FireUnit {
    std::vector<FireEquipment> parts;
    std::size_t cursor = 0;
    std::vector<std::size_t> salvo;

    void Muster(const command::OobUnit& unit, const std::string& site, const std::string& system, int rounds) {
        parts.clear();
        cursor = 0;
        salvo.clear();
        const auto add = [&](const std::string& model, const std::string& role) {
            const int count = unit.EquipmentCount(model);
            for (int i = 1; i <= count; ++i) {
                FireEquipment part;
                part.id = site + "/" + model + "/" + std::to_string(i);
                part.model = model;
                part.role = role;
                if ((role == "launcher" || role == "telar") && rounds > 0)
                    part.loaded = part.capacity = rounds / count + (i <= rounds % count ? 1 : 0);
                parts.push_back(std::move(part));
            }
        };
        if (unit.EquipmentCount("p14") > 0) {
            add("p14", "search");
            add("p18", "search");
            add("prv11", "height");
            add("diesel_generator", "power");
            add("ural_truck", "support");
        } else if (system == "s75m2" || system == "s75" || system == "s125m1" || system == "s125") {
            const bool high = system == "s75m2" || system == "s75";
            const std::string family = high ? "s75" : "s125";
            add(high ? "p18" : "p15", "search");
            add(family + "_radar", "guidance");
            add(family + "_launcher", "launcher");
            add(family + "_transloader", "reload");
            add("diesel_generator", "power");
        } else if (system == "kub") {
            add("kub_radar", "guidance");
            add("kub_launcher", "launcher");
            add("kub_transloader", "reload");
        } else if (system == "osa") {
            add("pu12m", "command");
            add("osa_9a33", "telar");
            add("tzm_9t217", "reload");
        } else if (system == "strela1") add("strela1_9p31", "launcher");
        else if (system == "zsu234") add("zsu_23_4", "gun");
        else if (system == "s60" || system == "ks30") {
            add(system == "s60" ? "son9_radar" : "son30_radar", "guidance");
            add(system + "_gun", "gun");
        }
    }
    // For targets without a vehicle manifest, retain the actual number of aim
    // points from the theatre profile. These are sections, never invented vehicles.
    void Sections(const std::string& site, const std::string& kind, int points) {
        if (!parts.empty()) return;
        for (int i = 1; i <= std::max(1, points); ++i) {
            FireEquipment part;
            part.id = site + "/section/" + std::to_string(i);
            part.model = kind;
            part.role = "section";
            parts.push_back(std::move(part));
        }
    }
    bool Segmented() const { return !parts.empty() && parts.front().role == "section"; }
    bool RadarCompany() const { return !parts.empty() && parts.front().model == "p14"; }
    int Working() const {
        int n = 0;
        for (const auto& part : parts) if (!part.disabled) ++n;
        return n;
    }
    bool Operational() const {
        if (parts.empty() || Segmented()) return true;
        for (const auto* role : {"power", "guidance", "launcher", "telar", "gun", "search"}) {
            if (std::string_view(role) == "search" && !RadarCompany()) continue;
            bool present = false, ready = false;
            for (const auto& p : parts) if (p.role == role) {
                present = true;
                if (!p.disabled) { ready = true; break; }
            }
            if (present && !ready) return false;
        }
        return true;
    }
    // A hit disables one surviving item. Power and search each have redundant sets.
    double Disable(int index) {
        for (auto& part : parts) if (!part.disabled && index-- == 0) {
            part.disabled = true;
            break;
        }
        if (!Operational() || parts.empty()) return 0.0;
        return static_cast<double>(Working()) / static_cast<double>(parts.size());
    }
    // Ground combat and played missions sometimes supply only aggregate damage.
    // Resolve those transitions deterministically, without consuming combat draws.
    void SyncSections(double function) {
        if (!Segmented()) return;
        const auto count = static_cast<int>(parts.size());
        const int wanted = std::clamp(static_cast<int>(function * count + 0.999999), 0, count);
        int n = Working();
        for (auto& part : parts) {
            if (n == wanted) break;
            if (part.disabled && n < wanted) { part.disabled = false; ++n; }
            else if (!part.disabled && n > wanted) { part.disabled = true; --n; }
        }
    }
    int Loaded() const {
        int n = 0;
        for (const auto& part : parts) n += part.loaded;
        return n;
    }
    // Resupply and administrative losses are adjustments, not launches.
    void Reconcile(int rounds) {
        if (rounds < 0 || parts.empty() || Segmented()) return;
        int delta = rounds - Loaded();
        // Deliver to working mounts first. Rounds still on damaged vehicles stay there until repair.
        for (bool disabled : {false, true}) {
            for (auto& part : parts) {
                if (!delta) return;
                if (part.disabled != disabled) continue;
                const int moved = std::clamp(delta, -part.loaded, part.capacity - part.loaded);
                part.loaded += moved;
                delta -= moved;
            }
        }
    }
    void RadarHit() {
        for (auto& part : parts) {
            if (!part.disabled && (part.role == "guidance" || part.role == "telar")) {
                part.disabled = true;
                return;
            }
        }
    }
    void Restore(double function) {
        if (Segmented()) { SyncSections(function); return; }
        if (!parts.empty()) {
            // Bring back a working power/search pair first, then the remaining vehicles.
            const int wanted = static_cast<int>(function * static_cast<double>(parts.size()) + 1e-8);
            for (const auto* role : {"power", "guidance", "launcher", "telar", "gun", "search"}) {
                if (std::none_of(parts.begin(), parts.end(), [&](const auto& p) { return p.role == role && !p.disabled; }))
                    for (auto& p : parts) if (p.role == role) { p.disabled = false; break; }
            }
            for (auto& p : parts) if (p.disabled && Working() < wanted) p.disabled = false;
            return;
        }
    }
    // Round-robin allocation, starting with the next mount. No extra random draws.
    int Fire(int requested, int& rounds) {
        salvo.clear();
        if (rounds <= 0 || requested <= 0) return 0;
        const int count = std::min(requested, rounds);
        if (!Operational()) return 0;
        if (parts.empty() || Segmented()) { rounds -= count; return count; }
        Reconcile(rounds);
        for (const auto& part : parts) if (part.role == "guidance" && part.disabled) return 0;
        for (int j = 0; j < count; ++j) {
            bool fired = false;
            for (std::size_t i = 0; i < parts.size(); ++i) {
                const auto k = cursor;
                cursor = (cursor + 1) % parts.size();
                auto& part = parts[k];
                if (part.disabled || !part.loaded) continue;
                --part.loaded;
                ++part.fired;
                --rounds;
                salvo.push_back(k);
                fired = true;
                break;
            }
            if (!fired) break;
        }
        return static_cast<int>(salvo.size());
    }
    int Available(int rounds) const {
        if (!Operational()) return 0;
        if (rounds <= 0 || parts.empty() || Segmented()) return rounds;
        bool has_mount = false;
        int loaded = 0;
        for (const auto& p : parts) {
            if (p.role == "guidance" && p.disabled) return 0;
            if (p.capacity > 0) {
                has_mount = true;
                if (!p.disabled) loaded += p.loaded;
            }
        }
        return has_mount ? std::min(rounds, loaded) : rounds;
    }
    bool Ready(int rounds) const { return Available(rounds) != 0; }
};

}  // namespace airwar
}  // namespace simcore
