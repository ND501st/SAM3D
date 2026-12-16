#include "simcore/scenery/country_surface.hpp"
#include "simcore/scenery/pass_tunnel.hpp"
#include <cstdio>
#include <fstream>
#include <iomanip>
using namespace simcore;
using namespace simcore::scenery;
int main() {
  std::string error;
  auto m = LoadMap("data", "maps/kesmark_range.json", &error);
  auto c = LoadCountryMap("data", "maps/pannonia.json", &error);
  DressingRules d;
  if (!m || !c ||
      !LoadDressingRules("data/scenery/map_dressing.json", d, &error)) {
    puts(error.c_str());
    return 1;
  }
  std::ofstream tunnels("out/tunnels.json");
  tunnels << std::fixed << std::setprecision(6) << '[';
  bool first_tunnel = true;
  for (const auto* network : {&c->Def().ground.roads, &c->Def().ground.railways}) {
    for (const auto& line : *network) {
      const auto tunnel = JavorTunnel(line, [&](double x, double y) { return m->GroundHeight(x,y); });
      if (!tunnel.valid()) continue;
      if (!first_tunnel) tunnels << ',';
      first_tunnel = false;
      tunnels << "{\"id\":\"" << line.id << "\",\"points\":[[" << tunnel.west.east_m / 1000 << ','
              << tunnel.west.north_m / 1000 << "],[" << tunnel.east.east_m / 1000 << ','
              << tunnel.east.north_m / 1000 << "]],\"length_m\":" << tunnel.Length()
              << ",\"grade\":" << (tunnel.z_east - tunnel.z_west) / tunnel.Length()
              << ",\"levels\":[" << tunnel.z_west << ',' << tunnel.z_east << "]}";
    }
  }
  tunnels << ']';
  tunnels.close();
  if (!tunnels) return 1;
  // Diagnostic flow paths are kept separate from permanent watercourses.
  std::ofstream streams("out/drainage.json");
  streams << std::fixed << std::setprecision(4) << '[';
  if (const auto &basin = c->Def().ground.interior) {
    bool first = true;
    for (const auto &branch : basin->brooks) {
      if (!first) streams << ',';
      first = false;
      streams << '[';
      for (std::size_t i = 0; i < branch.points.size(); ++i) {
        const auto &point = branch.points[i];
        if (i) streams << ',';
        streams << '[' << point.east_m / 1000 << ',' << point.north_m / 1000 << ']';
      }
      streams << ']';
    }
  }
  streams << ']';
  streams.close();
  if (!streams) {
    std::fputs("Could not write out/drainage.json", stderr);
    return 1;
  }
  auto f = CountrySurface(*m, *c, d, 125);
  auto a = CountryGardens(*m, d);
  for (auto &s : c->Def().settlements) {
    const auto &p = s.centre;
    printf("%s %.0f %.0f %.0f\n", s.id.c_str(), p.east_m, p.north_m,
           s.radius_m);
  }
  FILE *out = nullptr;
  fopen_s(&out, "out/relief.bin", "wb");
  if (!out) {
    perror("out/relief.bin");
    return 1;
  }
  for (int y = 0; y < 2560; ++y)
    for (int x = 0; x < 2640; ++x) {
      double e = -180000 + (x + 0.5) * 125, n = 140000 - (y + 0.5) * 125;
      auto g = a.GridAt(e, n);
      if (!g)
        g = &f;
      auto i = g->IndexAt(e, n);
      float v[4] = {float(m->GroundHeight(e, n)), float(g->cover[i]),
                    float(g->crop[i]), float(c->Inside(e, n))};
      if (fwrite(v, sizeof(v), 1, out) != 1) {
        perror("relief");
        fclose(out);
        return 1;
      }
    }
  return fclose(out) != 0;
}
