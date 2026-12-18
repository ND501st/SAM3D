// Equipment within a campaign air-defence site. All mounts draw from the site's single
// ready-round total. Attribution within a salvo is a deterministic game convention.
#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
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
    bool RadarCompany() const { return !parts.empty() && parts.front().model == "p14"; }
    int Working() const {
        int n = 0;
        for (const auto& part : parts) if (!part.disabled) ++n;
        return n;
    }
    // A hit disables one surviving item. Power and search each have redundant sets.
    double Disable(int index) {
        for (auto& part : parts) if (!part.disabled && index-- == 0) {
            part.disabled = true;
            break;
        }
        int power = 0, search = 0;
        for (const auto& part : parts) if (!part.disabled) {
            if (part.role == "power") ++power;
            if (part.role == "search") ++search;
        }
        if (!power || !search) return 0.0;
        return static_cast<double>(Working()) / static_cast<double>(parts.size());
    }
    int Loaded() const {
        int n = 0;
        for (const auto& part : parts) n += part.loaded;
        return n;
    }
    // Resupply and administrative losses are adjustments, not launches.
    void Reconcile(int rounds) {
        if (rounds < 0 || parts.empty()) return;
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
        if (RadarCompany()) {
            // Bring back a working power/search pair first, then the remaining vehicles.
            const int wanted = static_cast<int>(function * static_cast<double>(parts.size()) + 1e-8);
            for (const auto* role : {"power", "search"}) {
                if (std::none_of(parts.begin(), parts.end(), [&](const auto& p) { return p.role == role && !p.disabled; }))
                    for (auto& p : parts) if (p.role == role) { p.disabled = false; break; }
            }
            for (auto& p : parts) if (p.disabled && Working() < wanted) p.disabled = false;
            return;
        }
        // A repaired fire channel comes back with the site's existing repair progression.
        int channels = 0, down = 0;
        for (const auto& p : parts) {
            if (p.role == "guidance" || p.role == "telar") ++channels;
            if (p.disabled) ++down;
        }
        for (auto& part : parts) {
            if (part.disabled && (channels - down < static_cast<int>(function * channels) || channels == 1)) {
                part.disabled = false;
                --down;
            }
        }
    }
    // Round-robin allocation, starting with the next mount. No extra random draws.
    int Fire(int requested, int& rounds) {
        salvo.clear();
        if (rounds <= 0 || requested <= 0) return 0;
        const int count = std::min(requested, rounds);
        if (parts.empty()) { rounds -= count; return count; }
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
        if (rounds <= 0 || parts.empty()) return rounds;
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
