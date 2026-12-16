"""Scenery bodies. Local units are metres, +X forward. See the field study for sources."""
from math import sin, cos, pi, tau, atan2
from service_bodies import Sections, cargo


class Skin(Sections):
    def __init__(self,g):
        super().__init__(g)
        self.p,self.d,self.i,self.r=g.paint,g.shade,g.iron,g.rubber
        self.box,self.rod=g.box,g.rod
        self.mid,self.fine=g.lod<2,not g.lod

    def pad(self,xyz,w,h,r,colour,normal,depth=.024):
        # Rounded rectangular patch in a local wall frame, with optional pitched shoulder.
        x,y,z=xyz
        a,b,c=normal
        loop=self.rolled([(-w/2,-h/2),(w/2,-h/2),(w/2,h/2),(-w/2,h/2)],r)
        rows=[[(x+a*t+(u if not a else 0), y+b*t+(u if a else -c*v),
                z+c*t+(v if a else abs(b)*v)) for u,v in loop] for t in (0,depth)]
        self.sweep(rows,colour)
        return rows[1]

    def window(self,x,y,z,w,h,s,c=0):
        b=s*(1-c*c)**.5
        n=(0,b,s*c)
        # Reverse the slope on the opposite side, keeping the glass above the gasket.
        if c:
            loop=self.rolled([(-w/2,-h/2),(w/2,-h/2),(w/2,h/2),(-w/2,h/2)],.07)
            def patch(k,t):
                return [(x+k*u,y-s*c*v*k+b*t,z+abs(b)*v*k+c*t) for u,v in loop]
            self.sweep([patch(1,0),patch(1,.024)],self.r)
            self.sweep([patch(.89,.023),patch(.89,.036)],self.g.glass)
        else:
            self.pad((x,y,z),w,h,.071,self.r,n)
            self.pad((x,y+.022*s,z),w-.057,h-.057,.061,self.g.glass,n,.012)

    def six(self,big=False,locker_shift=0):
        g=self.g
        r=.652 if big else .599
        spread=1.175 if big else .948
        w=.562 if big else .38
        xs=(-3.25,-1.79,2.93) if big else (-2.32,-1.06,2.34)
        for j,x in enumerate(xs):
            self.rod((x,-spread,r),(x,spread,r),.089,self.i,20)
            self.rod((x,-.18,r),(x,.18,r),.206,self.i,26,.157)
            for s in g.sides:
                g.wheel(x,spread*s,r,r*.983,w,s,False,j)
                if self.mid:
                    for k in range(4):
                        self.box(x,s*.49,r+.126+k*.026,.759+.09*k,.099,.026,self.i)
                    self.rod((x-.22,.62*s,r+.366),(x+.091,.62*s,r),.04,self.d)
        for s in g.sides:
            self.box(0,s*.486,.996,8.12 if big else 6.73,.133,.272,self.i,.023)
            self.box(locker_shift-.021,s*.851,.884,1.007,.46,.479,self.d,.078)
            for x in (-.337,.281):
                self.box(x+locker_shift,.858*s,.89,.045,.477,.497,self.i,.018)
            x=(xs[0]+xs[1])/2
            z=2*r+.082
            self.box(x,s*spread,z,2*r+xs[1]-xs[0]+.163,w+.174,.054,self.d,.023)
            for j in (-1,1):
                self.box(x+j*((xs[1]-xs[0])/2+r+.07),spread*s,z-.309,.046,w+.081,.642,self.r,.008,rot=-j*.117)
        self.box(0,0,1.102,7.98 if big else 6.611,1.026,.152,self.d)

    def cab(self,dx=0,dy=1,dz=0,style='short'):
        # Pressed roof and radiused cab corners. Separate section lines for the three noses.
        g=self.g
        wide=style=='tractor'
        long=style=='long'
        p,d,i=self.p,self.d,self.i
        def pt(x,y,z):return (dx+x,y*dy,z+dz)
        def box(x,y,z,l,w,h,c,r=.01,rot=0):
            self.box(*pt(x,y,z),l,w*dy,h,c,r,rot=rot)
        def path(points,r,c):
            self.pipe([pt(*v) for v in points],r,c)
        stations=[(.622,.817,1.128,2.379),(.679,.932,1.08,2.468),(.804,.971,1.055,2.497),
                  (1.418,.982,1.055,2.496),(1.559,.965,1.076,2.446),(1.608,.923,1.125,2.397)]
        self.sweep([self.cross(dx+x,dz+(a+b)/2,w*dy,(b-a)/2,.119) for x,w,a,b in stations],p)
        self.sweep([self.cross(dx+x,2.477+dz,w*dy,h,.072) for x,w,h in
                    [(.562,.858,.019),(.649,.991,.063),(.828,1.013,.086),
                     (1.427,1.005,.084),(1.612,.976,.054),(1.665,.895,.014)]],p)
        for s in g.sides:
            door=self.pad(pt(1.102,.97*s,1.767),.824,1.259,.093,p,(0,s,0),.024)
            if self.mid:self.pipe(door,.009,i,8,True)
            self.window(*pt(1.104,s*.997,2.117),.769,.471,s)
            box(.842,s*1.011,1.791,.166,.042,.035,g.edge)
            box(1.29,s*1.036,2.112,.024,.024,.435,i)
            box(1.158,s*1.023,1.009,.745,.395,.095,d,.028)
            for x in (.887,1.409):
                path([(x,.872*s,1.162),(x,1.12*s,.976)],.024,i)
            if self.mid:
                path([(1.453,.972*s,1.936),(1.61,1.204*s,2.063),(1.621,1.205*s,2.298),
                      (1.47,.968*s,2.317)],.015,i)
                box(1.625,s*1.209,2.188,.036,.15,.237,i,.015)
                box(1.602,s*1.209,2.188,.016,.124,.208,g.edge)
        def wind(y,z):return pt(1.803-.229*(z-1.862)-.049*abs(y)**5,y,z)
        for centre,w in ([(-.618,.273),(0,.309),(.618,.273)] if wide else [(-.455,.439),(.455,.439)]):
            loop=self.rolled([(centre-w,1.887),(centre+w,1.887),(centre+w*.968,2.388),
                              (centre-w*.968,2.388)],.078)
            glass=[wind(y,z) for y,z in loop]
            self.sweep([[(x-.025,y,z) for x,y,z in glass],glass],g.glass)
            if self.mid:
                self.pipe(glass,.024,self.r,10,True)
                self.rod(wind(centre-w*.69,1.93),wind(centre+w*.67,2.071),.014,i)
        box(1.646,0,2.112,.132,1.812,.611,p,.039,rot=-.219)
        end=3.755 if long else 3.247 if wide else 3.024
        top=2.026 if wide else 1.877
        rows=[]
        for t,w,z in [(0,.858,1.885),(.112,.757,top),(.676,.687,top-.035),(.893,.66,top-.068),
                      (.958,.644,top-.096),(1,.601,top-.154)]:
            row=[(0,z),(.46*w,z-.008),(.772*w,z-.032),(.938*w,z-.081),(w,z-.167),(w,1.136),(.81*w,1.053)]
            rows.append([pt(1.472+(end-1.472)*t,y,u) for y,u in row+ [(-y,u) for y,u in row[:0:-1]]])
        self.sweep(rows,p)
        face=self.pad(pt(end-.026,0,1.33),1.242*dy,.798,.117,d,(1,0,0),.062)
        self.pad(pt(end+.034,0,1.346),1.124*dy,.682,.083,self.r,(1,0,0),.015)
        if self.mid:self.pipe(face,.024,p,12,True)
        for j in range(-7,8):
            if long:
                box(end+.061,0,1.346+j*.042,.043,1.125,.017,p)
            else:
                box(end+.061,j*.073,1.346,.026,.031,.662,p)
        if not long and not wide:
            for j in (-1,1):box(end+.079,0,1.323+j*.133,.025,1.175,.037,p)
        box(end+.164,0,.868,.201,2.377,.218,d,.044)
        for s in g.sides:
            wing=[(1.381,.996),(1.619,1.051),(1.796,1.413),(1.887,1.504),(2.081,1.539),
                  (end-.122,1.514),(end+.031,1.451),(end+.098,1.286)]
            self.sweep([[pt(x,y*s,z+h) for y,h in ((.565,0),(1.134,0),(1.176,-.028),(1.177,-.071),
                         (1.147,-.09),(.565,-.089))] for x,z in wing],p)
            if self.mid:
                path([(x,s*1.167,z-.02) for x,z in wing],.014,d)
                for j in range(10):
                    x=1.874+j*.042
                    box(x,s*(.736-.052*(x-1.865)),1.661,.022,.036,.17,d)
            for x,r,c in [(end+.093,.147,d),(end+.116,.112,i),(end+.135,.091,g.lamp)]:
                self.rod(pt(x-.117,s*.89,1.243),pt(x,s*.89,1.243),r,c,36)
            self.rod(pt(end-.106,1.079*s,1.312),pt(end+.014,1.079*s,1.312),.046,g.rgb('bc6829'),18)
            if self.mid:
                for j in range(-2,3):
                    box(end+.157,s*.89+j*.054,1.247,.019,.012,.254,i)
                box(end+.157,s*.89,1.233,.02,.282,.016,i)
        box(end+.273,0,.875,.024,.47,.129,i)


