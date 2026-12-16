// Standalone audit of the render inputs. Run at the repo root with the
// current placement files. Count each district separately as they overlap.
#include "simcore/scenery/country_surface.hpp"
#include "simcore/scenery/town_trees.hpp"
#include "simcore/scenery/vegetation.hpp"
#include <array>
#include <iostream>
#include <set>

using namespace simcore;
using namespace simcore::scenery;

int main(int argc, char** argv) {
    if (argc < 2) return 1;
    DressingRules rules;
    std::string error;
    if (!LoadDressingRules("data/scenery/map_dressing.json", rules, &error)) {
        std::cerr<<error<<'\n';
        return 2;
    }
    std::cout<<"district,woody_plants,saplings,shrubs,street_and_garden,parcel_exclusions,district_woods";
    constexpr auto kinds=static_cast<std::size_t>(TreeKind::Count);
    for (std::size_t i=0;i<kinds;++i) std::cout<<','<<TreeKindName(static_cast<TreeKind>(i));
    std::cout<<std::endl;
    for (int index=1;index<argc;++index) {
        const std::string id=argv[index];
        const auto map=LoadMap("data","maps/"+id+".json",&error);
        if (!map) {
            std::cerr<<error<<'\n';
            return 3;
        }
        PlacementSet plan;
        if (!LoadPlacements("build/placement/"+id+"/assignments.txt",*map,plan) || plan.skipped) return 4;
        auto trees=PlaceTrees(*map,rules);
        CountryGardens(*map,rules,&trees);
        const auto drives=ServiceDrives(*map,&plan);
        const auto street=TownTrees(*map,&plan,drives);
        mapgeo::SegmentIndex paving(48.);
        ReserveDevelopedGround(paving,&plan,drives,true);
        std::array<std::size_t,kinds> byKind{};
        std::size_t young=0,shrubs=0,excluded=0,total=0;
        const auto count=[&](const TreeInstance& t) {
            if (t.kind>=kinds || !(t.height_m>0. && t.crown_m>0.) ||
                !std::isfinite(t.east_m+t.north_m+t.base_m+t.height_m+t.crown_m)) return false;
            if (IsShrub(static_cast<TreeKind>(t.kind))) ++shrubs;
            else if (t.interior==0?t.height_m<=5.8:t.crown_m<t.height_m*rules.crown_ratio*1.2) ++young;
            ++byKind[t.kind];
            ++total;
            return true;
        };
        std::size_t district=0;
        for (const auto* layer:{&trees.trees,&trees.district_woods}) {
            for (const auto& t:*layer) {
                if (paving.Near(t.east_m,t.north_m,1.8)) ++excluded;
                else if (!count(t)) return 5;
                else if (layer==&trees.district_woods) ++district;
            }
        }
        for (const auto& t:street) if (!count(t)) return 6;
        if (total+excluded!=trees.trees.size()+trees.district_woods.size()+street.size() || !young || !shrubs || !excluded) return 7;
        std::cout<<id<<','<<total<<','<<young<<','<<shrubs<<','<<street.size()<<','<<excluded<<','<<district;
        for (auto n:byKind) std::cout<<','<<n;
        std::cout<<std::endl;
    }
    return 0;
}
