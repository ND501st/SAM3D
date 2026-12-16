// Original scenery meshes in local metres. Simplified silhouettes only.
#pragma once
#include "simcore/scenery/map_meshes.hpp"

namespace simcore {
namespace civic {
enum class Fixture { Brick, Kiosk, Pylon, Span, Yard, Hall, Feeder };
struct Hull { Vec3 at, size; };
struct Model {
    scenery::TriMesh mesh;
    std::vector<Hull> collision;
};
inline Model MakeFixture(Fixture type,bool detail) {
    using namespace scenery::map_mesh_detail;
    Model out;
    SolidBuilder body(out.mesh);
    const Colour wall{.43f,.412f,.316f}, brick{.285f,.107f,.056f}, slate{.105f,.12f,.125f};
    const Colour grey{.255f,.262f,.234f}, tank{.083f,.14f,.131f}, dark{.042f,.056f,.062f};
    const Colour wire{.029f,.034f,.032f}, amber{.87f,.516f,.068f}, pale{.66f,.616f,.45f};
    const Vec3 x{1,0,0}, y{0,1,0}, z{0,0,1};
    const auto box=[&](Vec3 p,double a,double b,double c,Colour tint,bool solid=false) {
        body.Box(p,x,y,z,a*.5,b*.5,c*.5,tint,tint,tint);
        if (solid) out.collision.push_back({p,{a,b,c}});
    };
    const auto beam=[&](Vec3 a,Vec3 b,double r,Colour tint) {
        const auto f=(b-a).Normalized();
        const auto s=Cross(f,std::abs(f.z)>.95 ? x : z).Normalized();
        body.Box((a+b)*.5,f,s,Cross(f,s),(b-a).Length()*.5,r,r,tint,tint,tint);
    };
    if (type==Fixture::Brick || type==Fixture::Kiosk || type==Fixture::Feeder) {
        const bool high=type==Fixture::Brick;
        const bool cabinet=type==Fixture::Feeder;
        const double h=high ? 6.5 : cabinet ? 1.65 : 2.65, w=cabinet ? 1.25 : 3.4, d=cabinet ? .57 : 2.8;
        box({0,0,.01},w+.2,d+.2,.58,grey);
        box({0,0,h*.5},w,d,h,high ? brick : cabinet ? tank : wall,true);
        if (high) {
            for (double side:{-1.,1.}) {
                const auto f=Vec3{side*1.97,0,-1.23}.Normalized();
                body.Box({side*.98,0,h+.55},f,y,Cross(f,y),1.20,1.63,.1,slate,slate,slate);
            }
            box({0,0,h-.2},w+.24,d+.24,.23,pale);
            body.Begin({0,0,h-.2});
            for (double s:{-1.,1.}) {
                const double v=s*.5*d;
                body.Face({{-w*.5,v,h},{w*.5,v,h},{0,v,h+1.08}},brick);
            }
            box({0,0,h+1.17},.24,d+.51,.14,slate);
        } else box({0,0,h},w+.18,d+.19,.15,slate);
        if (detail) {
            const double front=d*.5+.035;
            box({0,front,cabinet ? .91 : 1.19},cabinet ? 1.07 : 1.41,.1,cabinet ? 1.25 : 1.93,tank);
            const double door=cabinet ? .535 : .705;
            const double lintel=cabinet ? 1.54 : 2.155;
            for (double side:{-1.,1.}) {
                box({side*door,front+.047,.5*(lintel+.275)},.055,.062,lintel-.275,slate);
                box({side*(w*.5-.1),-d*.5-.036,.5*h},.093,.086,h,grey);
            }
            box({0,front+.045,lintel},door*2.+.115,.14,.093,slate);
            box({0,front+.095,.223},door*2.+.2,.47,.135,grey);
            box({door-.105,front+.081,1.02},.04,.05,.21,grey);
            for (double a:{.69,1.36}) box({-door+.07,front+.068,a},.081,.053,.105,grey);
            box({0,front+.061,1.20},.21,.023,.26,amber);
            for (double a:{1.137,1.18,1.225}) box({0,front+.077,a},.148,.014,.014,dark);
            for (int i=0;i<6;++i) box({0,front+.06,.43+i*.075},.84,.03,.031,dark);
            if (!cabinet) for (double side:{-1.,1.}) {
                box({side*(w*.5+.03),0,1.6},.1,1.55,.76,slate);
                for(int i=0;i<7;++i) box({side*(w*.5+.09),0,1.33+i*.085},.08,1.45,.043,tank);
            }
            if (high) {
                // A masonry base, recessed wall panels and a lintel course.
                for (double s:{-1.,1.}) for (double t:{-1.,1.})
                    box({s*(w*.5-.107),t*(d*.5-.108),3.24},.31,.31,6.21,{.34f,.141f,.079f});
                for (double a:{.47,2.51,4.37,6.02}) {
                    box({0,0,a},w+.173,d+.17,.115,{.2f,.081f,.048f});
                    box({0,0,a+.074},w+.203,d+.20,.045,grey);
                }
                for (double s:{-1.,1.}) {
                    box({s*.395,front+.051,3.46},.19,.075,.62,dark);
                    box({s*.395,front+.072,3.1},.32,.165,.075,pale);
                    for (int k=0;k<4;++k) box({s*.395,front+.087,3.23+.15*k},.215,.072,.045,slate);
                }
                box({0,front,4.85},1.36,.12,.6,dark);
                box({0,front+.067,4.506},1.53,.184,.079,pale);
                for (int i=-2;i<=2;++i) box({.26*i,front+.09,4.85},.044,.08,.65,grey);
                box({0,0,5.72},4.8,.17,.19,slate);
                for (double side:{-1.,1.}) for(int j=0;j<3;++j)
                    box({side*2.17,0,5.86+.11*j},.23,.22,.08,pale);
            }
        }
    } else if (type==Fixture::Pylon) {
        const auto leg=[](double a,double b,double t){return Vec3{a*(2.6-2.15*t),b*(2.6-2.15*t),26.*t};};
        for (double a:{-1.,1.}) for (double b:{-1.,1.}) {
            beam(leg(a,b,0),leg(a,b,1),detail ? .10 : .16,grey);
            box({a*2.6,b*2.6,.18},.94,.94,1.5,grey,true);
            // Keep the central opening clear. The solid feet alone miss
            // contacts with the upper structure.
            if (detail) for(int k=0;k<5;++k)
                out.collision.push_back({leg(a,b,(k+.5)/5.),{.63,.63,5.2}});
            if (detail) for(int j=0;j<8;++j) {
                const double t=j/8.,u=(j+1)/8.;
                beam(leg(a,b,t),leg(-a,b,u),.043,slate);
                beam(leg(a,b,t),leg(a,-b,u),.043,slate);
                beam(leg(a,b,t),leg(-a,b,t),.05,grey);
                beam(leg(a,b,t),leg(a,-b,t),.05,grey);
            }
        }
        box({0,0,23.7},.44,13.,.32,grey,true);
        for (double s:{-1.,1.}) {
            beam({0,0,26.},{0,s*6.5,23.7},.115,grey);
            box({0,s*6.1,22.86},.21,.21,1.58,tank);
            if (detail) for(int k=0;k<8;++k) box({0,s*6.1,22.2+.17*k},.38,.38,.076,slate);
        }
        box({0,0,26.32},.28,.28,.72,tank);
    } else if (type==Fixture::Span) {
        // Local X is 200 m. Stretch only the length between attachment points.
        const int sections=detail ? 10 : 4;
        for (int j=0;j<sections;++j) {
            const auto at=[](double t){return Vec3{t*200.,0.,-17.*t*(1.-t)};};
            beam(at(double(j)/sections),at(double(j+1)/sections),detail ? .035 : .065,wire);
        }
    } else if (type==Fixture::Yard) {
        box({0,0,.12},6.2,4.8,.64,grey,true);
        box({0,0,2.06},4.15,2.51,3.46,tank,true);
        box({0,0,3.88},4.64,2.8,.24,slate);
        for (double side:{-1.,1.}) {
            box({side*2.15,0,2.05},.5,2.19,2.68,grey);
            if (detail) for(int j=0;j<14;++j) box({side*2.43,j*.15-.97,2.05},.65,.059,2.62,slate);
        }
        for(int j=-1;j<=1;++j) {
            box({j*1.3,0,4.61},.23,.23,1.36,dark);
            if(detail) for(int k=0;k<7;++k) box({j*1.3,0,4.19+k*.14},.46,.46,.084,slate);
        }
    } else {
        box({0,0,6.},34.,19.,13.,brick,true);
        box({0,0,12.65},35.,20.,.47,slate);
        box({0,0,13.55},26.,9.,1.32,grey);
        for(double side:{-1.,1.}) {
            box({0,side*9.53,8.5},32.,.19,4.2,tank);
            if (detail) for(int i=-8;i<=8;++i) box({i*1.90,side*9.7,8.5},.17,.33,4.24,wall);
            box({side*17.,0,3.4},.22,6.73,6.8,slate);
        }
    }
    return out;
}
} // namespace civic
} // namespace simcore
