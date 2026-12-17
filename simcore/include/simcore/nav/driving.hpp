#pragma once
#include <algorithm>
#include <cmath>

namespace simcore {
namespace nav {

// Road vehicle in local east/north metres. Compass headings and steering increase clockwise.
// The caller owns the clock. Never integrate keyboard samples in a renderer's campaign view.
struct Pedals {
    double throttle = 0.0;
    double steering = 0.0;
    bool brake = false;
};
struct DriveLimits {
    double forward_mps = 19.4;
    double accel = 2.0;
    double brake = 5.0;
    double turn_deg_s = 20.0;
    double wheelbase_m = 4.1;
    double rear_offset_m = 1.7;
};
struct RoadDriver {
    double speed_mps = 0.0;
    double steer_rad = 0.0;
    double shift_s = 0.0;

    void Advance(double& east, double& north, double& heading_deg, double dt,
                 const Pedals& input, const DriveLimits& limits) {
        if (!(dt > 0.0)) return;
        constexpr double rad = 0.017453292519943295;
        const double pedal = std::clamp(input.throttle, -1.0, 1.0);
        const double base = std::max(0.5, limits.wheelbase_m);
        const double v0 = speed_mps;
        const bool shifting = pedal * v0 < 0.0;
        const double cap = std::max(0.0, limits.forward_mps) * (pedal < 0.0 ? 0.30 : 1.0);
        shift_s = std::max(0.0, shift_s - dt);
        if (input.brake || shifting || pedal == 0.0 || shift_s > 0.0) {
            const double loss = std::max(0.1, limits.brake) * dt * (input.brake || shifting ? 1.0 : 0.22);
            speed_mps = v0 - std::clamp(v0, -loss, loss);
            if (shifting && speed_mps == 0.0) shift_s = 0.24;
        } else {
            const double load = std::abs(v0) / std::max(cap, 0.01);
            const double dv = pedal * std::max(0.0, limits.accel) * dt * (1.0 - 0.60 * load * load);
            speed_mps = std::clamp(v0 + dv, -cap, cap);
        }
        const double v = (v0 + speed_mps) * 0.5;
        const double lock = std::min(32.0 * rad, std::atan(std::max(0.0, limits.turn_deg_s) * rad *
                                                        base / std::max(0.1, std::abs(v))));
        const double target = std::clamp(input.steering, -1.0, 1.0) * lock;
        const double slew = (target == 0.0 ? 85.0 : 60.0) * rad * dt;
        steer_rad += std::clamp(target - steer_rad, -slew, slew);
        const double dist = v * dt;
        if (dist == 0.0) return;
        const double yaw = dist * std::tan(steer_rad) / base;
        const double mid = heading_deg * rad + yaw * 0.5;
        // Advance the fixed axle pivot on a circular arc, then recover the hull origin.
        const double chord = std::abs(yaw) > 1e-9 ? dist * std::sin(yaw * 0.5) / (yaw * 0.5) : dist;
        const double side = limits.rear_offset_m * 2.0 * std::sin(yaw * 0.5);
        east += chord * std::sin(mid) + side * std::cos(mid);
        north += chord * std::cos(mid) - side * std::sin(mid);
        heading_deg = std::fmod(heading_deg + yaw / rad + 360.0, 360.0);
    }
};

// Retain the timetable and cruise speed outside the departure/arrival ramps.
inline double EaseJourney(double distance, double length, double ramp) {
    const double span = std::min(ramp, 0.5 * length);
    const double left = std::min(distance, length - distance);
    if (span <= 0.0 || left >= span) return distance;
    const double u = std::max(0.0, left / span);
    const double eased = span * u * u * (2.0 - u);
    return distance <= length * 0.5 ? eased : length - eased;
}

}  // namespace nav
}  // namespace simcore
