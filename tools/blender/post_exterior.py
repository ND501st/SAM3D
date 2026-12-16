"""PU-12M command vehicle body. The BTR-60 portrait and the vehicle trace share one hull builder."""
from math import cos,sin,tau
import numpy as np
import pu12m_trace as T
from portrait_bodies import btr, hand
from field_service import Skin

def build(g):
    m=Skin(g)
    b,r,p,d,i=g.box,g.rod,m.p,m.d,m.i
    edge=g.tint(p,1.29)
    btr(m,post=True)
    # Register the painted BTR body on the traced axles, chines, roof and hull ends.
    station=[-3.807,-2.42,-.85,.95,2.53,3.94]
    target=[T.STERN_X,*T.AXLES_X,T.BOW_X]
    for name,part in g.parts.items():
        v=np.array(part[0])
        if name.startswith('Wheel'):
            j=int(name[-2:])
            a,y,z=part[3]
            s=1 if y>0 else -1
            centre=(T.AXLES_X[j],s*T.TRACK/2,T.TYRE_RADIUS+.012)
            v=(v-[a,y,z])*[T.TYRE_RADIUS/.65,.838,T.TYRE_RADIUS/.65]+centre
            part[3]=centre
        else:
            v[:,0]=np.interp(v[:,0],station,target)
            v[:,1]*=T.WIDTH/2.8
            v[:,2]=np.interp(v[:,2],[0,.52,.667,1.447,2.416,3],[0,T.CLEARANCE,.562,1.354,T.ROOF_Z,2.62])
        part[0][:]=list(map(tuple,v))
    g.use()
    z=T.ROOF_Z
    # Broken bow line and return at the lower corners, visible in both front and side photos.
    # Bring the forward-most rows of the hull onto the sloping face before fitting the lip.
    pts=g.parts['Hull'][0]
    pts[:]=[(min(u,3.045+.854*(h-.793)) if u>2.8 and h<1.55 else u,v,h) for u,v,h in pts]
    b(3.38,0,1.24,.983,1.32,.081,d,.04,rot=-.855)
    b(3.406,0,1.278,.926,1.303,.082,p,.036,rot=-.855)
    b(3.692,0,1.633,.078,1.319,.07,edge,.019,rot=-.855)
    for side in (-1,1):
        b(3.563,.321*side,1.411,.364,.499,.088,d,.018,rot=-.855)
        b(3.583,.321*side,1.428,.319,.459,.077,p,.025,rot=-.855)
        b(3.285,.327*side,1.111,.105,.171,.065,i,.012,rot=-.855)
        b(3.426,.61*side,1.232,.962,.034,.041,edge,.011,rot=-.855)
        if m.mid:
            # Mirror, thin guard hoop, one clipped amber marker and the side rail.
            m.pipe([(3.052,.976*side,1.488),(3.062,1.098*side,1.684),
                    (3.038,1.094*side,1.974),(3.028,1.055*side,2.024),
                    (3.028,.967*side,2.024),(3.022,.932*side,1.832)],.014,d)
            r((3.076,1.056*side,1.719),(3.158,1.056*side,1.719),.064,d,16)
            r((3.154,1.056*side,1.719),(3.178,1.056*side,1.719),.056,g.rgb('b66f26'),16)
            m.pipe([(.361,1.352*side,1.442),(1.734,1.352*side,1.442),
                    (2.244,1.332*side,1.456),(2.477,1.184*side,1.47)],.019,d)
            for j in range(3):
                b(2.37,(.244+.245*j)*side,2.009,.126,.158,.073,d,.013)
                b(2.439,(.244+.245*j)*side,2.018,.022,.124,.037,g.glass)
    # Broad folded rear covers frame the dark recess in the straight rear photograph.
    b(-3.305,0,1.106,.236,2.117,.554,p,.073)
    r((-3.327,0,.928),(-3.456,0,.928),.395,d,44)
    r((-3.455,0,.928),(-3.462,0,.928),.361,g.rgb('201f1c'),44)
    for side in (-1,1):
        outline=[(.017,1.315),(.307,1.446),(.449,1.492),(.616,1.487),(.733,1.422),
                 (.818,1.30),(.856,1.156),(.843,1.063),(.532,1.148),(.161,1.263)]
        for scale,off,c in [(1,.008,d),(.966,.028,p),(.844,.039,edge),(.791,.051,p)]:
            m.sweep([[(-3.425-dx,side*(.435+(u-.435)*scale),1.303+(h-1.303)*scale)
                      for u,h in outline] for dx in (off-.016,off+.006)],c)
        r((-3.444,.932*side,1.255),(-3.465,.932*side,1.255),.097,d,20)
        r((-3.462,.932*side,1.255),(-3.477,.932*side,1.255),.073,g.red,20)
        if m.mid:
            if side>0:
                for h in (.76,.959,1.085):b(-3.471,0,h,.023,.625,.02,d)
            for k in range(6):
                a=side*(k+.5)*.4
                r((-3.459,.376*sin(a),.928-.376*cos(a)),(-3.475,.376*sin(a),.928-.376*cos(a)),.013,edge,8)
            m.pipe([(-3.306,.925*side,1.326),(-3.391,.996*side,1.448),
                    (-3.361,1.092*side,1.516),(-3.215,1.116*side,1.561)],.021,d)
    r((-3.464,0,1.328),(-3.49,0,1.328),.069,d,24)
    # Roof deck, pressed covers, hinges and low lip under the rear screens.
    for x,y,w,h in T.ROOF_HATCHES:
        b(x,y,z+.016,w,h,.052,d,.048)
        b(x,y,z+.052,w-.05,h-.05,.043,p,.046)
        if m.mid:
            hand(m,x,y,z+.078,.183,1,.036)
            for j in (-1,1):b(x-.48*w,y+j*.29*h,z+.076,.058,.087,.04,edge,.008)
    for a,x,y,w in T.ENGINE_GRILLES:
        b((a+x)/2,y,z+.018,x-a,2*w+.079,.058,d,.022)
        b((a+x)/2,y,z+.049,x-a-.05,2*w,.025,i,.016)
        for j in range(15 if m.mid else 7):
            n=15 if m.mid else 7
            b(a+(.5+j)*(x-a)/n,y,z+.073,(x-a)/n*.63,2*w-.013,.031,p,.006,rot=.22)
        if m.mid:
            for u in (-1,1):b((a+x)/2,y+u*w,z+.084,x-a,.023,.039,edge,.006)
    g.disc(-.456,.268,z+.012,.45,.027,d,40)
    g.disc(-.456,.268,z+.032,.425,.019,p,40)
    # The box and two flat stowage panels follow the asymmetric side silhouette.
    x=.60
    b(x,.536,z+.242,.582,.72,.508,d,.043)
    b(x,.54,z+.273,.56,.729,.532,p,.035)
    b(x,.536,z+.555,.617,.767,.061,edge,.03)
    x=-.29
    b(x,-1.261,1.936,1.151,.408,.563,p,.033)
    for j in range(2):
        h=1.807+.268*j
        m.pad((x,-1.456,h),1.112,.251,.019,d,(0,-1,0))
        m.pad((x,-1.474,h),1.08,.216,.018,p,(0,-1,0))
        if m.mid:
            for t in (-.393,.393):b(x+t,-1.505,h+.08,.049,.025,.092,edge,.008)
    for s in (-1,1):
        # Rear flank covers, straps, gutters, grab points and steps.
        for j in range(2):
            u=-1.244-.384*j
            b(u,s*1.234,1.865,.375,.289,.41,d,.028)
            b(u,s*1.343,1.874,.339,.102,.369,p,.022)
            if m.mid:
                b(u,s*1.403,1.864,.035,.022,.374,edge,.006)
                b(u,s*1.416,1.883,.061,.026,.064,d,.006)
        for u in (-1.52,0,1.52):
            m.pipe([(u+dx,1.415*s,h) for dx,h in [(-.155,1.342),(-.094,1.04),(-.065,1.013),
                      (.065,1.013),(.094,1.04),(.155,1.342)]],.016,d)
        if m.mid:
            for u in (.82,1.64):
                m.pipe([(u+dx,s*y,h) for dx,y,h in [(-.243,1.27,1.68),(-.186,1.349,1.738),
                          (.156,1.349,1.738),(.213,1.27,1.68)]],.015,edge)
            for j in range(23):
                q=-2.536+.224*j
                r((q,s*1.369,1.409),(q,s*1.414,1.407),.012,d,7)
        for j in range(6):
            b(-2.523-.077*j,s*.478,2.067-.061*j,.107,.79,.041,d,.01,rot=-.634)
        b(-3.184,s*.69,1.489,.188,.599,.143,i,.022,rot=-.49)
    # Stowed mast base. Unreal already owns the visible moving sections.
    mx,my=T.MAST_X,T.MAST_Y
    for h,rad,thick,c in [(z+.072,.218,.166,d),(z+.176,.138,.094,p),(z+.258,.121,.106,edge)]:
        g.disc(mx,my,h,rad,thick,c,32)
    r((mx,my,z+.076),(mx,my,T.MAST_BASE_TOP_Z),.079,p,32)
    for j in range(7):g.disc(mx,my,z+.344+j*.131,.091,.038,d,24)
    for s in (-1,1):
        r((mx+.26*s,my,z+.018),(mx+.062*s,my,z+.536),.026,d,10)
    r((mx,my-.09,z+.412),(mx,my-.135,z+.412),.151,d,32)
    r((mx,my-.132,z+.412),(mx,my-.145,z+.412),.12,p,32)
    for u,v in T.WHIPS:
        g.disc(u,v,z+.067,.066,.156,d,16)
        r((u,v,z+.13),(u-.131,v,z+1.34),.013,i,8,.006)
    # Blender and GLB get a closed animation, with all nested pieces sharing one extension curve.
    if not g.lod:
        for j,(rad,length) in enumerate(T.MAST_SECTIONS[1:],1):
            top=T.mast_section_tops(0)[j]
            g.use('Lift_%02d'%j,(mx,my,top),'Lift')
            r((mx,my,top-length),(mx,my,top),rad,edge,22)
            g.disc(mx,my,top-.014,rad+.006,.028,d,24)
        g.use()
