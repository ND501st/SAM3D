// October 1985 civilian works in site metres. F follows the site's bearing,
// R points to its right. The yard centreline F=-161 and the main goods
// street R=0 meet the same gates used by the district access search.
#pragma once
#include <string>
#include <vector>

namespace simcore {
namespace scenery {
struct WorksHall {
    double f,r,length,width,height;
    bool cross;
};
struct WorksPlan {
    std::vector<WorksHall> halls;
    double stack_f=-125., stack_r=-84., stack_h=42.;
    double spur_f=0., spur_end=0.;
};

inline WorksPlan WorksFor(const std::string& id) {
    WorksPlan w;
    // A bay runs along F or across the works. Match single and multiple
    // bays of the local industrial catalogue, leaving room for loading.
    const auto bay=[&](double f,double r,bool cross,int bays=1,bool broad=false) {
        w.halls.push_back({f,r,(broad ? 34.5 : 38.65)*bays,broad ? 38.25 : 31.85,
                           broad ? 13.35 : 15.,cross});
    };
    const auto shop=[&](double f,double r,bool cross) {
        w.halls.push_back({f,r,40.53,23.53,10.94,cross});
    };
    if (id=="csepely_works") {
        // A long assembly shed turns the end of a pair of fitting courts.
        bay(-52,81,false,3);
        bay(77,61,true,2,true);
        shop(-87,31,false);
        shop(-25,31,false);
        shop(24,37,true);
        bay(72,-60,true,2);
        bay(-49,-44,false,2,true);
        shop(-114,-38,true);
        w.spur_f=26; w.spur_end=-94;
    } else if (id=="kesmark_sugar") {
        // Receiving sheds fan out from the beet yard. The boiler house
        // and chimney are on the processing side of the unloading spur.
        bay(-92,50,true,2,true);
        bay(-27,39,true);
        bay(56,57,true,2);
        bay(-72,-45,false);
        bay(34,-63,false,3,true);
        bay(-124,-37,true);
        w.stack_h=56; w.spur_f=-58; w.spur_end=86;
    } else if (id=="place_zelezna_factory") {
        // Weaving plant with two long parallel floors and a dye house.
        bay(-38,34,false,3,true);
        bay(-36,86,false,3,true);
        bay(71,60,true,2);
        bay(-90,-47,true);
        bay(7,-45,false,2);
        w.spur_f=31; w.spur_end=119;
    } else if (id=="place_novy_most_factory") {
        // Foundry. Leave a deep south stock court between the long bays.
        bay(-88,59,true,2);
        bay(-25,61,true,2);
        bay(69,44,false,2,true);
        bay(-53,-63,true,2,true);
        bay(76,-57,true,2);
        w.spur_f=8; w.spur_end=-105;
    } else if (id=="place_starov_factory") {
        // Kiln range with a staggered pair of drying sheds.
        bay(-99,34,false);
        bay(-61,85,false,2);
        bay(50,61,true,2,true);
        bay(-56,-47,false,2);
        bay(74,-79,false);
        w.spur_f=6; w.spur_end=119;
    } else if (id=="place_kamenec_factory") {
        // Mill receiving yard. Storage is separated from the older block.
        bay(-87,57,true,2,true);
        bay(-17,43,true);
        bay(70,72,false,2);
        bay(-73,-57,true,2);
        bay(36,-39,false,2,true);
        w.spur_f=17; w.spur_end=104;
    } else {
        // Small general works around a U-shaped court.
        bay(-95,56,true,2);
        bay(-13,85,false,2,true);
        bay(70,51,true,2,true);
        bay(-51,-44,false,2);
        bay(55,-74,false);
        w.spur_f=-6; w.spur_end=51;
    }
    return w;
}
} // namespace scenery
} // namespace simcore
