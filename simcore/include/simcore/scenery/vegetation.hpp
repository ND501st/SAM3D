// Original presentation geometry. A plant is scaled by the existing site's
// crown width and height. No layout, traffic, physics or game state is changed.
#pragma once
#include "simcore/scenery/map_meshes.hpp"

namespace simcore {
namespace scenery {
namespace vegetation {

constexpr double tau = 6.283185307179586;
inline Vec3 Radial(double a) { return {std::cos(a), std::sin(a), 0.}; }
constexpr Vec3 up{0.,0.,1.};

struct Random {
    std::uint32_t state;
    double Unit() {
        state = 1664525u * state + 1013904223u;
        return static_cast<double>(state >> 8u) / 16777216.;
    }
    double Range(double a, double b) { return a + (b-a)*Unit(); }
    Vec3 Around() { return Radial(tau*Unit()); }
};

struct Surface {
    TriMesh mesh;
    std::vector<Vec3> uv;
    std::uint32_t Vertex(Vec3 p, Vec3 n, Vec3 colour, int tile=-1, double u=0., double v=0.) {
        const auto i=static_cast<std::uint32_t>(mesh.positions.size());
        mesh.positions.push_back(p);
        mesh.normals.push_back(n.Normalized());
        const auto channel=[](double x) { return static_cast<float>(std::clamp(x,0.,1.)); };
        mesh.colours.push_back({channel(colour.x),channel(colour.y),channel(colour.z)});
        if (tile>=0) uv.push_back({(tile%4+.012+.976*u)*.25, (tile/4+.012+.976*v)*.5, tile==7?0.:1.});
        return i;
    }

    void Face(std::uint32_t a, std::uint32_t b, std::uint32_t c, bool reverse=false) {
        mesh.indices.insert(mesh.indices.end(),{a,b,c});
        if (reverse) mesh.indices.insert(mesh.indices.end(),{c,b,a});
    }

    // The back of a narrow blade receives the same skylight. Explicit backs
    // let the ground plants share the existing opaque, one-sided material.
    void Blade(Vec3 root, Vec3 middle, Vec3 tip, Vec3 width, Vec3 colour, double shade=.34, bool simple=false) {
        const Vec3 n=(up+Vec3{width.x*7.,width.y*7.,0.}).Normalized();
        const auto a=Vertex(root-width,n,colour*shade);
        const auto b=Vertex(root+width,n,colour*shade);
        const auto c=Vertex(tip,n,colour);
        if (simple) { Face(a,b,c,true); return; }
        const auto d=Vertex(middle-width*.7,n,colour*.8);
        const auto e=Vertex(middle+width*.7,n,colour*.8);
        Face(a,b,d,true); Face(d,b,e,true); Face(d,e,c,true);
    }

    // The seam of the cylinder is split so bark grain runs along each limb.
    void Limb(Vec3 a,Vec3 b,double start,double end,int sides,Vec3 colour,bool bark=true) {
        const Vec3 dir=(b-a).Normalized();
        const Vec3 u=Cross(dir,std::abs(dir.x)>.9?Vec3{0.,1.,0.}:Vec3{1.,0.,0.}).Normalized();
        const Vec3 v=Cross(dir,u);
        for (int j=0;j<=sides;++j) {
            const double f=double(j)/sides;
            const Vec3 n=u*std::cos(tau*f)+v*std::sin(tau*f);
            const auto i=Vertex(a+n*start,n,colour*.72,bark?7:-1,f,1.);
            Vertex(b+n*end,n,colour,bark?7:-1,f,0.);
            if (j>0) { Face(i-2,i,i-1); Face(i-1,i,i+1); }
        }
    }

