// simcore/campaign/air_situation.hpp — our threat estimate by area and hour (roadmap 21.2, first form;
// docs/campaign/08_COMMAND_DOCTRINE_AND_REACH.md §1).
//
// The regiment keeps a threat estimate: where and when raids have come, built from the reports that reached it (the
// warning net's raids as its watch had them, RegimentPicture::raids), never the truth. Doctrine and the battery's plans
// are made on it. First form: the raids reported over the last days counted by the part of the day over their targets
// (the theatre's sun, airwar::TheatrePartAt) and by how near the battery they went; the quietest part of the day once
// enough have come. Its reader: where the doctrine does not hold the columns for the dark (against the rebels and the
// neutral, doctrine.json's "marches": "any"), the regiment tells the battery the quietest part, and the battery
// commander holds his marches for it (battery_plan.hpp's PlanInputs::quiet; 08 §1: against the neutral the nights are
// quiet). Left: the areas beyond the battery's, the raids' depth and height, the hour's estimate read by the tasking and
// the schedule (07 §5).
#pragma once

#include <cmath>
#include <string>

#include "simcore/air_war/data.hpp"
#include "simcore/air_war/types.hpp"
#include "simcore/campaign/regiment.hpp"

namespace simcore {
namespace campaign {

struct ThreatEstimate {
    double now_h = 0.0;                    // the campaign hour it was made at
    double window_h = 0.0;                 // over the hours before it
    int raids = 0;                         // the raids reported in the window
    int by_part[airwar::kDayParts] = {};   // by the part of the day over their targets (airwar::DayPart's order)
    int close_by = 0;                      // those that went for something within near_m of the battery
    bool Known(int enough) const { return raids >= enough; }
    // The part of the day with the fewest raids reported; ties go to the longer windows first (night, day, dusk, dawn).
    airwar::DayPart Quietest() const {
        const airwar::DayPart order[] = {airwar::DayPart::Night, airwar::DayPart::Day, airwar::DayPart::Dusk, airwar::DayPart::Dawn};
        airwar::DayPart best = order[0];
        for (airwar::DayPart d : order) {
            if (by_part[static_cast<int>(d)] < by_part[static_cast<int>(best)]) best = d;
        }
        return best;
    }
    // "4 by night, 3 at dawn, 0 by day, 2 at dusk"
    std::string Words() const {
        const char* how[] = {" by night", " at dawn", " by day", " at dusk"};
        std::string out;
        for (int k = 0; k < airwar::kDayParts; ++k) out += (k > 0 ? ", " : "") + std::to_string(by_part[k]) + how[k];
        return out;
    }
};

// The estimate at campaign hour now_h from the raids the regiment holds (their places in the frame `battery` is in):
// those that reached it by then and came over their targets in the last window_h hours.
inline ThreatEstimate EstimateThreat(const RegimentPicture& pic, const airwar::TheatreDef& th, double now_h, double window_h,
                                     const Vec3* battery = nullptr, double near_m = 0.0) {
    ThreatEstimate e;
    e.now_h = now_h;
    e.window_h = window_h;
    for (const RegimentPicture::Raid& r : pic.raids) {
        if (r.reached_h > now_h + 1e-9 || r.h < now_h - window_h) continue;
        ++e.raids;
        ++e.by_part[static_cast<int>(airwar::TheatrePartAt(th, th.start_hour + r.h))];
        if (battery != nullptr && std::hypot(r.at.x - battery->x, r.at.y - battery->y) <= near_m) ++e.close_by;
    }
    return e;
}

}  // namespace campaign
}  // namespace simcore
