// Civilian freight landing. All coordinates are metres about the top
// edge of the wharf. Keep navigation and the live water stage unchanged.
#pragma once
#include "simcore/scenery/map_meshes.hpp"
#include "simcore/scenery/pannonia_placement.hpp"

namespace simcore {
namespace scenery {
struct PortGeometry {
    TriMesh structure, fittings, collision;
};

inline PortGeometry RiverTerminal(const RiverQuay& q,double toe_m) {
    using namespace map_mesh_detail;
    PortGeometry model;
    SolidBuilder body(model.structure), trim(model.fittings), physics(model.collision);
    const Colour concrete{.29f,.275f,.235f}, paving{.225f,.212f,.187f}, rust{.29f,.084f,.027f};
    const Colour tar{.048f,.053f,.051f}, rail{.105f,.112f,.104f}, pale{.61f,.585f,.477f};
    const Colour ochre{.66f,.342f,.061f}, blue{.063f,.146f,.153f}, wood{.22f,.14f,.071f};
    const Colour paint=q.mode=="timber" ? rust : (q.mode=="bulk" ? blue : ochre);
    const Colour windows{.026f,.069f,.084f};
    const Vec3 x{1,0,0}, y{0,1,0}, z{0,0,1};
    const auto block=[&](Vec3 p,double l,double w,double h,Colour col,bool solid=false,bool fine=false) {
        (fine ? trim : body).Box(p,x,y,z,l*.5,w*.5,h*.5,col,col,col);
        if (solid) physics.Box(p,x,y,z,l*.5,w*.5,h*.5,col,col,col);
    };
    const auto beam=[&](Vec3 a,Vec3 b,double r,Colour col,bool fine=false,bool solid=false) {
        const auto along=(b-a).Normalized();
        const auto side=Cross(along,std::abs(along.z)>.95 ? x : z).Normalized();
        const auto up=Cross(along,side);
        const auto run=[&](SolidBuilder& builder) {
            builder.Box((a+b)*.5,along,side,up,(b-a).Length()*.5,r,r,col,col,col);
        };
        run(fine ? trim : body);
        if (solid) run(physics);
    };
    // A masonry retaining wall, slab joints, rubbing piles, bollards and ladders.
    block({0,16.5,-3.0},112,43,6,paving,true);
    block({0,-5.03,-1.43},112,.22,2.86,concrete);
    for (int i=-13;i<=13;++i) {
        const double at=4.*i;
        block({at,16.5,.006},.035,43,.012,rail,false,true);
        block({at,-5.2,-1.36},.39,.44,2.46,wood,false,true);
        if (i%3==0) {
            block({at,-4.21,.29},.45,.48,.58,tar,false,true);
            block({at,-4.21,.57},.91,.43,.16,tar,false,true);
        }
        if (i%7==0) {
            for (double d:{-.33,.33}) block({at+1.4+d,-5.33,-.77},.071,.13,2.75,ochre,false,true);
            for (int j=0;j<8;++j) block({at+1.4,-5.37,.35-.32*j},.66,.08,.07,ochre,false,true);
        }
    }
    for (int j=0;j<7;++j) block({0,1.+j*6.,.007},112,.045,.014,rail,false,true);
    for (double s:{-1.,1.}) {
        block({0,1+3.3*s,.055},110,.14,.11,tar,false,true);
        for (int i=0;i<6;++i) block({3.45*s,8+i*5.,.019},.13,3,.023,pale,false,true);
    }
    // A single plane from the apron to the surveyed toe of the public drive.
    const double end=toe_m-q.deck;
    const auto ramp=[&](double dz) {
        return std::vector<Vec3>{{-5,38,dz},{5,38,dz},{5,84,end+dz},{-5,84,end+dz}};
    };
    for (auto* mesh:{&body,&physics}) mesh->Loft({ramp(-5),ramp(0)},{concrete},concrete,rail);
    for (double side:{-1.,1.}) {
        beam({side*4.76,38,.14},{side*4.76,84,end+.14},.15,concrete);
        for (int i=0;i<11;++i)
            block({side*4.76,39.+i*4.,.58+end*(1+i*4.)/46},.11,.16,.95,rail,false,true);
        beam({side*4.76,39,1.03+end/46},{side*4.76,79,1.03+41*end/46},.065,rail,true);
    }

    // Portal cranes. The two rails pass along the quay, with a clear
    // drive between the feet. Tapered lattice jib, stay, sheaves and ropes.
    const auto crane=[&](double at,double turn) {
        const auto point=[&](double l,double w,double h) {
            return Vec3{at+l*std::cos(turn)-w*std::sin(turn),1+l*std::sin(turn)+w*std::cos(turn),h};
        };
        for (double s:{-1.,1.}) {
            block({at,1+s*3.3,.53},8,.87,.94,rail,true);
            for (double t:{-1.,1.}) {
                beam({at+3*t,1+3.3*s,1.},{at+1.9*t,1+1.7*s,8.},.36,paint,false,true);
                beam({at+3*t,1+3.3*s,3.7},{at,1+1.7*s,8.},.115,rail,true);
                block({at+3*t,1+3.3*s,.61},1.7,1,.64,paint,false,true);
            }
        }
        block({at,1,8.1},6.6,6.1,1.22,paint,true);
        block({at,1,9.1},4.8,4.8,.81,tar);
        block({at,2.8,10.7},5.4,4.2,2.56,paint);
        block({at,4.75,10.7},4.9,1.45,2.75,rail);
        block({at,-.75,11.05},2.82,2.56,3.07,pale);
        for (int i=-1;i<=1;++i) block({at+ i*.85,-2.055,11.54},.71,.11,1.45,windows);
        block({at,-.7,12.68},3.16,2.83,.23,rail);
        for (double s:{-1.,1.}) {
            beam(point(s*1.74,3.4,12),point(s*.83,1.9,20.5),.135,paint);
            beam(point(s*1.65,-1.,10.),point(s*.83,1.9,20.5),.135,paint);
            beam(point(s*.83,1.9,20.5),point(s*.46,-17.,24.),.045,tar);
            beam(point(s*.83,1.9,20.5),point(s*2.,4.,11.),.055,tar,true);
            for (int h=0;h<2;++h)
                beam(point(s*1.26,-2.,9.6+h*2),point(s*.48,-18.,24.+h*.85),.115,paint);
            const auto chord=[&](int step,bool top) {
                const double t=step*.1;
                return point(s*(1.26-.78*t),-2.-16*t,9.6+14.4*t+(top ? 2.-1.15*t : 0.));
            };
            for (int i=0;i<10;++i) {
                beam(chord(i,i%2==0),chord(i+1,i%2!=0),.064,paint);
                if (s>0) {
                    Vec3 a=chord(i,true), b=point(-(1.26-.078*i),-2.-1.6*i,11.6+1.325*i);
                    beam(a,b,.056,paint,true);
                }
            }
            beam(point(s*.28,-18,24),point(s*.28,-18,5.2),.035,tar);
        }
        block(point(0,-18,24.35),1.56,.95,1.11,paint);
        block(point(0,-18,5.2),.83,.68,.86,ochre);
        beam(point(0,-18,4.96),point(.45,-18,4.28),.11,tar,true);
    };
    crane(-22,.11);
    if (q.mode=="cargo") crane(23,-.18);

    // Storage along the ends of the apron, outside the warehouse doors
    // and the vehicle aisle. Use a single collision hull per stack.
    for (int i=0;i<3;++i) {
        const double row=18.+i*7.;
        const int layers=2+i%2;
        for (int j=0;j<layers;++j) {
            block({-51,row,.62+j*1.23},4.1,5.2,1.22,(i+j)%2 ? wood : concrete);
            for (double d:{-1.55,0.,1.55})
                block({-51,row+d,.62+j*1.23},4.15,.075,1.26,tar,false,true);
        }
        physics.Box({-51,row,.615*layers},x,y,z,2.05,2.6,.615*layers,wood,wood,wood);
    }
    if (q.mode=="timber") {
        for (int i=0;i<2;++i) {
            const double row=20.+10*i;
            const int layers=7+i*3;
            for (int j=0;j<layers;++j)
                block({51,row,.15+.3*j},5.3,8.75,.28,j%2 ? wood : ochre);
            for (double dy:{-3.,0.,3.}) block({51,row+dy,.15*layers},5.34,.085,.3*layers+.04,rail,false,true);
            physics.Box({51,row,.15*layers},x,y,z,2.65,4.375,.15*layers,wood,wood,wood);
        }
    } else if (q.mode=="bulk") {
        // Three open-front aggregate bins. Each pile tapers to a short ridge.
        for (int i=0;i<3;++i) {
            const double at=15.+15*i;
            block({at,36.,1.9},14.,.4,3.8,concrete,true);
            for (double edge:{-6.8,6.8}) block({at+edge,32.,1.9},.4,8.,3.8,concrete,true);
            const auto pile=[&](double l,double w,double h) {
                return std::vector<Vec3>{{at-l,32-w,h},{at+l,32-w,h},{at+l,32+w,h},{at-l,32+w,h}};
            };
            const auto shade=i==0 ? tar : (i==1 ? rail : wood);
            for (auto* mesh:{&body,&physics})
                mesh->Loft({pile(6.55,3.72,0),pile(3.2,.5,3.55+i*.47)},{shade},shade,shade);
        }
    }

    // Moored river lighter with bluff ends, cargo hold and a small aft cabin.
    const double water=q.stage-q.deck;
    const auto hull=[&](double half,double w,double h) {
        std::vector<Vec3> ring;
        for (const auto& p:std::vector<MapPoint>{{-half+4,-w},{half-5,-w},{half,-.53*w},{half,.53*w},
                {half-5,w},{-half+4,w},{-half,.65*w},{-half,-.65*w}})
            ring.push_back({p.east_m,-12+p.north_m,water+h});
        return ring;
    };
    for (auto* mesh:{&body,&physics})
        mesh->Loft({hull(34,4.25,-1.8),hull(36,5.25,.25),hull(36,5.25,1.15)},{rust,tar},tar,rail);
    for (double s:{-1.,1.}) {
        block({2,-12+4.15*s,water+1.58},52,.24,1.,rust);
        block({2+26*s,-12,water+1.58},.28,8.3,1.,rust);
        beam({s*33,-8.4,water+1.24},{s*36,-4.21,.42},.069,wood,true);
    }
    if (q.mode=="timber") {
        for (int i=0;i<12;++i) for (int j=0;j<3;++j)
            block({2+16.7*(j-1),-15.4+.61*i,water+1.81},16.35,.55,1.22,i%2 ? wood : rust);
    } else {
        for (int i=0;i<11;++i) {
            const double centre=-21.5+i*4.68;
            block({centre,-12,water+1.52},4.53,7.98,.8,q.mode=="bulk" ? tar : blue);
            block({centre,-12,water+1.98},.11,8.,.16,rail,false,true);
        }
    }
    block({-29,-12,water+2.08},7.2,7.8,1.85,pale,true);
    block({-29,-12,water+3.73},4.6,5.4,1.6,windows);
    block({-29,-12,water+4.67},5.1,6.1,.28,pale);
    for (int i=-2;i<=2;++i) block({-29.+i,-12,water+3.75},.12,5.5,1.7,pale,false,true);
    block({-30,-12,water+6.47},.13,.13,3.7,rail);
    return model;
}
} // namespace scenery
} // namespace simcore
