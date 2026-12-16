"""Original unarmed transport bodies, dimensions in metres. See GROUND_FLEET.md."""
from math import pi,tau,sin,cos,radians
from mathutils import Vector

class Sections:
    def __init__(self,g):
        self.g=g

    def sweep(self,rows,c):
        v=list(map(Vector,rows[0]))
        normal=sum((a.cross(b) for a,b in zip(v,v[1:]+v[:1])),Vector())
        if normal.dot(Vector(rows[-1][0])-v[0])<0:
            rows=[r[::-1] for r in rows]
        self.g.loft(rows,c)

    def rolled(self,path,r):
        result=[]
        for i,p in enumerate(path):
            a=Vector(p)
            l=Vector(path[i-1])-a
            h=Vector(path[(i+1)%len(path)])-a
            radius=min(r,l.length*.45,h.length*.45)
            count=(5,2,1)[self.g.lod]
            for j in range(count+1):
                t=j/count
                result.append(tuple(a+radius*(l.normalized()*(1-t)**2+h.normalized()*t*t)))
        return result

    def cross(self,x,z,w,h,r):
        return [(x,y,u) for y,u in self.rolled([(-w,z-h),(w,z-h),(w,z+h),(-w,z+h)],r)]

    def pipe(self,pts,r,c,n=10,loop=False):
        for a,b in zip(pts,pts[1:]+pts[:int(loop)]):
            self.g.rod(a,b,r,c,n)

    def bead(self,x,y,z,r,width,depth,c,n=56,k=12):
        n=max(12,n//(1+self.g.lod))
        k=max(5,k//(1+self.g.lod))
        pts=[]
        for i in range(n):
            t=tau*i/n
            for j in range(k):
                u=tau*j/k
                a=r+depth*cos(u)
                pts.append((x+a*cos(t),y+width*sin(u),z+a*sin(t)))
        self.g.solid(pts,[(i*k+j,i*k+(j+1)%k,((i+1)*k+(j+1)%k)%len(pts),((i+1)*k+j)%len(pts))
                          for i in range(n) for j in range(k)],c)

def motorcycle(g):
    # Axis spacing from the 1400 mm motorcycle specification. Profile from
    # Bobowa #2, fender arc, tank shoulder and saddle depth from #1 and #3.
    m=Sections(g)
    box,rod=g.box,g.rod
    p,d,black,rubber,steel,metal=g.paint,g.shade,g.rgb('171a17'),g.rubber,g.iron,g.rgb('9f9e96')
    fine=g.lod==0
    mid=g.lod<2
    z=.338
    rear,front=-.700,.700
    for i,x in enumerate([rear,front]):
        g.use('Wheel_%02d'%i,(x,0,z),'Y')
        m.bead(x,0,z,.288,.054,.05,rubber,68,18)
        m.bead(x,0,z,.241,.034,.013,metal)
        rod((x,-.077,z),(x,.077,z),.073,steel,36)
        rod((x,-.098,z),(x,.098,z),.023,metal,20)
        if fine:
            for j in range(68):
                for s in g.sides:
                    t=tau*(j+s*.24)/68
                    box(x+.332*sin(t),s*.021,z+.332*cos(t),.019,.041,.012,rubber,.004,rot=t)
        for s in g.sides:
            rod((x,s*.056,z),(x,s*.064,z),.086,d,32)
            count=[20,14,8][g.lod]
            for k in range(count):
                a=tau*k/count
                b=a+(.43 if k%2 else -.43)
                rod((x+.073*sin(a),s*.056,z+.073*cos(a)),
                    (x+.248*sin(b),s*.012,z+.248*cos(b)),.0026 if fine else .0036,metal,6)
            if fine:
                m.bead(x,s*.037,z,.262,.004,.004,black)
                m.bead(x,s*.029,z,.246,.004,.005,metal)
        g.use()
        # A sheet section returns under both lips along a continuous mudguard.
        arc=[]
        steps=[45,20,10][g.lod]
        for k in range(steps+1):
            t=radians((-99+146*k/steps) if not i else (-77+136*k/steps))
            section=[(-.076,.344),(-.075,.369),(-.063,.389),(-.041,.399),(0,.403),(.041,.399),
                    (.063,.389),(.075,.369),(.076,.344),(.067,.345),(.057,.375),(.035,.389),
                    (0,.393),(-.035,.389),(-.057,.375),(-.067,.345)]
            arc.append([(x+r*sin(t),y,z+r*cos(t)) for y,r in section])
        m.sweep(arc,p)
        for s in g.sides:
            for k in (4,steps-5):
                rod((x,s*.079,z),arc[k][0 if s<0 else 8],.007,steel)
            if mid:m.pipe([a[0 if s<0 else 8] for a in arc],.005,d)
    for s in g.sides:
        y=.089*s
        rod((.700,y,.338),(.558,y,.718),.025,metal,18)
        rod((.568,y,.688),(.442,y,.997),.049,p,24,.037)
        rod((-.7,y,.338),(-.70,y,.555),.038,p,18)
        rod((-.7,y,.222),(-.70,y,.39),.022,metal,14)
        m.pipe([(-.7,y,.295),(-.535,y,.197),(.18,y,.19),(.296,y,.268),(.46,y,.866)],.026,steel)
        m.pipe([(-.7,y,.536),(-.134,y,.579),(.459,y,.866)],.022,black)
        rod((-.32,y,.22),(-.14,y,.59),.019,steel)
    # Teardrop tank and scalloped knee pads.
    segments=[(-.135,.653,.037,.02),(-.099,.675,.102,.054),(-.035,.699,.145,.086),
              (.144,.768,.192,.15),(.257,.795,.194,.166),(.352,.809,.177,.146),
              (.409,.818,.119,.101),(.433,.817,.052,.061)]
    count=[32,16,10][g.lod]
    def oval(x,y,z,w,h):
        return [(x,y+w*cos(tau*i/count),z+h*sin(tau*i/count)) for i in range(count)]
    m.sweep([oval(x,0,a,w,h) for x,a,w,h in segments],p)
    g.disc(.222,0,.964,.044,.026,metal,24)
    for s in g.sides:
        m.sweep([oval(x,s*y,a,.023,h) for x,y,a,h in
                 [(.018,.156,.707,.02),(.052,.168,.714,.042),(.139,.179,.738,.068),
                  (.198,.188,.754,.059),(.219,.185,.758,.026)]],rubber)
    # Separate sprung saddle and luggage grid.
    m.sweep([oval(x,0,a,w,h) for x,a,w,h in [(-.508,.814,.097,.012),(-.471,.806,.156,.036),
             (-.368,.781,.168,.036),(-.246,.765,.128,.033),(-.162,.751,.061,.026),(-.121,.731,.033,.016)]],rubber)
    for s in g.sides:
        rod((-.19,0,.568),(-.196,s*.06,.731),.016,black)
        rod((-.425,s*.093,.565),(-.380,s*.093,.75),.017,steel)
        if fine:
            m.pipe([(-.425+.045*t/76+.027*cos(t*.66),s*.093+.027*sin(t*.66),.574+t*.0023)
                    for t in range(77)],.005,metal,6)
        m.pipe([(-.57,s*.107,.55),(-.55,s*.107,.759),(-.846,s*.107,.759),(-.727,s*.107,.543)],.013,black)
        rod((-.7,s*.106,.497),(-.70,s*.104,.758),.011,steel)
    for j in range(6):
        rod((-.826+.052*j,-.11,.759),(-.826+.052*j,.11,.759),.01,steel)
    # Castings, opposed finned cylinders and paired exhausts.
    m.sweep([oval(x,0,h,w,r) for x,h,w,r in [(-.34,.389,.054,.064),(-.268,.387,.11,.125),
             (-.064,.389,.144,.15),(.093,.409,.142,.201),(.217,.405,.129,.175),(.252,.414,.1,.125)]],metal)
    box(.078,0,.253,.326,.205,.129,steel,.046)
    for s in g.sides:
        rod((.106,s*.088,.408),(.106,s*.339,.408),.117,steel,32)
        for j in range(10 if mid else 4):
            y=s*(.131+j*(.019 if mid else .047))
            rod((.106,y,.408),(.106,y+s*.008,.408),.138,metal,28)
        rod((.106,.305*s,.408),(.106,.351*s,.408),.122,metal,32,.104)
        if mid:
            for j in range(-3,4):
                box(.106,.352*s,.412+j*.026,.177-abs(j)*.016,.013,.009,steel,.004)
            for t in range(6):
                a=t*tau/6
                rod((.106+.093*cos(a),.344*s,.408+.093*sin(a)),(.106+.093*cos(a),.363*s,.408+.093*sin(a)),.009,black,6)
        m.pipe([(.191,.251*s,.412),(.262,.251*s,.403),(.285,.251*s,.36),(.285,.251*s,.275),
                (.258,.246*s,.208),(.206,.241*s,.172),(-.15,.224*s,.172)],.024,metal,16)
        rod((-.12,.224*s,.172),(-.795,.218*s,.172),.041,metal,24)
        rod((-.793,.218*s,.172),(-.872,.218*s,.181),.041,steel,24,.023)
        rod((-.2,s*.105,.238),(-.2,s*.36,.238),.021,rubber)
        rail=[(.452,0,.969),(.426,s*.157,1.044),(.378,s*.292,1.062),(.245,s*.448,1.044)]
        m.pipe(rail,.014,metal,14)
        rod(rail[2],rail[3],.023,black,14)
        if mid:
            rod((.398,s*.272,1.051),(.307,s*.436,1.09),.008,metal)
            m.pipe([rail[2],(.498,s*.202,.935),(.561,s*.183,.771),(.587,s*.141,.55),(.696,s*.11,.35)],.004,black,6)
    rod((.483,-.094,.915),(.483,.094,.915),.041,black)
    rod((.453,0,.93),(.608,0,.93),.063,p,32,.113)
    rod((.606,0,.93),(.654,0,.93),.113,metal,32,.109)
    rod((.653,0,.93),(.679,0,.93),.098,g.lamp,32,.083)
    box(-1.104,0,.398,.051,.099,.072,g.red,.02)
    if mid:
        box(-.333,0,.429,.188,.222,.19,d,.021)
        box(-.333,0,.513,.205,.239,.036,steel,.01)
        for s in g.sides:
            box(-.33,s*.116,.426,.031,.015,.178,black)
            rod((-.066,.149*s,.506),(-.077,.21*s,.506),.052,steel,24)
            m.pipe([(-.102,.074*s,.52),(-.077,.194*s,.512),(.082,.212*s,.499)],.029,steel,14)
            m.pipe([(.145,.039*s,.676),(.102,.148*s,.646),(-.058,.202*s,.551),(-.07,.204*s,.528)],.008,black)
            rod((.029,.303*s,.418),(.025,.343*s,.419),.019,metal,12)
            for i in range(6):
                rod((-.202,(.236+.019*i)*s,.24),(-.202,(.245+.019*i)*s,.24),.026,black,12)
        for i in range(-7,8):
            k=(.081**2-(i*.011)**2)**.5
            rod((.679,i*.011,.93-k),(.679,i*.011,.93+k),.0017,metal,5)
        g.disc(.509,0,1.018,.059,.033,steel)
        g.disc(.509,0,1.037,.051,.008,black)
        rod((.49,-.025,1.042),(.525,.006,1.042),.002,g.chalk,6)
        rod((-.242,.15,.333),(-.624,.127,.338),.023,steel,18)
        rod((-.158,.131,.301),(-.41,.17,.191),.016,steel,12)


def cargo(g, cab_only=False, locker_shift=0):
    # Soft-covered cargo Ural. Wheel centres are 3525 + 1400 mm apart.
    # The bed is 3890 x 2430. Sheet metal and canopy follow the photographs.
    m=Sections(g)
    p,shade,black,rubber,steel,metal,glass=g.paint,g.shade,g.rgb('181916'),g.rubber,g.iron,g.edge,g.glass
    box,rod=g.box,g.rod
    fine=g.lod==0
    mid=g.lod<2
    axles=[-2.529,-1.129,2.396]
    for i,x in enumerate(axles):
        rod((x,-1,.607),(x,1,.607),.084,steel,24)
        rod((x,-.18,.607),(x,.14,.607),.195,steel,28,.167)
        for s in g.sides:
            if not fine:
                g.wheel(x,s,.607,.594,.395,s,False,i)
            else:
                g.use('Wheel_%s_%02d'%('L' if s>0 else 'R',i),(x,s,.607),'Y')
                def hub(u,v,r,c,n=44,dr=0,dx=0,dz=0):
                    rod((x+dx,s*(1+u),.607+dz),(x+dx,s*(1+v),.607+dz),r,c,n,r+dr)
                path=[(-.16,.275),(-.197,.346),(-.208,.431),(-.185,.506),(-.133,.567),
                      (0,.578),(.133,.567),(.185,.506),(.208,.431),(.197,.346),(.16,.275)]
                m.sweep([[(x+r*cos(j*tau/56),s+y,.607+r*sin(j*tau/56)) for j in range(56)]
                         for y,r in path],rubber)
                for j in range(30):
                    for k in g.sides:
                        t=tau*(j+.15*k)/30
                        a=Vector((cos(t),0,-sin(t)))
                        b=Vector((sin(t),0,cos(t)))
                        # Swept diagonal tread with a step at the shoulder.
                        track=[(-.047,.001),(.015,.001),(.078,.108),(.056,.181),(-.005,.181),(.014,.107)]
                        m.sweep([[tuple(Vector((x,s+k*v,.607))+a*(k*u)+b*(r-max(0,v-.12)*1.09))
                                  for u,v in track] for r in (.551,.606)],rubber)
                hub(-.154,.15,.291,steel)
                hub(.148,.171,.265,black)
                hub(.16,.194,.208,shade,44,-.031)
                hub(.188,.217,.122,steel)
                hub(.21,.241,.093,shade,22,-.025)
                for r,u,h,c in [(.282,.164,.019,shade),(.247,.17,.011,metal),(.312,.184,.007,rubber),(.414,.207,.006,rubber)]:
                    m.bead(x,s*(1+u),.607,r,h,h,c,48,7)
                for j in range(10):
                    a=j*tau/10
                    hub(.185,.216,.017,metal,6,0,.153*cos(a),.153*sin(a))
                    hub(.164,.192,.01,metal,6,0,.253*cos(a+.14),.253*sin(a+.14))
                g.use()
            if mid:
                for k in range(4):
                    box(x,s*.532,.737+.024*k,.839+.076*k,.113,.026,steel,.012)
                rod((x-.213,.687*s,.613),(x+.042,.655*s,1.079),.044,shade)
    for s in g.sides:
        box(-.02,s*.46,.998,7.04,.152,.269,steel,.016)
        box(locker_shift-.08,s*.913,.974,1.113,.504,.547,shade,.058)
        for x in (-.428,.285):
            box(x+locker_shift,s*.918,.973,.039,.521,.564,steel,.019)
        box(-2.998,s*1,1.262,1.02,.491,.082,p,.034)
        box(-3.239,s*.984,.917,.062,.479,.664,rubber,.022,rot=.086)
    box(0,0,1.096,6.755,1.028,.206,shade,.067)
    # Roof, cowl, rear wall, sills. The windscreen is split with angled corner returns.
    cab=[(.663,1.102),(.656,2.412),(.72,2.537),(.845,2.622),(1.676,2.619),
         (1.858,2.541),(2.048,1.977),(2.044,1.312),(1.78,1.101)]
    m.sweep([[(x,y,z) for x,z in m.rolled(cab,.092)] for y in (-.976,.976)],p)
    m.sweep([m.cross(x,z,w,h,.054) for x,w,z,h in [
        (.602,.857,2.58,.027),(.689,1.002,2.59,.052),(.833,1.045,2.604,.066),
        (1.533,1.043,2.603,.077),(1.784,1.016,2.593,.059),(1.893,.946,2.57,.034)]],p)
    def plate(points,axis,c,r,seal):
        m.sweep([points,[tuple(Vector(u)+Vector(axis)) for u in points]],c)
        if mid:
            m.pipe(points,r,seal,10,True)
    for s in g.sides:
        def wind(y,z):
            return (2.063-(z-1.954)*.335,s*y,z)
        windows=m.rolled([(.023,1.993),(.806,1.993),(.791,2.523),(.023,2.523)],.057)
        plate([wind(y,z) for y,z in windows],(-.013,0,0),glass,.022,rubber)
        plate([wind(.824,1.996),wind(.947,2.016),wind(.944,2.498),wind(.824,2.514)],(-.013,0,0),glass,.02,rubber)
        door=m.rolled([(.787,1.153),(.759,2.514),(1.717,2.518),(1.795,1.891),(1.694,1.502),
                        (1.388,1.158)],.084)
        plate([(x,s*.994,z) for x,z in door],(0,-s*.022,0),p,.01,steel)
        pane=m.rolled([(.852,1.976),(.852,2.478),(1.666,2.478),(1.712,1.976)],.049)
        plate([(x,s*1.009,z) for x,z in pane],(0,-.011*s,0),glass,.023,rubber)
        rod((1.503,s*1.021,1.973),(1.499,s*1.021,2.494),.014,steel)
        box(1.292,s*1.008,1.923,1.056,.044,.033,shade,.014)
        box(.953,s*1.025,1.796,.187,.051,.034,metal,.012)
        # Long front wing and the folded return to the stirrup.
        wing=[(.777,.792),(1.319,.792),(1.381,.817),(1.835,1.471),(1.888,1.514),
              (1.975,1.535),(3.287,1.535),(3.371,1.516),(3.439,1.489)]
        m.sweep([[(x,y*s,z+h) for y,h in [(.517,-.036),(1.178,-.036),(1.242,-.078),
                (1.256,-.067),(1.248,-.011),(1.22,.01),(.517,.01)]] for x,z in wing],p)
        if mid:
            m.pipe([(x,s*1.24,z) for x,z in wing],.012,shade)
            m.pipe([wind(.016,2.0),wind(.539,2.135)],.011,steel)
            rod(wind(.182,2.042),wind(.724,2.162),.015,rubber)
            for i in (.98,1.22):
                rod((i,s*1.162,.796),(i,s*.985,1.179),.019,steel)
            for j in (1.654,1.758):
                rod((j,s*1.021,2.204),(j,s*1.314,2.373),.015,steel)
            box(1.679,s*1.312,2.387,.055,.189,.318,steel,.026)
            box(1.646,s*1.312,2.387,.018,.162,.282,metal,.011)
            rod((1.789,s*1.038,1.639),(1.789,s*1.038,2.053),.021,shade)
            for z in (1.681,1.993):
                box(1.786,1.015*s,z,.061,.079,.072,metal,.014)
    # Nose transition, bonnet crown and vertical radiator guard.
    sections=[(1.914,.817,1.978),(2.08,.807,1.979),(2.609,.743,1.928),
              (3.087,.67,1.842),(3.285,.626,1.797),(3.395,.598,1.741),(3.447,.568,1.667)]
    canopy=[]
    for x,w,h in sections:
        half=[(0,h),(.41*w,h-.011),(.73*w,h-.042),(.9*w,h-.084),(.982*w,h-.13),(w,1.499),
              (.963*w,1.153),(.89*w,1.074),(.764*w,1.055)]
        canopy.append([(x,y,z) for y,z in half]+[(x,-y,z) for y,z in half[:0:-1]])
    m.sweep(canopy,p)
    mouth=m.rolled([(-.485,1.024),(.485,1.024),(.485,1.599),(-.485,1.599)],.106)
    plate([(3.466,y,z) for y,z in mouth],(-.043,0,0),black,.03,shade)
    for j in range(-5,6):
        box(3.503,j*.082,1.303,.042,.018,.559,steel,.005)
    box(3.559,0,.937,.248,2.492,.224,steel,.032)
    box(3.691,0,.937,.019,.451,.129,black,.008)
    if fine:
        for j in range(-3,4):
            box(3.705,j*.056,.942,.013,.033,.07,g.chalk)
    for s in g.sides:
        box(3.349,s*.876,1.337,.111,.513,.293,shade,.063)
        rod((3.399,s*.864,1.334),(3.451,s*.864,1.334),.124,shade,36)
        rod((3.451,s*.864,1.334),(3.471,s*.864,1.334),.094,g.lamp,36,.091)
        rod((3.399,s*1.061,1.356),(3.451,s*1.061,1.356),.045,g.rgb('df8629'),24)
        if mid:
            for j in range(-2,3):
                box(3.487,.864*s+.051*j,1.327,.011,.012,.223,steel)
            for j in (-1,1):
                box(3.49,s*.864,1.328+j*.078,.01,.286,.012,steel)
            for j in range(7):
                x=2.139+j*.135
                y=s*(.788-.129*(x-2.137))
                box(x,y,1.679,.092,.048,.098,shade,.021)
                box(x,y+s*.018,1.685,.072,.034,.063,p,.015)
            m.pipe([(x,.985*s*w,1.766-.09*(x-2)) for x,w,h in sections[1:5]],.013,shade)
            box(3.416,s*.303,.991,.164,.075,.154,shade,.015)
            rod((3.493,s*.303,.987),(3.493,s*.303,1.136),.023,metal,12)
    rod((2.022,-.958,1.459),(2.022,-.958,2.267),.065,shade,20)
    g.disc(2.022,-.958,2.265,.096,.078,steel)
    if cab_only: return
    # Spare, cargo boards, fastening ironwork and a pitched, fabric-covered bed.
    rod((.197,0,1.71),(.569,0,1.71),.594,rubber,52)
    for s in g.sides:
        box(.38,s*.478,1.377,.468,.081,.16,steel)
    deck=-1.73
    box(deck,0,1.369,3.89,2.43,.123,shade,.04)
    for s in g.sides:
        for j in range(4):
            box(deck,s*1.177,1.488+j*.151,3.886,.061,.145,p,.012)
            box(deck+s*1.905,0,1.488+j*.151,.068,2.317,.145,p)
        for j in range(6):
            x=-3.607+j*.752
            box(x,s*1.213,1.727,.083,.067,.654,shade,.016)
            if mid:
                box(x,s*1.241,1.462,.129,.034,.16,steel,.012)
                rod((x-.09,s*1.263,1.456),(x+.09,s*1.263,1.456),.023,metal)
                for z in (1.599,1.829,1.997):
                    rod((x,s*1.236,z),(x,s*1.257,z),.012,metal,7)
        box(-3.584,s*.917,1.186,.196,.371,.168,steel,.028)
        box(-3.686,s*.917,1.187,.022,.286,.103,g.red,.017)
    ribs=[]
    count=[40,15,5][g.lod]
    for i in range(count+1):
        t=i/count
        deflection=.047*sin(t*pi*5)**2
        x=-3.645+t*3.84
        coordinates=[(1.189,1.935),(1.186,2.548),(1.149,2.619),(.833,2.92),(.743,2.958),(.412,2.979)]
        row=[(x,y-deflection,z-deflection+.012*sin(t*43+z*13)) for y,z in coordinates]
        ribs.append(row+[(x,0,2.98-deflection)]+[(x,-y,z) for x,y,z in row[::-1]])
    m.sweep(ribs,g.fabric)
    if mid:
        for i in range(6):
            row=ribs[i*count//5]
            m.pipe(row,.014,g.fabric)
            for s in g.sides:
                x=row[0][0]
                m.pipe([(max(-3.641,x-.162),s*1.175,1.992),(x,s*1.251,1.704),(min(.191,x+.165),s*1.175,1.992)],.009,g.sand)
        for s in g.sides:
            m.pipe([r[0 if s>0 else -1] for r in ribs],.016,g.fabric)
            rod((-3.685,s*.874,1.48),(-3.685,s*.874,2.021),.024,steel)

def tanker(g):
    """Two-axle civilian airfield body. Visual estimate based on the 1965 style."""
    m=Sections(g)
    p,d,steel,rubber,glass,metal=g.paint,g.shade,g.iron,g.rubber,g.glass,g.edge
    dark=g.rgb('191c19')
    box,rod=g.box,g.rod
    fine,mid=not g.lod,g.lod<2
    front,rear=2.425,-1.375
    def wheel(x,y,s,i):
        g.use('Wheel_%s_%02d'%('L' if s>0 else 'R',i),(x,y,.523),'Y')
        def hub(a,b,r,c,n=40,r2=None,dx=0,dz=0):
            rod((x+dx,y+a*s,.523+dz),(x+dx,y+b*s,.523+dz),r,c,n,r2)
        def tyre(c):
            steps=[48,26,16][g.lod]
            m.sweep([[(x+r*cos(k*tau/steps),y+s*(c+u),.523+r*sin(k*tau/steps)) for k in range(steps)]
                     for u,r in [(-.103,.265),(-.133,.338),(-.139,.412),(-.117,.481),
                                 (-.086,.515),(.086,.515),(.117,.481),(.139,.412),(.133,.338),(.103,.265)]],rubber)
            if fine:
                for j in range(44):
                    t=j*tau/44
                    for q in g.sides:
                        box(x+.51*sin(t),y+s*(c+.061*q),.523+.51*cos(t),.047,.098,.026,rubber,.007,rot=t)
        tyre(0)
        if not i:
            tyre(-.295)
            hub(-.41,-.04,.268,steel)
        hub(-.105,.113,.278,steel)
        hub(.109,.123,.247,dark)
        hub(.12,.16 if i else .129,.188,steel,44,.115)
        hub(.124,.193 if i else .153,.096,d,36,.079)
        if mid:
            m.bead(x,y+s*.121,.523,.262,.014,.015,d)
            m.bead(x,y+s*.134,.523,.365,.006,.005,rubber)
            for j in range(8):
                a=j*tau/8
                hub(.126,.166 if i else .144,.013,metal,6,None,.127*cos(a),.127*sin(a))
        g.use()
    for x in (front,rear):
        rod((x,-.943,.523),(x,.943,.523),.072,steel,16)
        rod((x,-.109,.523),(x,.109,.523),.144,steel,20)
    for s in g.sides:
        wheel(front,s*.90,s,1)
        wheel(rear,s*1.02,s,0)
        box(-.18,.398*s,.861,6.423,.133,.223,steel,.014)
        for x in (front,rear):
            box(x,.488*s,.703,1.31,.091,.117,rubber,.018)
        box(.05,s*.771,.775,1.05,.612,.358,d,.073)
        for x in (-.29,.382):
            box(x,s*.778,.766,.052,.629,.379,steel,.025)
        box(1.346,s*.991,.62,.78,.329,.06,steel,.02)
        if mid:
            for y in (.866,.94,1.015,1.09):
                box(1.346,s*y,.651,.708,.02,.011,d,.004)
        for x in (1.01,1.678):
            rod((x,s*1.011,.612),(x,s*.942,1.024),.028,d)
            box(x,s*.751,.898,.073,.526,.073,steel,.007)
    # Tall rounded cab back, narrow door pillars and panoramic glass.
    g.use()
    m.sweep([m.cross(x,1.388,w,h,.18) for x,w,h in [
             (.839,.827,.377),(.889,.971,.455),(.956,1.025,.511),(1.714,1.031,.511),
             (1.934,1.018,.49),(2.02,.979,.453)]],p)
    m.sweep([m.cross(x,2.051,w,h,.072) for x,w,h in [
             (.882,.793,.286),(.931,.921,.299),(1.011,.972,.293),
             (1.732,.973,.288),(1.819,.932,.262)]],p)
    roof=[]
    for z,x,l,w,r in [(2.292,1.449,.557,.985,.16),(2.316,1.459,.616,1.03,.176),
                       (2.352,1.464,.625,1.038,.19),(2.402,1.449,.549,.958,.211),
                       (2.44,1.425,.412,.806,.237),(2.455,1.389,.206,.532,.164)]:
        roof.append([(a,b,z) for a,b in m.rolled([(x+l,w),(x-l,w),(x-l,-w),(x+l,-w)],r)])
    m.sweep(roof,p)
    if mid:m.pipe(roof[1],.015,d,10,True)
    glass_sections=[]
    for j in range(19):
        a=(j-9)/9
        y=.942*a
        x=2.075-.164*a**4
        glass_sections.append([(1.674,y,1.824),(x,y,1.824),(x-.094,y,2.302),(1.674,y,2.302)])
    m.sweep(glass_sections,glass)
    for i in (1,2):
        m.pipe([row[i] for row in glass_sections],.016,rubber)
    for row in [glass_sections[0],glass_sections[-1]]:
        rod(row[1],row[2],.032,p)
    # A pressed steel bonnet tapers down to the wide horizontal radiator.
    profile=[]
    for x,h,w in [(1.897,1.825,.776),(2.075,1.853,.783),(2.426,1.841,.77),
                  (2.815,1.805,.741),(3.078,1.773,.72),(3.196,1.733,.693),
                  (3.262,1.675,.658),(3.28,1.59,.626)]:
        half=[(0,h),(.48*w,h-.012),(.77*w,h-.035),(.9*w,h-.061),(.97*w,h-.09),
              (w,min(h-.123,1.539)),(w*.963,1.108),(w*.836,.965)]
        profile.append([(x,y,z) for y,z in half]+[(x,-y,z) for y,z in half[:0:-1]])
    m.sweep(profile,p)
    for s in g.sides:
        window=m.rolled([(1.044,1.864),(1.704,1.864),(1.704,2.269),(1.047,2.269)],.065)
        pts=[(x,.982*s,z) for x,z in window]
        m.sweep([pts,[(x,y+s*.016,z) for x,y,z in pts]],glass)
        if mid:
            m.pipe([(x,y+s*.017,z) for x,y,z in pts],.015,rubber,9,True)
            rod((1.522,s,1.872),(1.522,s,2.268),.013,d)
            m.pipe([(x,s*1.036,z) for x,z in m.rolled([(.963,.952),(1.732,.952),
                   (1.732,1.795),(.963,1.795)],.049)],.008,steel,8,True)
            box(1.079,1.057*s,1.675,.182,.029,.027,metal,.009)
            m.pipe([(1.762,s*1.026,1.602),(1.741,s*1.244,2.022),(1.791,s*1.329,2.09)],.012,steel)
            rod((1.865,s*.972,1.749),(1.741,s*1.244,2.022),.011,steel)
            box(1.782,s*1.295,2.035,.053,.147,.254,d,.022)
            box(1.751,s*1.295,2.035,.012,.127,.224,metal)
            rod((2.046,.459*s,1.832),(2.078,.118*s,1.875),.011,steel)
            rod((2.066,.029*s,1.875),(2.079,.491*s,1.924),.013,rubber)
            for j in range(4):
                box(2.365,s*(.763-.011*j),1.602+.033*j,.304,.071,.016,steel,.007)
        wing=[]
        for x,z in [(1.735,.712),(1.848,1.016),(1.929,1.168),(2.045,1.236),(2.253,1.263),
                    (2.674,1.269),(2.914,1.229),(3.026,1.156),(3.138,.986),(3.204,.914),(3.264,.914)]:
            w=1.166-.074*((x-2.505)/.76)**2
            a=1.546-.018*((x-2.465)/.761)**2
            wing.append([(x,s*y,b) for y,b in [(.602,z),(w-.041,z),(w,z+.018),(w+.01,z+.051),
                        (w-.006,z+.075),(w-.022,a-.114),(w-.045,a-.059),(w-.116,a-.011),(.805,a),(.602,a-.022)]])
        m.sweep(wing,p)
        if mid:
            m.pipe([r[2] for r in wing],.008,d)
            rod((2.925,1.113*s,1.428),(2.925,1.14*s,1.428),.038,g.rgb('d07720'),16)
            rod((1.771,1.026*s,.616),(1.771,1.026*s,.825),.029,rubber)
    nose=m.rolled([(-1.075,.908),(1.075,.908),(1.063,1.451),(.981,1.504),
                   (.689,1.515),(.605,1.567),(-.605,1.567),(-.689,1.515),
                   (-.981,1.504),(-1.063,1.451)],.119)
    m.sweep([[(x,y*t,1.204+(z-1.204)*t) for y,z in nose] for x,t in
             [(3.219,.991),(3.28,1),(3.314,.981),(3.334,.937)]],p)
    def slot(y,z,w,h):
        row=m.rolled([(y-w,z-h),(y+w,z-h),(y+w,z+h),(y-w,z+h)],h*1.4)
        m.sweep([[(x,a,b) for a,b in row] for x in (3.336,3.343)],dark)
        if mid:m.pipe([(3.342,a,b) for a,b in row],.009,d,7,True)
    slot(0,1.451,.525,.041)
    for j in range(-2,3):
        slot(j*.237,1.289,.103,.029)
    for s in g.sides:
        slot(s*.302,1.135,.249,.062)
        for z,r,c in [(1.292,.119,g.lamp),(1.062,.056,g.rgb('a04c23'))]:
            rod((3.302,.859*s,z),(3.375,.859*s,z),r,steel,36)
            rod((3.375,.859*s,z),(3.396,.859*s,z),r*.844,c,36,r*.71)
    box(3.436,0,.836,.128,2.329,.156,steel,.026)
    box(3.505,0,.841,.024,.493,.114,dark)
    # Oval tank and rear enclosure with projecting locker rails.
    n=[52,24,12][g.lod]
    def oval(x,k):
        return [(x,.966*k*cos(tau*j/n),1.708+.563*k*sin(tau*j/n)) for j in range(n)]
    m.sweep([oval(x,k) for x,k in [(-3.064,.85),(-3.057,.915),(-3.012,.965),(-2.907,1),
             (.523,1),(.609,.976),(.682,.911),(.699,.81)]],p)
    for x in (-2.461,-.047):
        m.sweep([oval(x-.027,1.008),oval(x+.027,1.008)],d)
    box(-3.041,0,1.284,.758,2.078,.875,p,.053)
    box(-3.427,0,1.306,.021,1.801,.736,steel,.009)
    for s in g.sides:
        box(-3.447,.446*s,1.31,.025,.869,.695,d,.012)
        box(-3.468,.096*s,1.32,.02,.041,.19,metal,.009)
        box(-3.453,.932*s,1.092,.044,.108,.183,g.red,.018)
        box(-1.37,.984*s,1.567,4.065,.306,.267,d,.021)
        for j in range(4):
            x=.156-j*1.003
            box(x,1.141*s,1.568,.991,.019,.242,p,.009)
            if mid:
                box(x,1.157*s,1.643,.11,.029,.021,steel)
                for k in g.sides:box(x+k*.31,1.155*s,1.466,.091,.029,.024,metal)
        arc=[]
        for j in range(27):
            t=radians(-78+j*6)
            arc.append([(rear+r*sin(t),s*y,.523+r*cos(t)) for r,y in
                       [(.604,.576),(.604,1.191),(.629,1.191),(.629,.576)]])
        m.sweep(arc,steel)
        if mid:
            m.pipe([u[2] for u in arc],.015,d)
            m.pipe([(.49,.745*s,1.987),(.438,.745*s,2.178),(.364,.745*s,2.205),
                    (-2.857,.745*s,2.205),(-2.962,.745*s,2.168),(-3.002,.745*s,1.95)],.018,d)
            for x in (-2.244,-1.327,-.378):
                rod((x,.745*s,1.982),(x,.745*s,2.205),.015,d)
    g.disc(.147,0,2.361,.312,.367,p,48)
    g.disc(.147,0,2.553,.344,.045,d,48)
    g.disc(.147,0,2.589,.239,.031,p,42)