    void Spray(Vec3 base,Vec3 stem,Vec3 across,Vec3 n,Vec3 colour,int tile,double shadow=.67) {
        const auto i=Vertex(base-across,n-across,colour*shadow,tile,0.,1.);
        Vertex(base+across,n+across,colour*shadow,tile,1.,1.);
        Vertex(base+stem-across,n-across+up*.32,colour,tile,0.,0.);
        Vertex(base+stem+across,n+across+up*.32,colour,tile,1.,0.);
        Face(i,i+1,i+2); Face(i+2,i+1,i+3);
    }
    // Keep all leaves inside the host envelope, including drooping tips.
    void Fit() {
        Vec3 lo,hi;
        mesh.Bounds(lo,hi);
        const double xy=.5/std::max({.5,std::abs(lo.x),std::abs(lo.y),std::abs(hi.x),std::abs(hi.y)});
        for (auto& p:mesh.positions) {
            p.x*=xy; p.y*=xy;
            p.z=(p.z-lo.z)/(hi.z-lo.z);
        }
    }
};

struct Habit {
    double foot, spread, lift, trunk;
    int tile;
    Vec3 leaf;
};

inline Habit Profile(TreeKind species) {
    using T=TreeKind;
    switch (species) {
    // First branch, radial spread, upsweep, trunk radius, texture, summer colour.
    case T::Oak:       return {.24,.39,.14,.033,0,{.20,.305,.084}};
    case T::Poplar:    return {.18,.30,.28,.026,0,{.19,.36,.10}};
    case T::Pine:      return {.17,.41,.035,.029,3,{.085,.177,.085}};
    case T::Acacia:    return {.34,.37,.19,.026,1,{.20,.325,.093}};
    case T::Hornbeam:  return {.17,.35,.22,.023,0,{.155,.29,.075}};
    case T::Beech:     return {.24,.375,.17,.031,0,{.168,.315,.084}};
    case T::Alder:     return {.17,.33,.215,.024,0,{.135,.27,.093}};
    case T::Maple:     return {.20,.36,.175,.028,0,{.202,.302,.087}};
    case T::Hazel:     return {.03,.35,.27,.013,0,{.16,.293,.072}};
    case T::Elder:     return {.08,.39,.19,.014,1,{.129,.238,.073}};
    case T::Willow:    return {.26,.395,.24,.038,2,{.19,.332,.151}};
    case T::Blackthorn:return {.04,.38,.16,.014,0,{.135,.213,.073}};
    case T::Hawthorn:  return {.06,.39,.18,.012,6,{.161,.251,.065}};
    case T::DogRose:   return {.04,.40,.13,.009,6,{.165,.27,.074}};
    default:           return {.18,.35,.20,.02,0,{.193,.312,.081}};
    }
}

// LOD 0 has buttresses, separate forked wood and individual branchlets.
// Next come larger sprays, then crown lobes and a distant silhouette.
// All levels have the same root, lean, species and approximate crown limits.
inline Surface Crown(TreeKind species, bool young, int variant, int lod) {
    Surface out;
    if (species==TreeKind::Count || lod<0 || lod>3) return out;
    Random rng{287741u+static_cast<unsigned>(species)*6163u+unsigned(variant)*7351u};
    const bool bush=IsShrub(species), fir=species==TreeKind::Pine, hanging=species==TreeKind::Willow;
    Habit h=Profile(species);
    if (young) { h.trunk*=.56; h.foot*=.63; h.lift*=1.15; }
    // Change the first live branches and the pitch of the crown with the
    // form. Preserve the slimmer profile of the tall plantation trees.
    h.foot*=variant==0?.72:variant==1?1.13:.91;
    h.lift*=variant==0?.79:variant==1?1.10:.92;
    h.trunk*=young?.81:variant==1?.88:.95;
    const Vec3 wood=species==TreeKind::Beech?Vec3{.227,.212,.18}:Vec3{.122,.093,.072};
    const Vec3 lean=rng.Around()*(young?.14:fir?.025:.072);
    const auto leader=[&](double t){return up*t+lean*(t*t)+Vec3{.011*std::sin(t*8.),.012*std::sin(t*5.),0.};};
    const int crown=fir?5:(h.tile==6?6:4);
    const double low=h.foot*(bush?.42:1.);
    if (lod>=2) {
        // Spend the last ten triangles on projected area from above as
        // well as the skyline. The two tapering trunk faces are crossed.
        const bool far=lod==3;
        const double twist=rng.Range(0.,tau);
        if (!bush && far) {
            for (int j=0;j<2;++j) {
                const Vec3 n=Radial(twist+j*tau*.25), w=Cross(up,n)*h.trunk*1.22;
                const auto i=out.Vertex(w*-1.,n,wood*.58,7,0.,1.);
                out.Vertex(w,n,wood*.58,7,1.,1.);
                out.Vertex(leader(low+.35),n,wood,7,.5,0.);
                out.Face(i,i+1,i+2);
            }
        } else if (!bush) out.Limb({},leader(low+.3),h.trunk,h.trunk*.56,3,wood);

        const double rise=1.-low;
        const double radius=(young?.33:.22+h.spread*.62);
        const int parts=far?3:8;
        for (int j=0;j<parts;++j) {
            const double a=twist+j*(far?tau/3.:2.39996);
            const Vec3 d=Radial(a), side=Cross(up,d);
            const double t=far?0.:double(j)/(parts-1);
            const double z=low+rise*(.44*t+.047*rng.Unit());
            const double width=radius*(far?1.02:.85)*(1.-t*(fir?.71:.25));
            const double length=rise*(far?.96:.59)*rng.Range(.89,1.06);
            // A flank leans back across the leader. Leave irregular gaps
            // between the lower branches, closing them towards the top.
            const Vec3 base=leader(z)+d*width*(far?.31:.64);
            const Vec3 stem=up*length+side*rng.Range(-.081,.081)-d*width*(far?.45:.48);
            out.Spray(base,stem,side*width,d*.63+up*.78,h.leaf*rng.Range(.76,1.07),crown,.54);
        }
        const Vec3 d=Radial(twist+.53), side=Cross(up,d);
        const double r=radius*(fir?.65:.95);
        out.Spray(leader(low+rise*(fir?.42:.64))-d*r,d*(2.*r)+up*.083,side*(.94*r),
                  up,h.leaf*.95, fir?4:crown);
        out.Fit();
        return out;
    }
    const int segments=lod==0?7:3;
    if (!bush) {
        // Each successive span shares the previous ring of trunk
        // vertices. Keep the grain continuous through bends and taper.
        const int sides=lod==0?9:4;
        const auto stride=static_cast<std::uint32_t>(sides+1);
        for (int i=0;i<=segments;++i) {
            const double t=double(i)/segments;
            for (int j=0;j<=sides;++j) {
                const double f=double(j)/sides;
                const double theta=tau*f+.11*std::sin(7.*t);
                const Vec3 n=Radial(theta);
                const double radius=h.trunk*(i==0?1.36:1.-.88*t)*(1.+.069*std::sin(5.*theta+2.*t));
                const auto k=out.Vertex(leader(t)+n*radius,n,wood*(i==0?.38:.76+.21*t),7,f,1.-t);
                if (i>0 && j>0) {
                    out.Face(k-stride-1,k-stride,k-1);
                    out.Face(k-1,k-stride,k);
                }
            }
        }
        if (lod==0 && !young) for (int i=0;i<6;++i) {
            const Vec3 foot=Radial(i*tau/6.)*h.trunk;
            out.Limb(foot*.42+up*(.045+.036*std::abs(foot.x/h.trunk)),foot*2.38,h.trunk*.48,.002,5,wood*.7);
        }
    }
    const int limbs=lod==0?(young?14:bush?28:fir?36:28):(young?8:bush?17:13);
    for (int j=0;j<limbs;++j) {
        const double t=(j+.4)/limbs;
        const double a=j*2.399963+rng.Range(-.28,.28);
        const Vec3 d=Radial(a), side=Radial(a+tau*.25);
        const double level=h.foot+t*(.91-h.foot)+.036*std::sin(13.*a);
        const double shape=fir?1.-.885*t:std::sqrt(std::max(.04,1.-std::pow(1.68*t-.64,2)));
        const double span=h.spread*shape*rng.Range(.64,1.06);
        const Vec3 base=bush?d*.033:leader(level);
        const Vec3 tip=leader(level)+d*span+up*(h.lift*(1.-t*.84)*rng.Range(.74,1.24));
        const Vec3 fork=base+(tip-base)*.57+side*rng.Range(-.044,.044)+up*(hanging?.086:fir?-.027:.012);
        const double r=h.trunk*(bush?.76:.38)*(1.-t*.71);
        if (lod==0) {
            out.Limb(base,fork,r,r*.55,5,wood);
            out.Limb(fork,tip,r*.58,.0015,3,wood);
        } else out.Limb(base,tip,r,.002,3,wood);
        const int twigs=lod==0?(young?5:7):3;
        for (int k=0;k<twigs;++k) {
            const double f=(k+.41)/twigs;
            const double sign=(k%2==0?1.:-1.);
            // Shrubs break into foliage low on the arch of the stem.
            const Vec3 joint=bush ? base+(tip-base)*(.3+.7*f) : fork+(tip-fork)*f;
            const Vec3 at=joint+side*(rng.Range(.035,.102)*sign)+up*rng.Range(-.03,.047);
            if (lod==0) out.Limb(joint,at,.0024,.00065,3,wood);
            const double size=(lod==0?.164:.262)*rng.Range(.82,1.22)*(young?1.06:1.);
            const Vec3 axis=(d*rng.Range(.57,1.05)+side*(sign*.57)+up*(hanging?-1.79:fir?.12:bush?rng.Range(-.08,1.42):rng.Range(-.58,.66)+.75*t)).Normalized();
            const Vec3 width=(side+up*rng.Range(-.7,.79)-d*(sign*.34)).Normalized();
            const Vec3 n=(d*.51+side*(sign*.31)+up*(.92+t*.54)).Normalized();
            const Vec3 shade=h.leaf*(rng.Range(.72,1.16)*(.77+t*.34)*(bush?.72:1.));
            const int tile=((lod!=0 && (!bush || k!=1)) || (k==1 && !hanging && !fir && !bush))?crown:h.tile;
            out.Spray(at-axis*.026,axis*size,width*(size*.64),n,shade,tile);
            // Cross the spray with a folded fan so edge-on leaves do
            // not collapse to disconnected stripes in the middle LOD.
            const Vec3 fan=Cross(axis,width).Normalized();
            if (lod==0) out.Spray(at,axis*(size*.92),fan*(size*.51),n,shade*.94,h.tile);
            else out.Spray(at-axis*.090,(axis+up*(hanging?-.19:.29))*size,fan*(size*.60),
                           n+fan*.24,shade*.87,h.tile);
        }
        if (lod==1 && !fir) {
            const Vec3 center=base+(tip-base)*(bush?.50:.67);
            out.Spray(center-up*.13,up*.34+d*.105,side*.174,d*.44+up*.86,h.leaf*(.59+t*.28),crown);

        }
    }
    out.Fit();
    return out;
}

inline Surface Plants(const std::string& part, int lod) {
    Surface out;
    if (lod<0 || lod>2) return out;
    std::uint32_t seed=748u;
    for (char c:part) seed=seed*31u+static_cast<unsigned char>(c);
    Random rng{seed};
    const auto choose=[&](int a,int b,int c){return lod==0?a:lod==1?b:c;};
    const Vec3 straw{.506,.343,.128}, dry{.313,.219,.089}, olive{.196,.214,.075};
    const bool tall=part.find("clutter_tall")==0, wheat=part=="clutter_wheat";
    const bool grass=tall || part.find("clutter_grass")==0;
    const bool reed=part=="clutter_reed";
    const bool maize=part.find("clutter_maize")==0, sun=part.find("clutter_sunflower")==0;
    if (grass || reed || wheat) {
        // Root positions fill a disk. Upper sections fold downwind in a
        // common direction, with the younger blades remaining upright.
        const int count=grass?choose(76,32,13):wheat?choose(24,14,7):choose(13,8,4);
        const Vec3 breeze=rng.Around()*(wheat?.066:.088);
        for (int i=0;i<count;++i) {
            const double r=std::sqrt(rng.Unit());
            const Vec3 dir=rng.Around(), cross=rng.Around(), bend=rng.Around();
            const Vec3 a=wheat?Vec3{rng.Range(-.47,.47),rng.Range(-.32,.32),0.}:dir*(r*(grass?.453:.417));
            const double height=grass?rng.Range(.29,1.)*(1.-r*.16):rng.Range(.69,.99);
            // Long flowering culms rise above a lower, spreading mat.
            const Vec3 lean=breeze*(grass?.66:1.)+dir*(grass?.068*r:.048)+bend*rng.Range(.01,grass?.125:.1);
            const Vec3 middle=a+up*(height*.61)+lean*.29+bend*(grass?.027:0.);
            const Vec3 b=a+up*height+lean;
            const double radius=(lod==0?.009:lod==1?.017:.034)*(reed?1.1:.88)*rng.Range(.56,1.28);
            const double value=rng.Range(.56,1.02);
            const Vec3 colour=grass?Vec3{.63,.444,.289}*value:(wheat?straw:olive)*value;
            out.Blade(a,middle,b,cross*radius,colour,grass?.15:.26,lod>=1);
            if ((tall && i%6==0) || !grass) {
                const Vec3 spike=wheat?b+up*.128+lean*.16:b+up*.181+lean*.34;
                const Vec3 ripe=wheat?Vec3{.72,.51,.2}:(tall?Vec3{.98,.72,.53}:straw);
                out.Blade(b-up*.08,b,spike,cross*(radius*1.23),ripe,.69,lod>0);
                if (lod==0) for (int j=0;j<5;++j) {
                    const Vec3 from=b+(spike-b)*(.145*j);
                    const Vec3 side=rng.Around()*(wheat?.021:.057);
                    out.Blade(from,from+side*.5,from+side+up*.066,cross*.006,ripe,.61,true);
                }
                if (!grass && lod<2) {
                    const Vec3 tip=middle+dir*.27+up*(reed?.06:.17);
                    out.Blade(a+up*.19,middle+dir*.13,tip,bend*.024,colour);
                }
            }
        }
        // Young shoots and bent last-season blades hug the outside
        // of the tuft. No extra instances or triangles at distance.
        if (grass && lod<2) {
            const int shoots=lod==0?(tall?30:62):17;
            for (int j=0;j<shoots;++j) {
                const Vec3 dir=rng.Around(), side=Cross(up,dir);
                const Vec3 root=dir*rng.Range(.30,.478);
                const Vec3 tip=root+dir*rng.Range(.025,.105)+up*rng.Range(.13,.42);
                out.Blade(root,{},tip,side*rng.Range(.009,.025),Vec3{.52,.411,.19}*rng.Range(.61,.98),.17,true);
            }
        }
    } else if (part=="clutter_straw" || part=="clutter_swath" || part=="clutter_stalk") {
        const bool cut=part=="clutter_straw";
        const int count=cut?choose(27,13,7):choose(54,21,9);
        for (int i=0;i<count;++i) {
            const Vec3 a{rng.Range(-.45,.45),rng.Range(-.34,.34),0.};
            const Vec3 b=cut?a+up*rng.Range(.33,1.)+rng.Around()*.11:
                Vec3{std::clamp(a.x+rng.Range(-.35,.35),-.5,.5),a.y+rng.Range(-.073,.073),rng.Range(.37,1.)};
            const Vec3 colour=straw*rng.Range(.49,1.18);
            const Vec3 w=rng.Around()*((cut?.019:.006)*(lod+1));
            out.Blade(a,(a+b)*.5+up*(cut?0.:.36),b,w,colour,cut?.34:.6,lod>0);
        }
    } else if (maize || sun) {
        const bool bloom=sun && part.find("_bloom")!=std::string::npos;
        const Vec3 leaf=bloom?Vec3{.078,.184,.054}:dry;
        const Vec3 top=up*.9+rng.Around()*(sun?.104:.04);
        out.Limb({},top,sun?.024:.028,.009,choose(6,4,3),leaf,false);
        const int count=choose(12,9,5);
        for (int i=0;i<count;++i) {
            const double t=(i+.56)/count;
            const double a=i*(sun?2.4:3.11)+rng.Range(-.46,.46);
            const Vec3 d=Radial(a), v=Radial(a+tau*.25);
            const Vec3 start=top*(.08+t*(sun?.69:.85));
            const Vec3 end=start+d*rng.Range(.25,.48)+up*((sun?-.12:-.05)+t*.17);
            const Vec3 mid=(start+end)*.5+up*(sun?.04:.119);
            const Vec3 shade=leaf*rng.Range(.44,1.16);
            if (lod>0) {
                out.Blade(start,mid,end,v*(sun?.093:.053),shade,.44,lod==2);
                continue;
            }
            // Curving, narrowing leaves with a raised midrib, twisted
            // flanks and a shaded underside. Only on the nearest plant.
            const double lift=rng.Range(.65,1.25)*(sun?.057:.12);
            for (int k=0;k<=5;++k) {
                const double x=k*.2;
                const Vec3 axis=start+(end-start)*x+up*(4.*x*(1.-x)*lift);
                const double width=(sun?.102:.051)*std::pow(std::sin(.17+x*2.966),.73);
                const Vec3 across=(v+up*(.24*std::sin(6.*x+a)))*width;
                const Vec3 normal=(up*.68+d*(x-.5)).Normalized();
                const Vec3 light=shade*(.33+.67*std::sin(.97*x+.21));
                const auto l=out.Vertex(axis-across,normal-v*.46,light*.76);
                out.Vertex(axis+up*(width*.14),normal,light*1.31);
                out.Vertex(axis+across,normal+v*.46,light);
                if (k==0) continue;
                for (auto m:{l,l+1}) {
                    out.Face(m-3,m-2,m,true);
                    out.Face(m,m-2,m+1,true);
                }
            }
        }
        if (maize) {
            for (int i=0;i<choose(9,5,2);++i) {
                const Vec3 end=top+up*rng.Range(.055,.10)+rng.Around()*rng.Range(.03,.149);
                out.Blade(top-up*.04,top,end,rng.Around()*.013,straw,.62,true);
            }
            if (lod==0) out.Limb(top*.43,top*.54+Vec3{.057,0.,0.},.048,.024,6,straw,false);
        } else {
            const auto face=Radial(rng.Range(-.63,.63));
            const auto side=Cross(up,face);
            const double tilt=bloom?rng.Range(-.32,.18):rng.Range(.48,1.12);
            const auto head=top+face*.08-up*(tilt*.035);
            const auto normal=(face-up*tilt).Normalized();
            const auto vertical=up*(.049*std::cos(tilt))+face*(.109*std::sin(tilt));
            const int n=choose(18,10,5);
            out.Limb(top,head,.022,.035,choose(5,4,3),leaf,false);
            const auto edge=[&](double angle){return vertical*std::sin(angle)+side*(.105*std::cos(angle));};
            for (int k=0;k<n;++k) {
                const double a=tau*k/n;
                const auto brown=Vec3{.118,.059,.021}*rng.Range(.62,1.21);
                const auto i=out.Vertex(head+face*.016,normal,brown*.4);
                out.Vertex(head+edge(a),normal+edge(a)*3.,brown);
                out.Vertex(head+edge(a+tau/n),normal+edge(a+tau/n)*3.,brown);
                out.Face(i,i+1,i+2,true);
                if (bloom && lod<2) {
                    const auto r=edge(a);
                    const auto petal=Vec3{1.,rng.Range(.44,.66),.019};
                    out.Blade(head+r*.91,head+r*1.33+face*.019,head+r*rng.Range(1.52,1.84),
                              edge(a+tau*.25)*(lod==0?.25:.46),petal,.89,lod>0);
                }
            }
        }
    } else if (part=="clutter_fern") {
        for (int i=0;i<choose(8,6,4);++i) {
            const Vec3 d=Radial(i*2.4), side=Cross(d,up);
            const Vec3 mid=d*.21+up*rng.Range(.62,.94);
            const Vec3 tip=d*.5+up*rng.Range(.36,.69);
            out.Blade({},mid,tip,side*(lod==0?.016:.057),olive);
            if (lod<2) for (int j=1;j<=choose(8,4,2);++j) {
                const double t=double(j)/(choose(8,4,2)+1);
                const Vec3 p=t<.5?mid*(2*t):mid+(tip-mid)*(2*t-1.);
                for (double sign:{-1.,1.}) {
                    const Vec3 end=p+side*(sign*(.118-.065*t))+d*.065+up*(.15-.29*t);
                    out.Blade(p,p,end,d*.021,olive*rng.Range(.57,1.22),.63,true);
                }
            }
        }
    } else if (part=="clutter_litter") {
        // Folded dead leaves with a raised midrib, independently curled
        // edges and dark undersides. Fewer, broader leaves at distance.
        for (int i=0;i<choose(28,14,6);++i) {
            const Vec3 p=rng.Around()*(.432*std::sqrt(rng.Unit()));
            const Vec3 d=rng.Around(),side=Cross(up,d);
            const double size=rng.Range(.071,.158)*(1.+lod*.16);
            const Vec3 colour=(i%3==0?Vec3{.226,.128,.038}:i%3==1?
                               Vec3{.153,.059,.018}:Vec3{.089,.064,.026})*rng.Range(.51,1.19);
            if (lod==2) {
                out.Blade(p,p+d*size*.6+up*.36,p+d*size+up*.21,side*.058,colour,.47,true);
                continue;
            }
            const Vec3 centre=p+d*(size*.47)+up*rng.Range(.25,.59);
            const Vec3 tip=p+d*size+up*rng.Range(.15,.68);
            const auto a=out.Vertex(p,up,colour*.38);
            const auto b=out.Vertex(tip,up,colour);
            const auto c=out.Vertex(centre,up,colour*.89);
            for (int sign:{-1,1}) {
                const Vec3 normal=up+side*(sign*.42);
                const auto edge=out.Vertex(centre+side*(sign*size*rng.Range(.26,.43))+up*rng.Range(-.13,.21),
                                           normal,colour*(sign<0?.58:.78));
                out.Face(a,c,edge,true);
                out.Face(c,b,edge,true);
            }
        }
        if (lod<2) for (int j=0;j<choose(3,1,0);++j) {
            // Broken twig, side spur and exposed light fracture.
            const Vec3 d=rng.Around(),side=Cross(up,d),wood{.082,.047,.021};
            const Vec3 a=rng.Around()*.19+up*.13;
            const Vec3 b=a+d*.158+up*.41, c=b+d*.137+side*.031-up*.35;
            out.Blade(a,b,c,side*.007,wood,.58);
            out.Blade(b,b+side*.035,b+d*.043+side*.084-up*.32,d*.005,wood,.69,true);
            out.Blade(c,c+d*.007,c+d*.014+up*.04,side*.006,wood*2.,.82,true);
        }
    } else if (part=="clutter_herb") {
        for (int i=0;i<choose(5,3,2);++i) {
            const Vec3 d=rng.Around(), tip=d*rng.Range(.08,.29)+up*rng.Range(.6,1.);
            out.Blade({},tip*.51,tip,d*.018,olive,.5,true);
            for (int j=0;j<choose(7,4,2);++j) {
                const Vec3 petal=Radial(j*2.4);
                out.Blade(tip,tip+petal*.045,tip+petal*.081+up*.02,Cross(petal,up)*.024,
                          i%2==0?Vec3{.71,.629,.46}:Vec3{.298,.172,.13},.77,true);
                if (lod==0) out.Blade(tip*(.074*j),tip*.57,tip*(.074*j+.23)+petal*.18,petal*.042,olive,.48,true);
            }
        }
    }
    if (!out.mesh.Empty()) out.Fit();
    return out;
}

}  // namespace vegetation
}  // namespace scenery
}  // namespace simcore
