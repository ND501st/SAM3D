// Continuous presentation weights for the ground material, in the cover grid's frame.
// RGBA = woodland, wet margin, developed ground, elevation (0..3000 m).
#pragma once

#include "simcore/scenery/ground_layers.hpp"
#include "simcore/country_map.hpp"

namespace simcore {
namespace scenery {

inline GroundMask LandscapeMask(const CoverGrid& g, const MapLayout& layout, const MapGrid& grid,
                                const MapGrid& outer, const CountryDef* country, const MapDef& def) {
    GroundMask m;
    const bool regional = g.id == "far";
    const int scale = regional ? 3 : 2;
    m.id = "landscape_" + g.id;
    m.cols = g.cols * scale;
    m.rows = g.rows * scale;
    m.cell_m = g.cell_m / scale;
    m.west_m = g.west_m;
    m.south_m = g.south_m;
    m.texels.resize(static_cast<std::size_t>(m.rows) * m.cols * 4);
    const double step = m.cell_m;
    const auto index = [&](int x, int y) { return 4 * (static_cast<std::size_t>(y) * m.cols + x); };
    for (int y = 0; y < m.rows; ++y) {
        const double n = m.south_m + (y + 0.5) * step;
        for (int x = 0; x < m.cols; ++x) {
            const double e = m.west_m + (x + 0.5) * step;
            const auto& mesh = grid.Covers(e, n) ? grid : outer;
            const double h = mesh.Covers(e, n) ? mesh.SampleTri(e, n) : 0.0;
            m.texels[index(x, y) + 3] = static_cast<std::uint8_t>(std::clamp(h * 0.085 + 0.5, 0.0, 255.0));
        }
    }
    // Union of soft capsules. Evaluate the nearest point on each segment so
    // the bank stays continuous even when its two control points are km apart.
    const auto stroke = [&](int channel, double e, double n, double de, double dn, double radius, double fade) {
        const double reach = radius + fade;
        const int x0 = std::max(0, static_cast<int>(std::floor((e + std::min(0.0, de) - reach - m.west_m) / step)));
        const int y0 = std::max(0, static_cast<int>(std::floor((n + std::min(0.0, dn) - reach - m.south_m) / step)));
        const int x1 = std::min(m.cols - 1, static_cast<int>(std::floor((e + std::max(0.0, de) + reach - m.west_m) / step)));
        const int y1 = std::min(m.rows - 1, static_cast<int>(std::floor((n + std::max(0.0, dn) + reach - m.south_m) / step)));
        const double inv = 1.0 / std::max(0.001, de * de + dn * dn);
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const double u = m.west_m + (x + 0.5) * step - e, v = m.south_m + (y + 0.5) * step - n;
                const double t = std::clamp((u * de + v * dn) * inv, 0.0, 1.0);
                const double a = u - de * t, b = v - dn * t;
                const double w = std::clamp((reach - std::sqrt(a * a + b * b)) / fade, 0.0, 1.0);
                auto& value = m.texels[index(x, y) + channel];
                value = std::max(value, static_cast<std::uint8_t>(w * 255.0 + 0.5));
            }
        }
    };
    for (const auto& b : layout.boxes) {
        const bool wood = b.part == MapPart::Canopy || b.part == MapPart::TreeRow;
        if (!wood && b.part != MapPart::House && b.part != MapPart::Flats &&
            b.part != MapPart::Farm && b.part != MapPart::Industrial && b.part != MapPart::Station) continue;
        const double length = std::abs(b.length_m - b.width_m);
        const double turn = b.heading_rad + (b.width_m > b.length_m ? kPi * 0.5 : 0.0);
        const double de = length * std::sin(turn), dn = length * std::cos(turn);
        const double width = std::min(b.length_m, b.width_m);
        const double fade = wood ? std::max(1.15 * step, 0.32 * width) : std::max(1.35 * step, 77.0);
        stroke(wood ? 0 : 2, b.east_m - de * 0.5, b.north_m - dn * 0.5, de, dn,
               wood ? 0.38 * width : 0.55 * width + 12.0, fade);
    }
    for (const auto& s : layout.strips) {
        if (s.surface != MapSurface::Water) continue;
        for (std::size_t i = 1; i < s.points.size(); ++i) {
            const auto& a = s.points[i - 1];
            const auto& b = s.points[i];
            stroke(1, a.x, a.y, b.x - a.x, b.y - a.y, 0.5 * s.width_m, std::max(42.0, 1.8 * step));
        }
    }
    if (country) {
        const MapFrameLink link(def.origin, country->ground.origin);
        const auto bank = [&](const std::vector<MapPoint>& p, double half, bool lake) {
            if (p.size() < 2) return;
            auto a = link.FrameToMap(p[0].east_m, p[0].north_m);
            for (std::size_t i = 1; i < p.size() + (lake ? 1 : 0); ++i) {
                const auto& q = p[i % p.size()];
                const auto b = link.FrameToMap(q.east_m, q.north_m);
                stroke(1, a.east_m, a.north_m, b.east_m - a.east_m, b.north_m - a.north_m, half, std::max(80.0, 2.1 * step));
                a = b;
            }
        };
        if (regional) {
            for (const auto& river : country->ground.rivers) bank(river.points, std::max(30.0, river.width_m * 0.5), false);
        }
        for (const auto& lake : country->ground.lakes) bank(lake.points, 12.0, true);
    }
    return m;
}

}  // namespace scenery
}  // namespace simcore
