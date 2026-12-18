// Fixed campaign units. The carried round of one family cannot fill a different launcher.
#pragma once
#include <array>
#include <string>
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
};

}  // namespace airwar
}  // namespace simcore
