// Campaign fuel approximation. Reference cruise endurance from the type's loaded radius.
// The shape follows parasitic and induced drag, not a particular engine deck.
// All coefficients and tank masses are game estimates (docs/campaign/13_LOGISTICS.md).
#pragma once
#include <algorithm>
#include <cmath>
#include "simcore/air_war/data.hpp"
#include "simcore/air_war/state.hpp"

namespace simcore {
namespace airwar {

inline double BurnFactor(double ratio, double load_g, bool reheat) {
    const double q = std::clamp(ratio * ratio, 0.5, 4.0);
    const double n = std::clamp(load_g, 1.0, 9.0);
    return std::min(5.0, 0.20 + 0.59 * q + 0.21 * n * n / q) * (reheat ? 1.65 : 1.0);
}

inline double TransferKg(double& donor, double reserve, double& receiver, double capacity, double request) {
    const double kg = std::max(0.0, std::min({donor - reserve, capacity - receiver, request}));
    donor -= kg;
    receiver += kg;
    return kg;
}

struct SortieFuel {
    double capacity_kg = 0.0;
    double left_kg = 0.0;
    double cruise_kg_s = 0.0;
    double cruise_mps = 0.0;
    double offload_kg = 0.0;
    bool fast_jet = false;

    void Start(const AircraftType& a) {
        if (a.missile || a.drone || a.cruise_mps <= 0.0) return;
        cruise_mps = a.cruise_mps;
        capacity_kg = a.helicopter ? 1000.0 : a.radius_m > 1000000.0 ? 8500.0 : 3500.0;
        left_kg = capacity_kg;
        cruise_kg_s = 0.76 * capacity_kg / (a.radius_m > 0.0 ? 2.0 * a.radius_m / cruise_mps : 5400.0);
        fast_jet = !a.helicopter && a.max_mps > 340.0;
    }
    double Share() const { return capacity_kg > 0.0 ? left_kg / capacity_kg : 1.0; }
    void Burn(double dt_s, double speed_mps, double load_g, bool reheat) {
        if (dt_s <= 0.0 || capacity_kg <= 0.0) return;
        left_kg = std::max(0.0, left_kg - dt_s * cruise_kg_s * BurnFactor(speed_mps / cruise_mps, load_g, reheat));
    }
    void Leg(const Flight& fl, std::size_t i) {
        if (!capacity_kg || i + 1 >= fl.route.size()) return;
        const auto& a = fl.route[i];
        const auto& b = fl.route[i + 1];
        const double dt_s = (b.t_h - a.t_h) * 3600.0;
        if (dt_s <= 0.0) return;
        const Vec3 v = b.pos - a.pos;
        const double speed = a.leg_mps > 0.0 ? a.leg_mps : v.HorizontalLength() / dt_s;
        double turn_s = 0.0;
        if (i > 0) {
            const Vec3 u = a.pos - fl.route[i - 1].pos;
            const double angle = std::atan2(std::fabs(u.x * v.y - u.y * v.x), u.x * v.x + u.y * v.y);
            turn_s = std::min(dt_s, angle * speed / 27.7);  // equivalent time in a 3 g turn
        }
        const bool reheat = fast_jet && speed > 1.35 * cruise_mps;
        Burn(turn_s, speed, 3.0, reheat);
        Burn(dt_s - turn_s, speed, 1.0, reheat);
        Rendezvous();
    }
    void Rendezvous() {
        // A tanker rendezvous reserved by the planner. Transfer only into ullage, once per sortie.
        if (offload_kg > 0.0 && Share() <= 0.55) {
            TransferKg(offload_kg, 0.0, left_kg, capacity_kg, offload_kg);
            offload_kg = 0.0;
        }
    }
};

}  // namespace airwar
}  // namespace simcore
