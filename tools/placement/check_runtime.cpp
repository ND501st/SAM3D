// Exercise the same cache reader as ASimMapActor against the current live layout.
#include "simcore/scenery/pannonia_placement.hpp"
#include "simcore/scenery/pass_tunnel.hpp"
#include "simcore/scenery/river_port.hpp"
#include "simcore/scenery/town_trees.hpp"
#include "simcore/country_map.hpp"
#include <iostream>
#include <set>

int main(int argc, char** argv) {
    using namespace simcore;
    using namespace simcore::scenery;
    if (argc < 2) return 1;
    for (int a = 1; a < argc; ++a) {
        const std::string district(argv[a]);
        std::string error;
        const auto base = district.size() > 4 && district.compare(district.size()-4,4,"-wet")==0
                              ? district.substr(0, district.size()-4) : district;
        auto map = LoadMap("data", "maps/"+base+".json", &error);
        if (!map) { std::cerr << error << '\n'; return 1; }
        if (district == "kesmark_range") {
            const auto country = LoadCountryMap("data", "maps/pannonia.json", &error);
            if (!country) { std::cerr << error << '\n'; return 5; }
            const auto ground = [&](double e, double n) { return map->GroundHeight(e,n); };
            const auto& region = country->Def().ground;
            for (const auto* lines : {&region.roads, &region.railways}) {
                int bores = 0;
                for (const auto& line : *lines) {
                    const auto bore = JavorTunnel(line, ground);
                    if (!bore.valid()) continue;
                    ++bores;
                    if (bore.Length() < 3500 || bore.Length() > 4500 ||
                        std::abs(bore.z_east - bore.z_west) / bore.Length() > 0.002 ||
                        JavorTunnel(line, [](double,double) { return 100.0; }).valid()) return 6;
                    for (int i = 0; i <= 100; ++i) {
                        const double t = i/100.0;
                        const double e = bore.west.east_m + t*(bore.east.east_m - bore.west.east_m);
                        const double n = bore.west.north_m + t*(bore.east.north_m - bore.west.north_m);
                        const double cover = ground(e,n) - bore.Level(e);
                        if (i == 0 || i == 100) {
                            if (std::abs(cover) > 0.03) return 7;
                        } else if (cover < 0 || (i >= 10 && i <= 90 && cover < 12)) return 8;
                    }
                    std::cout << line.id << " verified portal levels, cover and grade" << std::endl;
                }
                if (bores != 1) return 9;
            }
        }
        PlacementSet result;
        if (!LoadPlacements("build/placement/"+district+"/assignments.txt", *map, result)) {
            std::cerr << "Rejected " << district << '\n';
            return 2;
        }
        const auto drives = ServiceDrives(*map,&result);
        const auto trees = TownTrees(*map,&result,drives);
        const auto guards=result.models.find("P199");
        if (guards!=result.models.end()) {
            for (const auto& p:guards->second) {
                if (p.role!="sapling") continue;
                int matches=0;
                for (const auto& t:trees)
                    if (std::abs(t.east_m-p.e)<.005 && std::abs(t.north_m-p.n)<.005) ++matches;
                if (matches!=1) return 17;
            }
        }
        std::set<std::string> modes;
        for (const auto& q : result.quays) {
            if (!q.Valid(*map)) return 10;
            auto stale = q;
            stale.stage += 1.;
            if (stale.Valid(*map)) return 11;
            const auto toe = q.Point(0,84);
            const auto terminal = RiverTerminal(q,map->GroundHeight(toe.east_m,toe.north_m)+.13);
            for (const auto* mesh : {&terminal.structure,&terminal.fittings,&terminal.collision}) {
                if (mesh->Empty() || mesh->indices.size()%3) return 12;
                for (const auto v : mesh->indices) if (v>=mesh->positions.size()) return 13;
                for (const auto& p : mesh->positions)
                    if (!std::isfinite(p.x+p.y+p.z)) return 14;
            }
            for (const auto& t : trees) if (q.Contains(t.east_m,t.north_m)) return 15;
            modes.insert(q.mode);
        }
        std::cout << district << ": " << result.quays.size() << " quays, " << modes.size()
                  << " cargo types, " << drives.size() << " service drives, "
                  << trees.size() << " new trees" << std::endl;
        if (district=="kesmark_range" && (modes.size()!=3 || drives.empty() || trees.empty())) return 16;
        std::size_t models = 0;
        std::set<const RoadSkin*> roads;
        std::set<LocationKey> hosts;
        for (const auto& x : result.models) {
            models += x.second.size();
            for (const auto& item : x.second) {
                if (item.role == "skin") hosts.insert(item.host);
                const auto pivot = item.Pivot();
                if (!std::isfinite(pivot.east_m + pivot.north_m)) return 3;
            }
        }
        // A terrain change can shift or renumber tracks without moving any
        // buildings. Count distinct plan entries matched at both endpoints.
        for (const auto& strip : map->Layout().strips) {
            if (const auto* road = result.Road(strip)) roads.insert(road);
        }
        std::cout << district << ": " << models << " models, " << result.patches.size()
                  << " patches, " << hosts.size() << " hosts, " << roads.size() << "/" << result.roads.size()
                  << " roads, " << result.skipped << " skipped" << std::endl;
        if (result.skipped || !models || roads.size() != result.roads.size()) return 4;
    }
    return 0;
}
