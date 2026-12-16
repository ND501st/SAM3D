"""Enamel study. Original, nonfunctional exterior art for the Pannonia gallery."""
from math import sin, cos, tau, pi
from portrait_bodies import profile
import coachwork


def grab(m,x,y,z,w,col):
    if not m.mid:return
    s=1 if y>0 else -1
    m.pipe([(x+u,y+s*v,z) for u,v in [(-w,0),(-w,.043),(.017-w,.063),(w-.017,.063),
                                        (w,.043),(w,0)]],.011,col,8)
    if m.fine:
        for t in (-w,w):m.box(x+t,y,z,.047,.019,.041,m.d,.008)


def tyre(m,x,s,j):
    g=m.g
    y=s*1.1375
    z=.64
    g.use('Wheel_%s_%02d'%('L' if s<0 else 'R',j),(x,y,z),'Y')
    def pt(a,h,v,u=0):
        return x+h*sin(a)+u*cos(a),y+s*v,z+h*cos(a)-u*sin(a)
    def wheel(path,c,n):
        n=(n,n//2,14)[g.lod]
        m.sweep([[pt(tau*i/n,h,v) for i in range(n)] for v,h in path],c)
    wheel([(-.213,.335),(-.248,.401),(-.249,.473),(-.219,.557),(-.168,.598),(-.119,.608),
           (.119,.608),(.168,.598),(.219,.557),(.249,.473),(.248,.401),(.213,.335)],m.r,56)
    wheel([(.196,.329),(.221,.347),(.258,.341),(.254,.315),(.223,.307),(.212,.276),
           (.214,.224),(.254,.176),(.261,.114)],m.p,48)
    wheel([(.239,.14),(.27,.139),(.283,.104),(.309,.086),(.313,.057)],m.d,32)
    if m.mid:
        for i in range(32):
            a=tau*i/32
            for t in g.sides:
                # Wrap the tread down both shoulders.
                m.sweep([[pt(a+t*.012,h+v,t*o,q+u) for u,v in
                    [(-.038,-.019),(.038,-.019),(.036,.019),(.026,.029),(-.036,.029)]]
                    for o,h,q in [(.002,.606,.038),(.143,.604,-.003),(.196,.579,-.032),(.235,.518,-.047)]],
                    g.tread if i%7==2 else m.r)
        for h,v,d,c in [(.47,.246,.007,m.r),(.389,.245,.008,g.tread),(.358,.235,.012,m.r),
                         (.333,.258,.008,m.d),(.309,.239,.01,m.p),(.143,.271,.008,m.p)]:
            g.ferrule(x,y+s*v,z,h,d,c,44)
    if m.fine:
        for i in range(10):
            a=tau*i/10
            m.rod(pt(a,.243,.203),pt(a,.243,.218),.037,m.i,14)
            m.rod(pt(a+.314,.186,.228),pt(a+.314,.186,.267),.022,m.d,12)
            m.rod(pt(a+.314,.186,.259),pt(a+.314,.186,.279),.016,g.edge,6)
            m.rod(pt(a,.11,.272),pt(a,.11,.297),.011,m.p,6)
        for i in range(36):
            a=tau*i/36
            if i%9<6:
                m.sweep([[pt(a,h,o,q) for h,q in [(.406,-.011),(.453,-.006),(.453,.012),(.406,.012)]]
                         for o in (.247,.252)],m.r)
    g.use()


def coach(m):
    g=m.g
    b,r,p,d=m.box,m.rod,m.p,m.d
    # The side study uses the outside hub span as a single constraint.
    # The offset and split are illustration estimates. All arches share the same centres.
    axles=(-3.002,-.402,2.398)
    aft,mid,fore=axles
    def keel(x,w,z,h):
        return [(x,u,v) for u,v in [(-.78*w,z),(.78*w,z),(w,z+.059),(w,h),(-w,h),(-w,z+.059)]]
    m.sweep([keel(*args) for args in [(-4.346,.814,1.083,1.458),(-3.762,.831,.488,1.419),
        (-2.977,.833,.416,1.407),(2.958,.833,.414,1.415),(3.324,.867,.487,1.427),
        (4.528,1.167,1.381,1.559)]],d)
    # The continuous belt joins the sills, front and rear instead of individual locker boxes.
    def ledge(x,w,z,h):
        return [(x,u,v) for u,v in [(-w+.032,z),(w-.032,z),(w,z+.028),(w,h),(-w,h),(-w,z+.028)]]
    m.sweep([ledge(*args) for args in [(-4.355,1.323,1.365,1.596),(-4.28,1.37,1.354,1.596),
        (3.522,1.37,1.354,1.596),(4.078,1.359,1.37,1.596),(4.552,1.262,1.459,1.586)]],p)
    def upper(x,w,v,z):
        return [(u,j,h) for u,j,h in [(x,-w,1.59),(x,w,1.59),(x,v,z-.054),
             (x,v-.052,z),(x,.052-v,z),(x,-v,z-.054)]]
    # An uninterrupted windscreen plane spanning both panes.
    front=upper(3.79,1.367,1.284,2.144)
    front=[(3.79-.464*(h-1.594)/.55,j,h) for _,j,h in front]
    m.sweep([upper(-4.342,1.331,1.304,2.121),upper(-4.243,1.367,1.361,2.15),
        upper(2.953,1.367,1.361,2.15),upper(3.023,1.367,1.284,2.144),front],p)
    for j,x in enumerate(axles):
        r((x,-1.076,.64),(x,1.076,.64),.108,m.i,20)
        for s in g.sides:tyre(m,x,s,j)
    for s in g.sides:
        def panel(path,c,outer=1.365,inner=.823):
            profile(m,path,inner*s,outer*s,c)
        panel([(-4.35,1.382),(-4.35,1.057),(aft-.804,.539),(aft-.69,.957),(aft-.466,1.382)],p)
        panel([(fore+.466,1.382),(fore+.69,.957),(fore+.804,.533),(3.332,.565),(4.541,1.476),(4.003,1.479)],p,1.33)
        for a,v in zip(axles,axles[1:]):
            panel([(a+.466,1.377),(a+.689,.957),(a+.799,.539),(v-.799,.539),(v-.689,.957),(v-.466,1.377)],p)
            # Continue the pressed lines between, rather than through, the wheel openings.
            for half,h in ((.629,1.114),(.764,.781),(.796,.588)):
                b((a+v)/2,1.366*s,h,v-a-2*half,.038,.029,d,.007)
                if m.mid:b((a+v)/2,1.382*s,h+.011,v-a-2*half,.023,.014,g.tint(p,1.42),.004)
            if a==mid and m.mid:
                # The low U-shaped step in the side photograph, below the side stripe.
                u=.582
                m.pipe([(u+dx,dy*s,h) for dx,dy,h in [(-.155,1.36,.676),(-.146,1.415,.515),
                    (-.119,1.429,.465),(.116,1.429,.465),(.149,1.415,.515),(.155,1.36,.676)]],.016,d)
                b(u,s*1.424,.463,.225,.041,.03,g.tint(p,1.4),.006)
                for dx in (-.151,.151):b(u+dx,s*1.372,.677,.048,.038,.076,p,.008)
            if m.mid:
                grab(m,(a+v)/2,s*1.364,.932,.137,d)
                b((a+v)/2,1.347*s,.576,v-a-1.596,.067,.049,d,.007)
        for x in axles:
            lip=[(-.804,.518),(-.69,.945),(-.463,1.365),(.463,1.365),(.69,.945),(.804,.518)]
            for (a,h),(u,v) in zip(lip,lip[1:]):
                panel([(x+a,h),(x+u,v),(x+u+.023*u,v+.041),(x+a+.023*a,h+.041)],d,1.397,.834)
            if m.mid:
                m.pipe([(x+u,s*1.396,v+.03) for u,v in lip],.016,g.tint(p,1.45))
                b(x-.804,s*1.112,.485,.049,.481,.477,m.r,.008,rot=.114)
                b(x-.817,s*1.115,.613,.05,.492,.082,d,.009,rot=.114)
        for h in (1.433,1.811,2.119):

            stop=2.977 if h>1.6 else 4.021
            b((stop-4.29)/2,s*1.364,h,stop+4.29,.054,.037,d,.009)
            b((stop-4.29)/2,s*1.389,h+.016,stop+4.29,.023,.018,g.tint(p,1.34),.004)
        if m.mid:
            for a in (-4.077,-2.663,-1.298,.841,2.936):
                b(a,s*1.367,1.731,.012,.01,.718,d)
            for a in (-3.803,-3.04,-1.088,1.106):
                grab(m,a,s*1.363,2.009,.122,d)
            for a in (-3.684,-2.171):
                m.pad((a,1.364*s,1.638),.394,.219,.032,d,(0,s,0),.019)
                m.pad((a,1.383*s,1.638),.352,.184,.028,p,(0,s,0),.012)
                b(a,s*1.396,1.716,.209,.026,.021,d,.005)
        if m.fine:
            for j in range(21):
                a=-4.209+.319*j
                for h in (1.491,2.066):
                    r((a,s*1.357,h),(a,s*1.383,h),.011,m.i,6)
            b(-3.86,s*1.368,1.979,.633,.029,.222,d,.014)
            for j in range(10):
                b(-4.131+.06*j,s*1.386,1.979,.031,.028,.174,p,.005,rot=-.21)
        b(-3.481,s*.699,2.155,1.354,1.114,.068,d,.053)
        b(-3.481,s*.699,2.193,1.294,1.047,.049,m.i,.029)
        if m.mid:
            for j in range(18):b(-4.071+j*.069,s*.699,2.228,.045,1.021,.041,p,.009,rot=.29)
            for t in (-.371,.371):b(-3.48,s*.699+t,2.249,1.316,.031,.039,d,.009)
            m.pipe([(-4.144,s*1.188,2.149),(-4.144,s*1.188,2.306),(-2.761,s*1.188,2.306),
                    (-2.761,s*1.188,2.149)],.017,d)
            for j in range(5):b(-4.388,s*.923,1.036+.206*j,.059,.598,.108,d,.023)
            b(-4.411,s*1.143,1.941,.114,.254,.132,d,.024)
            b(-4.4945,s*1.143,1.945,.029,.169,.083,g.red,.024)
            m.pad((-4.344,s*.443,1.701),.783,.733,.061,d,(-1,0,0),.035)
            m.pad((-4.377,s*.443,1.701),.739,.682,.056,p,(-1,0,0),.023)
            for j in range(3):
                b(-4.409,s*.761,1.441+.248*j,.051,.091,.121,d,.018)
    coachwork.bow(m)
    flourishes(m)
    base=len(g.parts['Hull'][0])
    festival(m)
    # Keep the wheel centres and animated origins coincident through all LODs.
    # Drop the roof slightly. The plate over the cab stays fixed to its windows.
    for name,part in g.parts.items():
        verts=part[0]
        if name.startswith('Wheel_'):
            cx,cy,cz=part[3]
            verts[:]=[(cx+(x-cx)*.951,cy+(y-cy)*.966,h*.951) for x,y,h in verts]
            part[3]=(cx,cy,cz*.951)
        elif name in ('Hull','Rack','Crown'):
            # Treat the face and crest as one sculpture. Retain display clearances at the back.
            def place(x,y,z,upper=True):
                if not upper:return x,y,z*.951
                return x-.106,y,2.15*.951+(z-2.15)*.862
            verts[:]=[place(x,y,z,name!='Hull' or j>=base) for j,(x,y,z) in enumerate(verts)]
            if name!='Hull':part[3]=place(*part[3])


def tilted(m,x,y,z,angle):
    c,h=cos(angle),sin(angle)
    def point(u,v,w):
        return x+u*c-w*h,y+v,z+u*h+w*c
    def slab(u,v,w,l,a,t,col,q=.006):
        m.box(*point(u,v,w),l,a,t,col,q,rot=-angle)
    return point,slab


def festival(m):
    from pavilion import plinth,sail,ribbon,seam,quilt
    g=m.g
    b,r,p,d=m.box,m.rod,m.p,m.d
    olive=g.tint(p,1.16)
    linen=g.rgb('746e57')
    plinth(m,-.349,0,2.127,1.112,.201)
    g.use('Rack',(-.349,0,2.281),'Z')
    b(-.253,0,2.498,2.109,1.994,.382,d,.167,.928)
    b(-.21,0,2.623,2.088,1.949,.193,p,.124)
    b(-.121,0,2.931,1.773,1.371,.718,p,.127,.846)
    b(.371,0,3.347,.748,1.256,.632,d,.091,.949)
    b(.653,0,3.232,.466,1.411,.879,p,.134)
    def face(a,f):
        path=m.rolled([(-.354,-.648),(.354,-.648),(.552,-.497),(.563,.387),
                       (.421,.623),(.269,.689),(-.269,.689),(-.421,.623),(-.563,.387),(-.552,-.497)],.095)
        return [(a,u*f,3.34+v*f) for u,v in path]
    m.sweep([face(.624,.866),face(.841,1.016),face(1.17,1),face(1.229,.971)],d)
    m.sweep([face(1.214,1),face(1.257,.994),face(1.274,.972)],m.i)
    m.sweep([face(1.27,.958),face(1.283,.951),face(1.292,.886),face(1.297,.761)],linen)
    if m.fine:
        for a,v,h in face(1.257,.982)[::3]:
            r((a,v,h),(a+.016,v,h),.01,g.edge,6)
    for s in g.sides:
        for j in range(3):seam(m,-.906+.636*j,.966*s,2.519,.583,.293,s)
        b(.565,.809*s,3.394,.696,.424,.578,d,.088)
        b(.428,.876*s,3.706,.412,.408,.231,p,.054)
        for a,v,w,c in [(.724,.957,.269,p),(.918,1.013,.284,d),(1.011,1.041,.261,m.i),
                        (1.036,1.062,.242,linen)]:
            r((a,.901*s,3.453),(v,.901*s,3.453),w,c,44)
        b(.736,.936*s,3.013,.386,.301,.194,d,.038)
        m.pad((.933,.938*s,3.023),.238,.146,.049,m.i,(1,0,0))
        b(.494,.759*s,2.923,.317,.211,.466,p,.03)
        b(-.39,s*.692,2.993,.741,.316,.611,d,.051,.887)
        ribbon(m,(.611,1.113*s,3.438),(.431,s*1.008,2.694),.333)
        ribbon(m,(-1.12,s*.727,2.587),(-.392,s*.957,2.731),.327)
        if m.mid:
            m.pipe([(.584,1.094*s,3.597),(.587,1.171*s,3.396),(.639,1.152*s,3.242),
                    (.841,1.091*s,3.116),(.862,1.033*s,2.837),(.556,.875*s,2.568)],.023,m.r)
            for j in range(3):
                b(.433,1.104*s,3.267+j*.103,.291,.048,.053,olive,.009)
            for j in range(10):
                u=tau*j/10
                r((1.008,s*.901+.27*sin(u),3.453+.27*cos(u)),
                  (1.031,s*.901+.27*sin(u),3.453+.27*cos(u)),.011,g.edge,7)
        pt,bar=tilted(m,-1.081,1.232*s,3.425,.445)
        coachwork.cases(m,pt,bar,s)
        b(-.591,s*.907,2.916,.369,.511,.591,d,.049,.901)
        b(-.729,s*.921,3.081,.367,.477,.273,p,.044,.946)
        b(-1.012,s*.875,2.647,.312,.451,.267,d,.031)
        if m.mid:
            m.pipe([(-.451,s*1.14,2.631),(-.688,s*1.258,2.752),(-.947,s*1.289,2.919)],.031,d)
            m.pipe([(.049,s*.853,2.584),(.083,s*1.129,2.546),(.082,s*1.179,2.731),(-.201,s*1.137,3.296)],.039,m.i)
        quilt(m,-.941,s*.829,2.775,.669,.361,.296)
    for j in range(3):
        b(-1.027,0,2.809+.137*j,.098,1.068,.079,d,.012)
    b(-.35,0,3.632,.691,.589,1.022,d,.048,.691)
    b(-.354,0,3.913,.581,.489,.573,p,.038,.887)
    g.disc(-.349,0,4.173,.356,.171,d,36)
    g.use('Crown',(-.349,0,4.218),'Z')
    b(-.349,0,4.269,.434,.536,.172,p,.062)
    sail(m,-.35,4.653,1.028,.488,.42,'crest')
    for s in g.sides:
        m.pipe([(-.172,.959*s,4.531),(-.589,0,4.296),(-.172,.951*s,4.864)],.019,d)
        m.pipe([(-.256,.194*s,4.297),(-.544,.461*s,4.706),(-.412,.863*s,4.537)],.022,p)


def shared_top(m,x,z):
    """A single local-space sculpture. Only the parent translation varies between bodies."""
    g=m.g
    b,r,p,d=m.box,m.rod,m.p,m.d
    muted=g.rgb('5e6243')
    shadow=g.rgb('32352b')
    trim=g.rgb('717257')
    g.use('Rack',(x,0,z),'Z')
    b(0,0,.272,1.463,1.369,.559,p,.152,.792)
    b(-.097,0,.672,.862,.794,.597,d,.072,.831)
    b(.159,0,.738,.604,.711,.38,p,.069,.914)
    b(.193,0,.962,.536,.663,.081,muted,.04)
    b(-.199,0,1.106,.436,.582,.38,p,.031,.938)
    b(-.184,0,1.307,.491,.634,.073,d,.051)
    for t in g.sides:
        b(.443,t*.228,.818,.066,.233,.128,shadow,.016,rot=-.146)
        b(.48,t*.228,.816,.029,.185,.082,g.glass,.012,rot=-.146)
        b(.476,t*.228,.893,.106,.273,.023,d,.01)
        profile(m,[(-.501,.342),(.324,.321),(.353,.573),(.109,1.258),(-.268,1.21),(-.499,.793)],t*.327,t*.516,muted)
        m.pad((.708,t*.29,.189),.413,.159,.036,d,(1,0,.0))
        m.pad((.73,t*.29,.189),.359,.118,.028,p,(1,0,.0),.012)
        if m.mid:
            m.pipe([(-.525,t*.543,.129),(-.721,t*.422,.401),(-.62,t*.394,.615),(-.384,t*.326,.672)],.027,m.r)
            grab(m,-.284,t*.638,.179,.116,d)
            for j in range(6):b(-.514,t*.148,.591+.056*j,.042,.229,.024,shadow,.005)
        for k in range(2):
            y=t*(.577+.453*k)
            import fleet_stage as stage
            start=stage.mark(g)
            pt,bar=tilted(m,-.149,y,1.193,.543)
            bar(0,0,0,2.262,.424,.491,muted,.024)
            for side in g.sides:
                bar(0,.206*side,.001,2.212,.026,.412,p)
                bar(0,.171*side,.248,2.293,.026,.031,d)
                bar(0,.179*side,-.247,2.296,.033,.039,d)
                bar(side*1.111,0,0,.139,.443,.521,d,.016)
                bar(side*1.185,0,0,.037,.436,.508,muted)
                bar(side*1.205,0,0,.017,.375,.444,shadow)
                bar(side*1.218,0,0,.021,.343,.414,trim)
                bar(side*1.231,0,0,.017,.319,.381,d)
                if m.mid:
                    bar(side*1.241,0,0,.019,.279,.339,p,.008)
                    for h in (-.186,.186):
                        bar(.011,.22*side,h,2.209,.023,.029,trim)
                    for q in (-.779,.871):
                        bar(q,.205*side,0,.061,.044,.501,d)
                    bar(side*1.061,0,.274,.112,.212,.033,shadow)
                if m.fine:
                    for v in (-.191,.191):
                        for w in (-.219,0,.219):
                            r(pt(side*1.198,v,w),pt(side*1.216,v,w),.009,g.edge,6)
                    for a in (-.597,.017,.641):
                        bar(a,side*.226,.002,.074,.027,.278,d)
                        bar(a,side*.239,.032,.045,.023,.141,muted)
                        for h in (-.104,.114):
                            r(pt(a,side*.226,h),pt(a,side*.251,h),.013,g.edge,6)
                        bar(a,0,.255,.076,.417,.019,d)
                        bar(a,0,.269,.044,.187,.019,muted)
            if m.fine:
                for j in range(4):bar(.364,t*.224,.092-j*.024,.173-(j%3)*.032,.015,.011,g.chalk)
                for j in (-1,1):
                    m.pipe([pt(.224+u,j*.124,w) for u,w in [(-.077,.244),(-.077,.297),
                            (.077,.297),(.077,.244)]],.01,d)
                bar(-.435,t*.221,.051,.134,.017,.076,shadow)
                bar(-.439,t*.231,.053,.114,.009,.049,g.rgb('97734b'))
            stage.record(g,start)
        r((-.166,.236*t,.948),(-.166,.953*t,.948),.138,d,20)
        if m.mid:
            m.pipe([(-.29,.574*t,.878),(-.519,.75*t,.535),(-.593,1.086*t,.663),
                    (-.519,1.128*t,.788)],.024,m.r)
    b(-.493,0,.447,.302,.996,.192,d,.025)
    if m.mid:
        for j in (-1,0,1):
            m.pad((-.653,j*.307,.442),.254,.134,.023,p,(-1,0,0))
            b(-.685,j*.307,.477,.041,.083,.026,m.i)
    vertices=g.parts['Rack'][0]
    vertices[:]=[(u+x,v,w+z) for u,v,w in vertices]
    g.use()


def strela_finish(m,short):
    g=m.g
    b,p,d=m.box,m.p,m.d
    if not m.mid:return
    if short:
        b(2.911,0,1.308,.139,1.997,.129,d,.026)
        b(2.912,0,1.376,.157,1.984,.037,p,.017)
        b(2.995,0,1.319,.018,1.821,.059,p,.005)
    else:
        b(.706,0,1.565,.771,1.282,.059,d,.074)
        b(.718,0,1.599,.713,1.224,.035,p,.057)
    for s in g.sides:
        if short:
            m.pipe([(1.621,s*.731,1.853),(1.818,s*.477,1.674),(1.889,s*.244,1.604)],.012,m.i)
            m.rod((1.894,s*.161,1.602),(1.797,s*.652,1.695),.014,m.r)
            for n in range(5):b(3.007,s*(n+.5)*.171,1.327,.019,.032,.035,m.i)
            for j in range(3):
                a=.707-.512*j
                m.pad((a,s*1.157,1.362),.369,.148,.027,d,(0,s,0),.018)
                m.pad((a,s*1.176,1.365),.322,.114,.021,p,(0,s,0),.012)
                grab(m,a,s*1.187,1.39,.053,d)
            m.pipe([(-2.314,s*.916,1.657),(-2.313,s*.916,1.959),(-1.506,s*.916,1.959),
                    (-1.493,s*.916,1.669)],.014,d)
        else:


            for j in range(9):b(.474+j*.057,s*.326,1.629,.031,.514,.033,d,.006,rot=.24)
            m.pipe([(-2.877,s*1.128,1.482),(-2.877,s*1.128,1.637),(-2.012,s*1.128,1.637),
                    (-2.012,s*1.128,1.506)],.014,d)
            for j in range(6):grab(m,-2.569+.736*j,1.457*s,1.266,.083,d)


def flourishes(m):
    """Subtle hand-painted fleet marks, scattered chips and rain streaks."""
    from random import Random
    g=m.g
    if not m.mid:return
    b=m.box
    rng=Random(849)
    bone=g.rgb('aca88c')
    # Faded die-cut graphics in a fictional depot style.
    for s in g.sides:
        for j,glyph in enumerate(('1111110','1101101','0110011')):
            x=1.612-s*.143*(j-1)
            for k,(u,v) in enumerate([(0,1),(.5,.5),(.5,-.5),(0,-1),(-.5,-.5),(-.5,.5),(0,0)]):
                if glyph[k]=='1':
                    b(x-s*.092*u,s*1.368,1.93+.065*v,.076 if u==0 else .014,.011,.014 if u==0 else .052,bone)
        for t in g.sides:
            b(-1.616+t*.043,s*1.368,1.641,.021,.01,.147,bone,rot=-t*.553)
            b(-1.616+t*.021,s*1.368,1.663,.014,.01,.069,bone,rot=t*.533)
        if not m.fine:continue
        for k in range(5):
            b(-3.154+(.012 if k%2 else 0),s*1.371,1.641-.02*k,.167-.015*(k%3),.01,.009,bone)
        for j in range(108):
            x=rng.uniform(-4.209,2.211)
            z=rng.choice([1.434,1.811,2.116])
            b(x,s*1.403,z+rng.uniform(-.014,.009),rng.uniform(.014,.053),.007,.006,
              rng.choice([g.edge,m.d,g.rgb('694832')]))
        for x in (-4.077,-3.927,-3.692,-2.776,-2.171,-1.229,-.436,1.084,1.383,1.51,2.141):
            for j in range(3):
                a=x+rng.uniform(-.018,.018)
                h=rng.uniform(.057,.196)
                b(a,s*1.368,1.806-.5*h,rng.uniform(.004,.014),.005,h,
                  g.tint(m.p,rng.uniform(.58,.82)),rot=rng.uniform(-.022,.022))




# One painted display miniature per palette, repainted in local colour space.
# These are closed, stylised solids, in the envelopes of the old gallery props.
def enamel_prop(m,x,y,z,length,angle,style):
    g=m.g
    import fleet_stage as stage
    start=stage.mark(g)
    _paint_prop(m,x,y,z,length,angle,style)
    stage.record(g,start)

def _paint_prop(m,x,y,z,length,angle,style):
    g=m.g
    pt,_=tilted(m,x,y,z,angle)
    n=(56,24,12)[g.lod]
    porcelain,shadow,ink,colour,bright=[g.rgb(a) for a in {
        's75':'a5a7a6 838886 545958 905442 c4c4bc',
        's125':'999f9f 495750 3b4347 9b4436 c4c7be',
        'kub':'606441 40482e 333b2d 885f46 cecbb4'}[style].split()]
    def v(t,h,a):
        return pt(length*t,length*h*sin(a),length*h*cos(a))
    contours=[]
    def stroke(path,c):
        contours.extend(zip(path,path[1:]))
        m.sweep([[v(t,h,tau*j/n) for j in range(n)] for t,h in path],c)
    def skin(t):
        # Evaluate the actual art contour so painted strips follow the curve.
        return max(h+(k-h)*(t-u)/(w-u) for (u,h),(w,k) in contours if u<=t<=w)
    def ring(t,w,c,lift=.0009):
        m.sweep([[v(u,skin(u)+q,tau*j/n) for j in range(n)]
                 for u,q in [(t-w*.5,-.0005),(t-w*.42,lift*.62),(t-w*.33,lift),
                             (t+w*.33,lift),(t+w*.42,lift*.62),(t+w*.5,-.0005)]],c)
    def foil(a,outline,c):
        # Low relief, two-sided raised graphics with a bevel on the edge.
        u=sum(t for t,h in outline)/len(outline)
        w=sum(h for t,h in outline)/len(outline)
        def point(t,h,q):
            return pt(length*t,length*(h*sin(a)+q*cos(a)),length*(h*cos(a)-q*sin(a)))
        rim=m.rolled(outline,.00142) if m.fine else outline
        m.sweep([[point(u+(t-u)*f,w+(h-w)*f,q) for t,h in rim]
                 for f,q in ((.971,-.00148),(1,-.00061),(1,.00061),(.971,.00148))],c)
        if not m.fine:return
        # Raised graphic with a shallow bevel and a broken paint edge.
        for face in (-1,1):
            for inset,hue in ((.876,g.tint(c,.78)),(.852,g.tint(c,1.038))):
                depth=.00159 if inset>.86 else .00173
                m.sweep([[point(u+inset*(t-u),w+inset*(h-w),face*q) for t,h in outline]
                         for q in (.00124,depth)],hue)
            for j in range(4):
                t0,h0=outline[1]
                t1,h1=outline[2]
                f=.17+.207*j
                t=u+.591*(t0+(t1-t0)*f-u)
                h=w+.591*(h0+(h1-h0)*f-w)
                m.rod(point(t,h,.00158*face),point(t,h,.00186*face),
                      length*.00044,g.tint(c,.66),7)
    def decal(t,a,w,dh,c,lift=.00058):
        # Wrap instead of bridging across the curve on broad painted patches.
        count=1+int(dh*15)
        for j in range(count):
            start=a-dh+2*dh*j/count
            end=start+2*dh/count
            path=[(t-w/2,start),(t+w/2,start),(t+w/2,end),(t-w/2,end)]
            m.sweep([[v(u,skin(u)+b,k) for u,k in path] for b in (-.00052,lift)],c)
    # Gallery silhouettes. Stylised shapes, with deliberately invented paint and relief.
    # Follow the same local contour for seams, fading, and the narrow illustrated stripe.
    if style=='s75':
        stroke([(-.49,.03),(-.485,.034),(-.465,.036),(-.226,.036),(-.209,.034),(-.167,.023)],shadow)
        stroke([(-.18,.022),(-.165,.0225),(.254,.0225),(.31,.021),(.357,.018)],porcelain)
        stroke([(.355,.0181),(.398,.0145),(.471,.0062),(.507,.0018),(.512,.00086)],g.tint(porcelain,1.12))
        trim=[-.464,-.382,-.216,-.149,.047,.241,.354]
        artwork=[([(-.48,.03),(-.482,.108),(-.459,.107),(-.331,.033)],porcelain),
                 ([(-.042,.018),(-.03,.087),(.001,.086),(.154,.019)],porcelain),
                 ([(.324,.016),(.327,.034),(.335,.034),(.364,.015)],shadow)]
        stripe=(-.336,.307)
    elif style=='s125':
        stroke([(-.49,.035),(-.481,.04),(-.455,.041),(-.215,.041),(-.197,.038),(-.15,.025)],bright)
        stroke([(-.177,.024),(-.151,.026),(.249,.026),(.314,.025),(.386,.021)],porcelain)
        stroke([(.384,.0211),(.427,.0157),(.501,.0017),(.505,.00088)],g.tint(porcelain,1.14))
        trim=[-.46,-.277,-.198,-.124,.038,.227,.374]
        artwork=[([(-.481,.034),(-.469,.096),(-.431,.098),(-.342,.037)],shadow),
                 ([(-.139,.022),(-.129,.078),(-.108,.078),(.018,.022)],porcelain),
                 ([(.273,.022),(.277,.063),(.302,.061),(.349,.022)],shadow)]
        stripe=(-.137,.194)
    else:
        # Painted exterior sculpture. Closed shells throughout, including the inset faces.
        porcelain=g.rgb('777a46')
        shadow=g.rgb('434833')
        bright=g.rgb('ded8b9')
        stroke([(-.493,.028),(-.489,.032),(-.478,.0327),(-.424,.033),
                (-.407,.032),(-.364,.032),(-.294,.0326)],shadow)
        stroke([(-.298,.0327),(-.216,.0326),(-.078,.0327),(.009,.0325),
                (.048,.031),(.066,.029),(.196,.0289),(.209,.0286)],porcelain)
        stroke([(.206,.0286),(.244,.0283),(.294,.0266),(.339,.0238),(.389,.0191),
                (.434,.0136),(.475,.0073),(.504,.0022),(.51,.00083)],bright)
        trim=[-.472,-.412,-.302,-.114,.054,.164,.207]
        artwork=[([(-.486,.028),(-.488,.078),(-.483,.081),(-.454,.081),
                   (-.375,.047),(-.349,.03)],shadow),
                 ([(-.201,.029),(-.193,.095),(-.183,.099),(-.158,.099),
                   (-.074,.061),(-.028,.029)],g.tint(porcelain,.9))]
        stripe=(-.415,.173)
        # Project the four reliefs well outside the painted skin. Offset dark enamel
        # just inside each rim to keep a clear silhouette under grazing light.
        for k in range(4):
            a=k*pi/2
            def rib(t,h,w):
                return [pt(t*length,length*(sin(a)*r+cos(a)*q),length*(cos(a)*r-sin(a)*q))
                        for q,r in [(-w*.78,.023),(-w,.033),(-w*.91,h-.003),
                                    (-w*.73,h),(w*.73,h),(w*.91,h-.003),(w,.033),(w*.78,.023)]]
            m.sweep([rib(t,h,w) for t,h,w in [
                (-.389,.037,.008),(-.336,.04,.012),(-.205,.049,.014),(-.102,.054,.015),
                (-.058,.056,.0153),(-.02,.056,.0153),(-.007,.055,.0153),(.003,.054,.0153)]],
                g.tint(porcelain,1.08))
            m.sweep([rib(-.017,.0563,.0156),rib(-.011,.0566,.0158),rib(.004,.0545,.0157)],shadow)
            m.sweep([rib(.0038,.052,.0132),rib(.005,.0516,.013)],g.rgb('262720'))
            if m.mid:
                m.sweep([rib(-.267,.0462,.0136),rib(-.263,.0465,.0137)],shadow)
                decal(-.389,a+.36,.032,.114,ink,.00053)
                for i in (-1,0,1):decal(-.389+i*.009,a+.36,.003,.092,g.tint(porcelain,1.43),.00078)
        if m.mid:
            ring(-.439,.005,g.tint(shadow,1.34))
            ring(.194,.0027,g.tint(porcelain,.78))
            ring(.2,.007,shadow)
            ring(.212,.0026,bright)
    for outline,c in artwork:
        for k in range(4):foil(pi*(.25+.5*k),outline,c)
    from random import Random
    rng=Random(style+'-pigment')
    for j,t in enumerate(trim):
        ring(t,.0043 if j in (0,2) else .00191,ink if j in (0,2,6) else g.tint(porcelain,.68),.00046)
        if m.mid:
            ring(t+.0026,.0016,g.tint(bright,.88),.00037)
        if m.fine:
            for k in range(16):
                decal(t,tau*k/16,.00084,.016,g.tint(bright,.85),.00063)
            for k in range(6):
                decal(t+.0029,rng.random()*tau,.00092+rng.random()*.001,.029,shadow,.0005)
    if not m.mid:return
    if style=='s75':
        ring(-.204,.0021,colour)
        ring(.303,.0031,shadow)
    elif style=='s125':
        # Faded vermilion with a flaked edge.
        for j in range(8):
            ring(.201+j*.009,.0129,g.tint(colour,1+(j-4)*.018),.00044)
        ring(.269,.0022,ink)
    else:
        ring(.282,.005,shadow)
        ring(.288,.0019,g.tint(porcelain,1.13))
    # Painted pinstripes catch the key light. Segment them so they turn with the surface.
    for sign in (-1,1):
        for j in range(18):
            a=sign*1.298
            dt=(stripe[1]-stripe[0])/18
            u=stripe[0]+(j+.5)*dt
            decal(u,a,dt*.994,.043,ink,.00032)
            decal(u,a-.018*sign,dt*.991,.021,g.tint(porcelain,1.21),.00051)
    for s in (-1,1):
        a=s*pi/2
        for t in (-.412,-.047,.142):
            decal(t,a,.025,.143,g.tint(porcelain,.61))
            if m.fine:
                for k in range(4):
                    decal(t-.001,a+s*(k-1.5)*.073,.018-(k%3)*.003,.014,bright,.00079)
                decal(t+.018,a,.005,.107,colour)
                decal(t+.018,a,.002,.056,bright,.00082)
        if not m.fine:continue
        for t in (-.303,.166):
            for j in range(8):
                decal(t-.018+j*.005,a,.001+.0006*(j%3),.08*(1+j%2),ink)
            for k in range(5):
                decal(t+.034,a+s*(.241+.063*k),.021-.003*(k%3),.012,ink)
        for j in range(3):
            u=(-.344,-.15,.077)[j]
            decal(u,a+.47,.037,.024,shadow)
            decal(u+.024,a+.47,.007,.024,bright)
        for k in range(30):
            t=rng.uniform(-.445,.345)
            decal(t,a+rng.uniform(-1.4,1.4),rng.uniform(.001,.006),
                  rng.uniform(.008,.026),rng.choice([shadow,bright,g.tint(porcelain,.82)]))