def van(g,store=False):
    m=Skin(g)
    p,d,i=m.p,m.d,m.i
    if store:
        cargo(g,cab_only=True)
    else:
        m.six()
        m.cab()
    front=.519 if store else .477
    rear=-3.636 if store else -3.514
    mid=(front+rear)*.5
    length=front-rear
    w=1.173 if store else 1.197
    z=2.982 if store else 3.084
    half=[(0,3.376),(.647,3.355),(.881,3.304),(w,z),(w,1.388),(w-.052,1.329)]
    if store:
        half=[(0,3.299),(.531,3.26),(.791,3.208),(1.028,3.132),(w,z),(w,1.388),(w-.052,1.329)]
    profile=half+[(-y,t) for y,t in half[:0:-1]]
    rows=[[(x,y,t) for y,t in m.rolled(profile,.061)] for x in (rear,front)]
    m.sweep(rows,p)
    g.box(mid,0,1.271,length,2.306,.106,d,.029)
    for s in g.sides:
        g.box(mid,s*w,1.363,length,.063,.088,d,.011)
        g.box(mid,s*w,z-.035,length,.05,.057,d)
        if m.mid:
            m.pipe(rows[(s+1)//2],.022,d,10,True)
        if store:
            m.window(-.146,s*w,2.668,.556,.424,s)
            for j,x in enumerate((-1.187,-2.654)):
                y=w*s
                m.pad((x,y,2.097),1.377,1.109,.057,i,(0,s,0))
                m.pad((x,y+s*.021,2.097),1.326,1.056,.049,d,(0,s,0))
                for v in (-1,1):
                    g.box(x+v*.33,y+s*.051,2.095,.645,.021,1.019,p,.012)
                    g.box(x+v*.089,y+s*.086,2.103,.041,.049,.19,i,.013)
                    if m.mid:
                        for a in (-1,1):
                            g.box(x+v*.624,y+s*.087,2.096+a*.355,.107,.064,.054,g.edge)
            if m.mid:
                for j in range(5):
                    g.box(-.168,s*(w+.021),1.816+j*.064,.529,.055,.034,d)
        else:
            for x in (-.282,-1.18,-2.068):
                m.window(x,w*s,2.676,.602,.481,s)
                m.window(x,1.04*s,3.194,.631,.301,s,.82)
            if s==1:
                m.pad((-2.88,w,2.185),.851,1.521,.042,i,(0,s,0))
                m.pad((-2.88,w+.023,2.185),.807,1.48,.046,p,(0,s,0))
                m.window(-2.88,w+.047,2.652,.498,.401,s)
                g.box(-2.597,w+.092,2.097,.169,.068,.032,g.edge)
            else:
                m.pad((-2.895,-w,1.924),.769,.654,.054,d,(0,s,0))
                m.pad((-2.895,-w-.022,1.924),.736,.618,.045,p,(0,s,0))
            for x in (-2.46,-1.635,-.722,.318):
                g.box(x,s*(w+.006),2.216,.024,.021,1.617,d)
        g.box(rear+.078,s*.951,1.191,.229,.384,.145,i,.032)
        g.box(rear-.046,s*.951,1.191,.03,.279,.104,g.red,.012)
        if m.fine:
            for j in range(19):
                x=rear+.078+(length-.156)*j/18
                g.rod((x,s*w,1.368),(x,s*(w+.044),1.368),.012,g.edge,7)
    for y in ((-.469,.469) if store else (-.436,)):
        m.pad((rear,y,2.239),.944,1.682,.064,i,(-1,0,0))
        m.pad((rear-.021,y,2.239),.894,1.638,.052,p,(-1,0,0))
        g.box(rear-.062,y+.314,2.205,.068,.147,.048,g.edge)
        if m.mid:
            for z in (1.595,2.221,2.873):
                g.box(rear-.077,y-.411,z,.079,.157,.062,i,.01)
    if not store:
        for y in (.423,.925):
            g.rod((rear-.131,y,1.049),(rear-.131,y,3.188),.022,d)
            for z in (1.37,2.979):
                g.rod((rear,y,z),(rear-.131,y,z),.022,d)
        for j in range(8):
            g.rod((rear-.131,.423,1.119+j*.275),(rear-.131,.925,1.119+j*.275),.019,i)
        g.rod((.224,-.858,3.442),(.224,.858,3.442),.136,g.fabric,32)
        for y in (-.561,.561):
            g.rod((.224,y-.055,3.442),(.224,y+.055,3.442),.144,d,30)
    else:
        g.box(-2.526,0,3.303,.821,1.091,.086,d,.042)
        g.box(-2.526,0,3.359,.768,1.021,.043,p,.021)


def bowser(g):
    m=Skin(g)
    m.six()
    m.cab()
    n=(64,32,16)[g.lod]
    def cross(x,k):
        return [(x,1.065*k*cos(tau*j/n),1.965+.688*k*sin(tau*j/n)) for j in range(n)]
    m.sweep([cross(x,k) for x,k in ((-3.796,.42),(-3.762,.716),(-3.689,.909),(-3.593,.98),
             (-3.482,1),(.206,1),(.363,.963),(.453,.841),(.486,.517))],m.p)
    for x in (-3.19,-1.718,-.29):
        m.sweep([cross(x-.037,1.012),cross(x+.037,1.012)],m.d)
        g.box(x,0,1.352,.196,1.561,.18,m.i,.036)
    for s in g.sides:
        g.box(-1.671,s*1.049,1.381,4.336,.281,.154,m.d,.022)
        g.rod((-3.673,s*1.112,1.543),(.373,s*1.112,1.543),.071,m.p,28)
        g.box(-3.739,s*.867,1.208,.158,.351,.115,m.i,.018)
        g.box(-3.829,s*.871,1.208,.032,.231,.076,g.red)
        m.pad((-.06,s*1.019,1.948),.828,.852,.122,m.d,(0,s,0),.073)
        m.pad((-.06,s*1.09,1.948),.757,.777,.091,m.p,(0,s,0))
        g.box(-.064,1.134*s,2.227,.211,.034,.023,m.i)
    for x in (-1.479,-.956):
        m.pipe([(x,-1.173,1.112),(x,-1.17,2.064),(x,-1.081,2.339),
                (x,-.799,2.641),(x,-.449,2.752),(x,-.428,2.559)],.022,m.i)
    for y,z in ((1.171,1.24),(1.171,1.525),(1.171,1.806),(1.168,2.094),(1.06,2.364),(.822,2.619)):
        g.rod((-1.479,-y,z),(-.956,-y,z),.018,g.edge)
    for z,r,h,c in ((2.635,.372,.156,m.d),(2.726,.399,.053,m.p),(2.766,.305,.031,m.d)):
        g.disc(-1.694,0,z,r,h,c,48)


BODIES={'9v210m3':van,'zip2':lambda g:van(g,True),'propellant_tanker':bowser}

def tractor(g):
    m=Skin(g)
    g.chassis()
    g.box(0,0,1.061,6.748,3.078,.174,m.p,.059)
    g.box(-.008,0,.846,6.19,1.978,.549,m.d,.131,.971)
    m.cab(dx=-.074,dy=1.283,dz=.159,style='tractor')
    g.box(-1.428,0,1.259,3.897,2.852,.168,m.d,.045)
    for s in g.sides:
        for j in range(3):
            g.box(-1.428,1.381*s,1.434+j*.181,3.896,.083,.168,m.p,.01)
            g.box(-1.428+1.911*s,0,1.434+j*.181,.074,2.708,.169,m.p)
        for j in range(5):
            x=.446-j*.94
            g.box(x,s*1.433,1.601,.077,.052,.618,m.d)
            if m.mid:
                g.rod((x-.09,s*1.466,1.345),(x+.09,s*1.466,1.345),.026,m.i)
                for z in (1.425,1.786):
                    g.rod((x,1.454*s,z),(x,1.477*s,z),.016,g.edge,7)
        g.box(-3.392,1.196*s,1.173,.154,.203,.096,g.red,.012)
        g.box(2.49,1.269*s,1.29,1.105,.454,.274,m.p,.091)
        if m.mid:
            for j in range(3):
                g.box(.751,1.354*s,1.133-j*.16,.357,.361,.043,m.i)
            m.pipe([(.614,s*1.279,1.102),(.614,s*1.279,1.872),(.801,s*1.279,1.931)],.021,m.d)
    # Dished canvas between hoop stations. Back curtain hangs below the last hoop.
    sections=[]
    steps=(32,12,4)[g.lod]
    for j in range(steps+1):
        t=j/steps
        sag=.049*sin(4*pi*t)**2
        row=[(1.383,1.846),(1.362,2.403),(1.341,2.504),(1.273,2.559),(.617,2.706),(0,2.739)]
        sections.append([(-3.357+3.864*t,y*(1-sag*.347),z-sag) for y,z in row+
                         [(-y,z) for y,z in row[-2::-1]]])
    m.sweep(sections,g.fabric)
    if m.mid:
        for j in range(5):
            m.pipe(sections[j*steps//4],.015,g.sand)
        for s in g.sides:
            m.pipe([r[0 if s>0 else -1] for r in sections],.018,m.d)


def pontoon(g):
    m=Skin(g)
    m.six(True)
    m.cab(dx=.818,dy=1.177,dz=.185,style='long')
    for side in g.sides:
        g.box(4.372,.49*side,1.074,1.094,.168,.236,m.i,.031)
    g.box(-1.824,0,1.496,6.508,2.013,.132,m.d,.067)
    for s in g.sides:
        g.box(-1.789,s*1.096,1.572,6.385,.212,.172,m.i,.035)
        g.box(-4.937,s*1.201,1.356,.177,.413,.139,m.i)
        g.box(-5.038,s*1.201,1.356,.032,.292,.088,g.red)
        # Folded floating deck. Crown, outer curved skin and flat inner returns.
        row=[(.021,1.675),(1.361,1.675),(1.489,1.796),(1.515,2.099),
             (1.47,2.353),(1.357,2.653),(1.183,2.947),(.928,3.171),(.72,3.303),(.021,3.303)]
        def section(x,amount):
            return [(x,s*(y+amount*(y-.08)),z+(z-2.34)*amount) for y,z in m.rolled(row,.082)]
        m.sweep([section(-5.036,-.022),section(-4.977,0),section(1.258,0),section(1.335,-.036)],m.p)
        for j in range(12):
            x=-4.92+j*.554
            m.sweep([section(x-.023,.013),section(x+.023,.013)],m.d)
            if m.mid:
                g.box(x,s*1.488,1.965,.117,.091,.271,m.i,.026)
                g.box(x,s*1.549,1.893,.135,.046,.056,g.rgb('914d36'),.012)
        for y in (.116,.762):
            g.box(-5.086,s*y,2.474,.119,.084,1.427,m.d,.023)
        for z in (1.773,2.64,3.199):
            g.box(-5.081,s*.519,z,.081,.995,.066,m.d)
        for z in (1.893,2.331,2.928):
            g.rod((-5.046,s*.418,z),(-5.108,s*.418,z),.112,m.i,24)
            g.rod((-5.101,s*.418,z),(-5.133,s*.418,z),.077,m.p,24)
        if m.mid:
            m.pipe([(-5.149,s*.66,2.731),(-5.177,s*.62,2.821),(-5.177,s*.324,2.821),
                    (-5.149,s*.271,2.731)],.028,m.i)

BODIES.update(at_t_tractor=tractor,pmp_pontoon_park=pontoon)

def shelter(g):
    m=Skin(g)
    f,d=g.fabric,g.tint(g.fabric,.692)
    steps=(72,24,12)[g.lod]
    # Radial tension creases at the bay joints, and a second, scalloped fly.
    def cloth(t):
        x=t*12-6
        sag=sin(6*pi*t)**2
        row=[]
        for s in (1,-1):
            flank=[]
            for j in range((16,6,3)[g.lod]+1):
                a=j/(16,6,3)[g.lod]
                crease=.034*sin(x*14+a*5*s)*sin(pi*a)+.022*sin(24*x-a*10)*a
                y=3.012-.53*a-.107*sag*sin(pi*a)+crease
                flank.append((x,s*y,.031+a*2.241-.084*a*sag))
            row+=flank if s>0 else [(x,0,3.398-.05*sag)]+flank[::-1]
        return row
    rows=[cloth(j/steps) for j in range(steps+1)]
    m.sweep(rows,f)
    sheet=[]
    for j in range(steps+1):
        t=j/steps
        x=12.48*t-6.24
        sag=sin(6*pi*t)**2
        edge=2.298-.196*sag
        outline=[(2.846,edge-.049),(2.797,edge+.061),(2.437,2.437-.085*sag),
                 (1.533,2.827-.112*sag),(.122,3.479-.062*sag),(0,3.508-.062*sag)]
        poly=outline+[(-y,z) for y,z in outline[-2::-1]]
        sheet.append([(x,y,z) for y,z in poly]+[(x,y,z-.047) for y,z in poly[::-1]])
    m.sweep(sheet,f)
    for j in range(7):
        x=-5.976+j*1.992
        if m.mid:
            m.pipe(sheet[j*steps//6][:11],.019,d)
            m.pipe(rows[j*steps//6],.021,d)
        for s in g.sides:
            pole=(x,s*2.742,2.33)
            foot=(x+.25*(j-3),s*4.06,.067)
            g.rod(pole,foot,.014,g.sand)
            g.rod(foot,(foot[0],foot[1]+s*.086,.24),.028,m.i)
            if m.mid:
                m.pipe([(x,s*2.488,2.223),pole,(x,s*2.76,2.131)],.031,d)
    for s in g.sides:
        m.pipe([r[0 if s>0 else 10] for r in sheet],.022,d)
        m.pipe([r[0 if s>0 else -1] for r in rows],.031,d)
        for x in (-5,-3,-1,1,3,5):
            # Rolled canvas shutters over inset mesh. Follow the lean of each wall.
            def pane(y,w,h,c):
                m.sweep([[(x+u,s*(y-.244*v+k),1.321+v) for u,v in
                          [(-w,-h),(w,-h),(w,h),(-w,h)]] for k in (0,.028)],c)
            pane(2.706,.584,.348,d)
            pane(2.733,.511,.277,g.rgb('353833'))
            g.rod((x-.607,s*2.704,1.687),(x+.607,s*2.704,1.687),.081,f,20)
            if m.mid:
                for u in (-.422,.4):
                    g.rod((x+u-.025,s*2.704,1.687),(x+u+.025,s*2.704,1.687),.086,d,16)
                for v in (-.103,.103):
                    g.rod((x-.511,s*(2.774-v*.244),1.321+v),(x+.511,s*(2.774-v*.244),1.321+v),.011,d)
                for u in (-.187,.187):
                    g.rod((x+u,s*2.845,1.036),(x+u,s*2.71,1.603),.014,d)
        g.box(6.028*s,0,1.084,.092,1.972,2.168,g.rgb('24221b'),.026)
        for sign in g.sides:
            g.rod((6.434*s,.982*sign,0),(6.434*s,.982*sign,2.124),.032,m.i)
            g.rod((6.434*s,.982*sign,2.108),(6.811*s,1.71*sign,.021),.013,g.sand)
            g.box(6.213*s,sign*.977,1.079,.454,.057,2.158,d)
            g.box(6.029*s,sign*1.67,1.264,.074,.892,.657,d)
            g.box(6.082*s,sign*1.67,1.264,.041,.788,.545,g.rgb('343531'))
            g.rod((6.136*s,sign*1.67-.48,1.612),(6.136*s,sign*1.67+.48,1.612),.066,f,20)
        m.sweep([[(x*s,y,z) for y,z in [(-1.106,2.117),(0,2.389),(1.106,2.117),
                 (1.106,2.061),(0,2.333),(-1.106,2.061)]] for x in (5.982,6.534)],f)
        m.sweep([[(x*s,y,z) for y,z in [(-.356,2.618),(.356,2.618),(0,3.084)]]
                 for x in (6.006,6.073)],m.i)
    g.use('Flap',(6.083,-.964,1.062),'Z')
    flap=[]
    for j in range(25):
        y=-.964+j*.059
        x=6.124+.043*sin(j*1.621)
        flap.append([(x,y,.041+.028*cos(j)),(x+.034,y,.041+.028*cos(j)),
                     (x+.034,y,2.137),(x,y,2.137)])
    m.sweep(flap,f)
    g.use()


def generator(g):
    m=Skin(g)
    p,d,i=m.p,m.d,m.i
    for j,x in enumerate((-1.524,1.274)):
        g.rod((x,-.961,.418),(x,.961,.418),.068,i)
        for s in g.sides:
            g.wheel(x,.909*s,.418,.412,.296,s,False,j)
            for k in range(3):
                g.box(x,.7*s,.523+.029*k,.739+k*.094,.089,.031,i)
    g.box(-.185,0,.936,4.611,2.206,.154,d,.043)
    for s in g.sides:
        g.box(-.176,.615*s,.781,4.502,.144,.206,i,.017)
        g.rod((1.413,.61*s,.656),(2.894,0,.557),.071,d)
    g.rod((2.712,0,.574),(3.073,0,.537),.087,i)
    g.box(-.185,0,1.576,4.566,2.109,1.161,p,.047)
    # Continuous bowed roof, rolled drip line and shallow end panels.
    n=(30,14,8)[g.lod]
    arch=[(1.092*cos(pi*j/n),2.127+.483*sin(pi*j/n)) for j in range(n+1)]
    m.sweep([[(x,y,z) for y,z in arch] for x in (-2.511,2.14)],g.tint(p,1.234))
    for s in g.sides:
        g.box(-.18,1.078*s,2.129,4.662,.054,.051,d)
        g.box(-.179,1.076*s,1.033,4.606,.053,.07,d)
        for j,(x,w) in enumerate(((-1.737,1.171),(-.575,.989),(.415,.859),(1.446,1.039))):
            m.pad((x,s*1.055,1.586),w,1.026,.046,i,(0,s,0))
            m.pad((x,s*1.077,1.586),w-.047,.977,.034,p,(0,s,0))
            if s==-1 and j in (0,3):
                g.box(x,s*1.108,1.604,w*.809,.028,.694,m.r)
                for k in range(11):
                    g.box(x,s*1.141,1.311+.061*k,w*.805,.058,.032,d)
            elif m.mid:
                for a in (-1,1):
                    g.box(x+a*.242,s*1.115,1.618,.036,.027,.79,d)
            g.box(x+.373*w,s*1.143,1.593,.053,.072,.146,i,.015)
            if m.mid:
                for a in (-1,1):
                    g.box(x-.478*w,s*1.13,1.592+a*.377,.101,.071,.053,g.edge)
        for x in (-2.476,2.122):
            m.pipe([(x,y,z) for y,z in arch],.018,d)
            g.box(x,s*.796,.947,.101,.241,.105,g.red,.014)
    for x,s in ((-2.468,-1),(2.098,1)):
        m.pad((x,0,1.563),1.388,1.017,.071,d,(s,0,0))
        m.pad((x+.024*s,0,1.563),1.295,.961,.057,p,(s,0,0))
        if m.mid and s<0:
            g.box(x+.079*s,0,1.586,.043,.986,.664,i)
            for j in range(15):
                g.box(x+.108*s,-.466+j*.066,1.586,.047,.028,.664,d)
    # Front stowage rack and end panel follow the two Tajikistan views.
    g.box(2.171,0,1.819,.086,1.113,1.125,d,.037)
    g.box(2.228,0,1.816,.042,.986,1.039,p,.027)
    g.box(2.255,0,1.836,.029,.715,.717,d,.014)
    for j in range(4):
        g.rod((2.351,-.959,1.104+j*.097),(2.351,.959,1.104+j*.097),.05,g.sand,20)
    for y in (-.782,0,.782):
        g.box(2.354,y,1.248,.137,.037,.408,i)
    g.rod((2.385,.358,1.411),(2.385,.358,2.347),.061,i,26)
    g.rod((2.385,.358,1.563),(2.385,.358,2.167),.119,g.rgb('846543'),36)
    g.rod((2.385,.358,2.347),(2.435,.287,2.369),.066,i,18)
    for x in (.418,.697):
        m.pipe([(x,1.102,.876),(x,1.217,.883),(x,1.217,2.025),(x,1.097,2.109)],.018,d)
    for j in range(5):
        z=1.013+j*.233
        g.rod((.418,1.217,z),(.697,1.217,z),.015,g.edge)
    g.box(1.591,1.152,1.961,.412,.052,.224,i,.021)
    g.rod((1.614,1.184,1.952),(1.614,1.26,1.952),.098,d,24)


BODIES.update(cp_tent=shelter,diesel_generator=generator)

def broadcast(g):
    m=Skin(g)
    cream=g.rgb('b7b2a0')
    oxide=g.rgb('904638')
    concrete=g.rgb('878377')
    g.box(0,0,.129,1.511,1.511,.258,concrete,.111,.929)
    def corner(j,t):
        a=j*tau/3
        r=.546-.012*t
        return (r*cos(a),r*sin(a),.285+t*.956)
    for j in range(3):
        x,y,_=corner(j,0)
        g.disc(x,y,.308,.182,.132,m.i,18)
        for k in range(15):
            c=oxide if (k//3)%2==0 else cream
            a,b=corner(j,k),corner(j,k+1)
            g.rod(a,b,.047,c,14)
            g.rod(a,corner(j+1,k),.022,c)
            g.rod(a,corner(j+1,k+1),.024,c)
            if m.mid:
                g.rod(b,corner(j+1,k),.017,c)
                if k%3==0:
                    g.disc(*a,.088,.077,m.i)
        for k in (7,13):
            a=corner(j,k)
            b=(x*5.8,y*5.8,.158)
            g.rod(a,b,.012,m.i,8)
            g.disc(*b,.106,.316,concrete)
        g.rod(corner(j,15),corner(j+1,15),.035,oxide)
    for s in g.sides:
        g.rod((-.329,s*.154,.256),(-.274,s*.154,14.761),.024,m.i)
    if m.mid:
        for j in range(46):
            x=-.329+.055*j/46
            z=.502+j*.307
            g.rod((x,-.16,z),(x,.16,z),.016,cream)
    g.disc(0,0,14.683,.612,.113,m.i,24)
    g.disc(0,0,15.31,.067,1.248,cream)
    g.disc(0,0,15.988,.105,.142,g.red)
    g.use('Pennant',(0,0,15.587),'Z')
    m.sweep([[(x,y,z) for y,z in [(v-.014,h),(v+.014,h),(v+.014,15.819),(v-.014,15.819)]]
             for x,v,h in ((0,0,15.386),(.218,.071,15.422),(.454,0,15.519),
                           (.727,-.093,15.636),(1.119,.039,15.773))],oxide)
    g.use()

BODIES['antenna_mast']=broadcast
