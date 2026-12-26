// Fixed campaign units. The carried round of one family cannot fill a different launcher.
#pragma once
#include <array>
#include <string>
#include <map>
#include <string_view>
#include <vector>

namespace simcore {
namespace airwar {

enum Goods { DieselL, JetKg, Rounds, Rations, Parts, Stores, People, Vehicles, AirLoads,
             Osa, Kub, Strela, S75, S125, Manpads, GoodsCount };
inline constexpr const char* GoodsNames[] = {"diesel_l", "jet_kg", "rounds", "rations", "parts", "stores", "people", "vehicles",
                                             "air_loads", "osa", "kub", "strela1", "s75m2", "s125m1", "manpads"};
inline int GoodsIndex(const std::string& id) {
    for (int i = 0; i < GoodsCount; ++i) if (id == GoodsNames[i]) return i;
    return -1;
}
using Freight = std::array<int, GoodsCount>;

// Sealed air defence stores are separate from the factories' fungible Parts.
// The opening issue is in absolute items and has no production rate.
using BatteryStock = std::map<std::string,int>;
inline bool BatteryModule(std::string_view id) {
    for (auto model:{"p14","p18","p15","prv11","p19","p40","s75_radar","s125_radar",
                     "kub_radar","osa_9a33","zsu_23_4","son9_radar","son30_radar","pu12","pu12m"})
        if (id==model) return true;
    return false;
}
inline bool BatteryItem(const std::string& key) {
    return key=="lots" || key=="unit_p18" || key=="unit_diesel_generator" ||
           key=="unit_ural_truck" || BatteryModule(key);
}

struct StoreDef {
    std::string object;
    Freight capacity{};
    Freight daily{};
    int initial_pct = 70;
    int stands = 0;
    int shelters = 0;
    std::string regiment;
    std::string command;
    int establish_h = 0;
    int muster_h = 0;
    BatteryStock battery_stock;
};

}  // namespace airwar
}  // namespace simcore
