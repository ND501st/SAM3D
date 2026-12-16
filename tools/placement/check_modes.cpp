// Exercise the actual mission catalogue against a prepared player data directory.
#include "simcore/missions.hpp"
#include <iostream>
#include <set>
#include <string>

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    simcore::MissionCatalog menu;
    std::string error;
    if (!simcore::LoadMissionCatalog(argv[1], menu, &error)) {
        std::cerr << error << '\n';
        return 1;
    }
    unsigned total = 0;
    for (const auto& group : menu.groups) {
        unsigned n = 0;
        for (const auto& entry : group.missions)
            if (entry.level == "/Game/Maps/KesmarkRange") ++n;
        total += n;
        std::cout << group.id << ": " << n << "/" << group.missions.size() << std::endl;
        if ((group.id == "drills" || group.id == "tutorial" || group.id == "missions" ||
             group.id == "air_war") && n != group.missions.size()) return 3;
    }
    const auto* capital = menu.Find("dynamic_campaign_test");
    if (!capital || capital->level != "/Game/Maps/KesmarkRange") return 4;
    std::set<std::string> districts;
    for (int i = 2; i < argc; ++i) {
        simcore::ScenarioDef scene;
        simcore::ConsoleData console;
        if (!simcore::LoadScenarioFile(std::string(argv[1]) + "/" + argv[i], argv[1], scene, console, &error)
            || !scene.map) {
            std::cerr << argv[i] << " missing terrain " << error << '\n';
            return 5;
        }
        districts.insert(scene.map_file);
        std::cout << argv[i] << " -> " << scene.map_file << std::endl;
    }
    if (argc > 2 && districts.size() != 4) return 6;
    std::cout << total << " Pannonia entries including capital test\n";
}
