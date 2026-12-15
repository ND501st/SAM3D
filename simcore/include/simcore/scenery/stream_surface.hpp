// Visual stage for seasonal channels. Permanent rivers already have surveyed
// profiles. Small brooks follow a drainage path sampled before local detail.
#pragma once
#include "simcore/terrain_map.hpp"

namespace simcore {
namespace scenery {

inline MapStrip StreamSurface(const MapStrip& raw) {
    MapStrip strip = raw;
    if (strip.surface != MapSurface::Water || strip.id.rfind("brook_", 0) != 0 || strip.points.empty()) return strip;
    // Back water up behind small riffles by at most 25 cm. Where local
    // detail rises above that level the bed hides this intermittent stream.
    double ceiling = strip.points.front().z + 0.25;
    for (auto& p : strip.points) {
        ceiling = std::min(ceiling, p.z + 0.25);
        p.z = std::min(p.z, ceiling);
    }
    for (std::size_t i = strip.points.size() - 1; i > 0; --i) {
        strip.points[i - 1].z = std::max(strip.points[i - 1].z, strip.points[i].z);
    }
    return strip;
}

}  // namespace scenery
}  // namespace simcore
