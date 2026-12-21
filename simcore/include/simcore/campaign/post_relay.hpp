// Bridge the played ASPD-U's transmission clock to the campaign's coarser clock.
#pragma once
#include <map>
#include <string>
#include <vector>
#include "simcore/command_post.hpp"

namespace simcore::campaign {
class PostRelay {
    struct Slip {
        int number;
        Vec3 from,at;
        double sent_h,observed_h;
    };
    std::vector<Slip> tray_;
    std::map<int,double> latest_;
    double cycle_s_=-1.;
public:
    // Called immediately after the post works. The set's own send readiness
    // already tests the selected bearer. Loss of R-111 voice alone is unrelated.
    template<class Coordinates>
    void Copy(const CommandPost& post,bool staffed,double start_h,Vec3 from,Coordinates convert) {
        if (post.LastSentS()<=cycle_s_) return;
        cycle_s_=post.LastSentS();
        if (!staffed) return;
        for (const auto& msg:post.Sent()) {
            for (const auto& track:post.Tracks()) {
                if (track.target_id!=msg.target_id || track.imitated || !track.primary ||
                    track.friendly || track.type==1 || track.type==2 || track.time_s>cycle_s_) continue;
                const auto it=latest_.find(track.number);
                if (it!=latest_.end() && it->second>=track.time_s) continue;
                latest_[track.number]=track.time_s;
                tray_.push_back({track.number,from,convert(msg.position),start_h+cycle_s_/3600.,start_h+track.time_s/3600.});
                break;
            }
        }
    }
    // Keep the quantised position as actually sent, even if a later sweep
    // changes the local board before the next campaign update.
    template<class Accept>
    void Deliver(double h,Accept accept) {
        auto first=tray_.begin();
        while (first!=tray_.end() && first->sent_h<=h+1.e-9) {
            if (h-first->observed_h<=120./3600.)
                accept("21/"+std::to_string(first->number),first->from,first->at,first->observed_h);
            ++first;
        }
        if (first!=tray_.begin()) tray_.erase(tray_.begin(),first);
    }
};
} // namespace simcore::campaign
