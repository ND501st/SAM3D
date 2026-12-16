"""Original road vehicle bodies for the scenery gallery. Metres, X forward, Y left."""
from math import cos,sin,pi,tau
from field_service import Skin
from service_bodies import cargo

def pickup(g):
    m=Skin(g)
    p,d,i,r=m.p,m.d,m.i,m.r
    box,rod=g.box,g.rod
    chrome=g.rgb('adaeaa')
    black=g.rgb('171e20')
    trim=g.rgb('b79b6b')
    # Long-bed layout. The two ends use different fender returns and a separate body seam.
    front,rear=1.50,-1.31
    box(-.011,0,.519,4.33,.779,.202,i,.063)
    for s in g.sides:
        box(-.06,s*.414,.503,4.419,.083,.161,d,.028)
    for j,x in enumerate((rear,front)):
        rod((x,-.713,.401),(x,.713,.401),.061,i,24)
        rod((x,-.176,.401),(x,.12,.401),.14,i,20,.114)
        for s in g.sides:
            if m.mid:
                for k in range(3):
                    box(x,.434*s,.305+k*.022,.804+k*.148,.064,.022,i)
                rod((x+.161,s*.499,.357),(x-.127,.502*s,.703),.042,d)
            g.use('Wheel_%s_%02d'%('L' if s>0 else 'R',j),(x,.711*s,.401),'Y')
            def hub(a,b,radius,c,count=32,end=None,dx=0,dz=0):
                rod((x+dx,s*(.711+a),.401+dz),(x+dx,s*(.711+b),.401+dz),radius,c,count,end)
            count=(56,28,16)[g.lod]
            profile=[(-.097,.211),(-.124,.243),(-.132,.316),(-.12,.361),(-.091,.389),
                     (.091,.389),(.12,.361),(.132,.316),(.124,.243),(.097,.211)]
            m.sweep([[(x+rr*cos(tau*k/count),s*(.711+v),.401+rr*sin(tau*k/count))
                      for k in range(count)] for v,rr in profile],r)
            hub(-.09,.102,.218,i)
            hub(.101,.117,.203,chrome,48,.19)
            hub(.114,.121,.155,d)
            hub(.118,.144,.091,chrome,32,.067)
            hub(.142,.176,.047,i,16)
            if m.mid:
                m.bead(x,s*.83,.401,.212,.012,.011,chrome,44,7)
                m.bead(x,s*.841,.401,.279,.006,.005,r,52,6)
                for k in range(6):
                    a=k*tau/6
                    hub(.121,.135,.022,black,14,None,.128*cos(a),.128*sin(a))
                    hub(.129,.155,.012,g.edge,6,None,.072*cos(a+.48),.072*sin(a+.48))
            if m.fine:
                for k in range(42):
                    for side in (-1,0,1):
                        a=tau*(k+.34*(side==0))/42
                        box(x+.389*sin(a),.711*s+.068*side,.401+.389*cos(a),
                            .044,.062,.022,r,.005,rot=a)
            g.use()
    # Stamped doors and arch lips. Extrude each side in x with a wheel-shaped lower boundary.
    box(.413,0,.917,1.119,1.583,.58,p,.07)
    box(1.615,0,.983,1.291,1.061,.468,p,.095)
    box(2.189,0,.682,.147,1.197,.134,d,.025,.923)
    box(2.232,0,.63,.071,.713,.052,i,.016)
    box(-1.237,0,.863,2.226,1.051,.105,d,.033)
    for u,w in ((-2.085,.542),(-.491,.634)):
        box(u,0,.863,w,1.559,.105,d,.033)
    for s in g.sides:
        for x in (rear,front):
            left,right,top=(-2.341,-.171,1.28) if x==rear else (.924,2.266,1.261)
            n=(24,12,6)[g.lod]
            outline=[(left,.656),(x-.509,.641)]
            for k in range(n+1):
                a=pi*(1-k/n)
                outline.append((x+.458*cos(a),.676+.297*sin(a)**.72))
            outline.extend([(x+.508,.642),(right,.651)])
            lines=[]
            for u,z in outline:
                t=(u-left)/(right-left)
                h=top-.05*t*t if x==front else top
                w=.824-.025*abs(t*2-1)**4
                lines.append([(u,s*y,v) for y,v in [(.543 if x==front else .708,z),(w-.012,z),
                    (w+.006,z+.041),(w+.009,z+.097),(w+.009,h-.111),(w,h-.034),
                    (w-.024,h),(.53 if x==front else .708,h)]])
            m.sweep(lines,p)
            lip=outline[1:-1]
            m.sweep([[(u,s*y,z+dz) for y,dz in [(.57,0),(.823,0),(.873,.019),(.876,.038),(.85,.063),(.805,.07),(.57,.032)]]
                     for u,z in lip],d)
            if m.mid:
                m.pipe([(u,.871*s,z+.036) for u,z in lip],.009,p)
                m.pipe([(u,.588*s,z-.009) for u,z in lip],.024,r)
                box(x-.495,s*.735,.485,.032,.277,.351,r,.011,rot=.113)
        # Inner bed tubs, cap rail, tie loops and pressed belt line.
        box(-1.31,s*.622,.973,1.018,.213,.129,d,.052)
        box(-1.25,.779*s,1.292,2.209,.119,.035,p,.011)
        box(-1.25,.843*s,1.17,2.157,.023,.039,d)
        box(-1.25,.858*s,1.194,2.139,.011,.012,trim)
        box(-.154,s*.771,.945,.023,.093,.571,i)
        box(.386,.811*s,.911,1.055,.054,.541,p,.021)
        box(.393,.803*s,.664,1.092,.074,.06,d,.022)
        box(.396,.847*s,1.169,1.071,.02,.041,d)
        box(.396,.855*s,1.195,1.067,.012,.012,trim)
        if m.mid:
            m.pipe([(u,s*.842,z) for u,z in [(-.106,1.239),(-.106,.733),(-.043,.704),
                    (.878,.704),(.933,.752),(.933,1.216)]],.007,i)
            box(.017,s*.849,1.115,.157,.037,.049,i,.012)
            box(.017,s*.873,1.124,.136,.018,.023,chrome)
            rod((.074,.841*s,1.049),(.074,.855*s,1.049),.015,chrome,12)
            for x in (-2.187,-1.45,-.709,-.291):
                m.pipe([(x-.04,s*.838,1.264),(x-.026,s*.872,1.237),
                        (x+.026,s*.872,1.237),(x+.04,s*.838,1.264)],.008,g.edge)
        # The cab narrows above the shoulder. The side glass follows the rake.
        def wall(x,z,offset=0):
            return (x,s*(.812-.153*(z-1.206)+offset),z)
        poly=[(-.137,1.183),(-.056,1.741),(.622,1.741),(.998,1.214)]
        m.sweep([[wall(x,z,v) for x,z in poly] for v in (-.048,.009)],p)
        loop=m.rolled([(.044,1.244),(.088,1.685),(.594,1.685),(.883,1.244)],.042)
        m.sweep([[wall(x,z,v) for x,z in loop] for v in (.009,.022)],g.glass)
        if m.mid:
            m.pipe([wall(x,z,.026) for x,z in loop],.017,r,10,True)
            rod(wall(.649,1.247,.03),wall(.621,1.641,.03),.014,d)
            m.pipe([wall(.746,1.253,.026),(.789,.986*s,1.277),(.781,1.003*s,1.394)],.014,i)
            m.pad((.775,1.002*s,1.417),.17,.127,.026,i,(1,0,0),.048)
            m.pad((.776,1.002*s,1.417),.152,.109,.021,chrome,(-1,0,0),.009)
            box(1.982,.845*s,1.099,.115,.023,.043,g.rgb('bf652a'))
        # Inner wheel wells close the sight line across the bed and frame.
        for x in (rear,front):
            n=(24,12,6)[g.lod]
            m.sweep([[(x+.491*cos(pi*k/n),s*y,.498+.491*sin(pi*k/n)) for k in range(n+1)]
                     for y in (.502,.547)],i)
            box(x,s*.524,.802,.902,.062,.302,i,.029)
            if m.mid:
                for j in (-1,1):
                    box(x+.334*j,s*.557,.697,.024,.028,.223,d,.011)
        box(.392,s*.824,.719,1.068,.044,.035,d,.014)
        box(.398,s*.846,.744,1.061,.019,.009,g.edge)
        if m.mid:
            for j in (-1,1):
                box(.943,.852*s,.955+j*.127,.035,.029,.067,d,.012)
            box(-2.285,.859*s,1.111,.044,.023,.111,i,.009)
    # Crown, inset rear glass and angled windscreen.
    m.sweep([m.cross(x,z,w,h,.056) for x,z,w,h in [
        (-.105,1.718,.638,.018),(-.047,1.74,.743,.042),(.047,1.758,.764,.042),
        (.531,1.756,.762,.043),(.641,1.732,.747,.038),(.684,1.71,.713,.019)]],p)
    box(-.074,0,1.462,.086,1.493,.532,p,.032,rot=.135)
    m.pad((-.126,0,1.482),1.224,.397,.052,r,(-1,0,0),.021)
    m.pad((-.146,0,1.482),1.178,.351,.049,g.glass,(-1,0,0),.013)
    def screen(y,z):
        return (1.034-.72*(z-1.221)-.034*y*y,y*(1-.176*(z-1.22)),z)
    wind=[screen(y,z) for y,z in m.rolled([(-.783,1.227),(.783,1.227),(.783,1.711),(-.783,1.711)],.061)]
    m.sweep([[(x-.034,y,z) for x,y,z in wind],wind],g.glass)
    m.pipe(wind,.022,r,10,True)
    for s in g.sides:
        m.pipe([(.966,s*.782,1.219),(.635,s*.706,1.706)],.053,p,16)
        if m.mid:
            rod(screen(.33*s-.12,1.247),screen(.33*s+.245,1.302),.009,i)
            rod(screen(.33*s-.202,1.295),screen(.33*s+.267,1.311),.012,r)
            box(.283,.742*s,1.735,.72,.034,.019,g.edge)
    m.sweep([m.cross(x,z-.044,w,.057,.056) for x,z,w in
             [(.939,1.239,.768),(1.113,1.271,.791),(1.925,1.254,.787),(2.191,1.232,.777),(2.275,1.195,.744)]],p)
    for s in g.sides:
        m.pipe([(1.093,.581*s,1.278),(1.828,.573*s,1.269),(2.21,.533*s,1.242)],.009,d)
    # Recessed slats, round lamps in rectangular surrounds, rolled steel bumpers.
    m.pad((2.245,0,.976),1.597,.451,.071,p,(1,0,0),.038)
    m.pad((2.282,0,1.045),1.529,.272,.032,black,(1,0,0),.022)
    for j in range(-4,5):box(2.312,.119*j,1.048,.033,.018,.247,i)
    for j in (-1,0,1):box(2.318,0,1.051+.064*j,.022,.957,.013,i)
    box(2.343,0,.832,.135,1.726,.144,i,.045)
    box(2.416,0,.844,.021,1.505,.096,g.edge,.009)
    for s in g.sides:
        rod((2.301,.628*s,1.048),(2.329,.628*s,1.048),.109,chrome,36)
        rod((2.328,.628*s,1.048),(2.349,.628*s,1.048),.091,g.lamp,36,.08)
        box(2.432,.605*s,.852,.024,.161,.063,g.rgb('d67520'))
        box(-2.353,.746*s,1.036,.064,.121,.361,r,.022)
        for j,c in enumerate([g.red,g.lamp,g.rgb('da6526')]):
            box(-2.39,.746*s,.929+.107*j,.023,.104,.094,c,.011)
        box(-2.099,.849*s,.857,.132,.013,.044,g.red)
    for x in (-2.309,-.207):box(x,0,1.066,.064,1.497,.414,p,.015)
    box(-2.352,0,1.028,.031,1.344,.221,d,.012)
    box(-2.379,0,1.185,.041,.196,.041,chrome,.017)
    box(-2.382,0,.707,.12,1.641,.111,i,.028)
    if m.mid:
        for j in range(-5,6):box(-1.261,j*.099,.922,2.015,.048,.021,d)
        for x,z in ((2.446,.801),(-2.45,.704)):
            box(x,0,z,.018,.339,.124,g.chalk)
            for j in range(6):box(x+.014*(1 if x>0 else -1),(j-2.5)*.041,z,.012,.023,.076,i)

BODIES={'technical':pickup}


def vintage(g):
    """Narrow post-war cab with an arched bonnet, split windscreen and swept wings."""
    m=Skin(g)
    p,d,i,r=m.p,m.d,m.i,m.r
    rod,box=g.rod,g.box
    sections=[(.477,.678,1.01,2.074),(.498,.783,.951,2.267),(.594,.879,.916,2.368),
              (.747,.893,.921,2.417),(1.282,.876,.929,2.417),(1.417,.854,.978,2.397),
              (1.506,.832,1.006,2.318),(1.578,.802,1.063,1.931)]
    m.sweep([m.cross(x,(z+a)*.5,w,(a-z)*.5,.165) for x,w,z,a in sections],p)
    m.sweep([m.cross(x,h,w,b,.107) for x,h,w,b in [
        (.477,2.328,.677,.024),(.575,2.343,.861,.066),(.74,2.381,.899,.094),
        (1.278,2.38,.881,.098),(1.469,2.367,.834,.073),(1.517,2.357,.719,.031)]],p)
    def screen(y,z):
        return (1.667-.234*(z-1.879)-.114*abs(y),y,z)
    for s in g.sides:
        outline=m.rolled([(.022,1.907),(.766,1.89),(.733,2.283),(.028,2.331)],.089)
        pane=[screen(y*s,z) for y,z in outline]
        m.sweep([[(x-.031,y,z) for x,y,z in pane],pane],g.glass)
        m.pipe(pane,.026,d,10,True)
        if m.mid:
            rod(screen(.189*s,2.319),screen(.523*s,2.067),.011,i)
            rod(screen(.455*s,1.944),screen(.592*s,2.218),.013,r)
        door=m.rolled([(.582,.971),(1.457,.971),(1.513,1.859),(1.367,2.303),
                       (.699,2.322),(.592,2.173)],.127)
        side=[(x,s*.901,z) for x,z in door]
        m.sweep([[(x,s*.838,z) for x,y,z in side],side],p)
        if m.mid:m.pipe(side,.01,i,8,True)
        glass=m.rolled([(.674,1.888),(1.407,1.874),(1.326,2.265),(.739,2.255)],.103)
        m.sweep([[(x,y*s,z) for x,z in glass] for y in (.899,.915)],g.glass)
        m.pipe([(x,s*.914,z) for x,z in glass],.02,d,9,True)
        rod((1.221,s*.922,1.881),(1.181,s*.922,2.251),.011,i)
        box(.756,.933*s,1.749,.159,.052,.027,g.edge)
        box(1.033,.911*s,1.841,.88,.043,.029,d)
        box(1.048,.877*s,.796,1.123,.613,.077,d,.037)
        if m.mid:
            for j in range(4):box(1.035,s*(.949+.059*j),.841,1.01,.016,.014,i)
            for x in (.711,1.431):
                rod((x,s*.538,1.026),(x,s*1.058,.756),.032,i)
            m.pipe([(1.439,s*.906,1.824),(1.651,s*1.152,1.974),
                    (1.594,s*1.112,2.173),(1.451,s*.866,2.158)],.014,i)
            rod((1.621,1.157*s,2.114),(1.665,1.157*s,2.114),.098,i,28)
            rod((1.615,1.157*s,2.114),(1.622,1.157*s,2.114),.085,g.edge,28)
    # Tapered bonnet with a half-ellipse crown and a deep radiator recess.
    n=(26,14,8)[g.lod]
    rows=[]
    for x,w,h in [(1.372,.814,1.942),(1.622,.723,1.935),(1.83,.643,1.909),
                  (2.67,.583,1.861),(3.016,.546,1.819),(3.129,.526,1.77),(3.19,.494,1.651)]:
        row=[(x,w*cos(pi*j/n),h-.241+.241*sin(pi*j/n)) for j in range(n+1)]
        rows.append(row+[(x,-w,1.167),(x,w,1.167)])
    m.sweep(rows,p)
    m.pad((3.162,0,1.326),1.027,.867,.11,i,(1,0,0),.044)
    m.pad((3.205,0,1.326),.939,.802,.079,r,(1,0,0),.016)
    for j in range(-5,6):box(3.252,j*.085,1.331,.067,.032,.811,p,.015)
    box(3.349,0,.86,.177,2.381,.191,i,.021)
    for s in g.sides:
        path=[(1.368,.779),(1.526,.798),(1.637,.906),(1.811,1.241),
              (1.883,1.317),(2.014,1.388),(2.13,1.421),(2.407,1.444),
              (2.667,1.418),(2.915,1.368),(3.122,1.35),(3.194,1.319)]
        m.sweep([[(x,s*y,z+v) for y,v in [(.447,-.062),(1.127,-.062),(1.168,-.108),
                (1.211,-.085),(1.207,-.024),(1.156,.012),(.755,.024),(.447,0)]]
                for x,z in path],p)
        m.pipe([(x,s*1.196,z-.084) for x,z in path],.015,d)
        box(3.014,s*.838,1.438,.142,.087,.204,i)
        for a,b,rr,c in [(2.829,2.957,.066,d),(2.951,3.108,.142,p),(3.103,3.145,.139,i),
                         (3.145,3.162,.106,g.lamp)]:
            rod((a,.837*s,1.574),(b,.837*s,1.574),rr,c,36)
        box(3.112,s*.425,.992,.368,.126,.231,i,.022)
        if m.mid:
            for j in range(4):
                m.pipe([(1.932,.645*s,1.495+j*.052),(2.591,.601*s,1.495+j*.052)],.018,d)
            m.pipe([(1.723,.684*s,1.377),(1.778,.668*s,1.723),(1.934,.605*s,1.785)],.012,i)
            for v in (-1,1):
                m.pipe([(3.047,s*.837+v*.164,1.35),(3.173,s*.837+v*.157,1.589),
                        (3.068,s*.837+v*.114,1.727)],.013,i)
            for k in range(4):
                box(3.442,s*(.28+k*.099),.862,.023,.043,.036,g.edge)
    rod((1.574,0,1.92),(1.485,0,2.352),.026,p)

def frame(g,axles,radius,back,nose,track,width):
    """Ladder frame and leaf springs. Mudguards follow the rear tandem."""
    m=Skin(g)
    box,rod=g.box,g.rod
    for j,x in enumerate(axles):
        rod((x,-track,radius),(x,track,radius),.088,m.i,20)
        rod((x,-.217,radius),(x,.214,radius),.186,m.i,28,.137)
        for s in g.sides:
            g.wheel(x,s*track,radius,radius*.98,width,s,False,j)
            if m.mid:
                for k in range(5):
                    box(x,s*.505,radius+.117+.021*k,.696+.065*k,.092,.022,m.i)
                rod((x-.214,s*.609,.901),(x+.064,s*.609,radius),.039,m.d)
    for s in g.sides:
        box((nose+back)/2,.445*s,.933,nose-back,.162,.234,m.i,.027)
        for x in axles[:-1]:
            arc=[]
            for j in range(17):
                a=(j/8-1)*.91
                h=radius+(radius+.075)*cos(a)
                u=x+(radius+.075)*sin(a)
                arc.append([(u,s*y,z) for y,z in ((track-width*.71,h),(track+width*.67,h),
                            (track+width*.67,h+.031),(track-width*.71,h+.031))])
            m.sweep(arc,m.d)
            if m.mid:m.pipe([q[2] for q in arc],.017,m.i)
        box(axles[0]-radius-.079,track*s,.761,.045,width+.115,.667,m.r,.016,rot=.102)
    for j in range(7):
        box(back+.16+j*(nose-back-.32)/6,0,.974,.142,.852,.141,m.i)

def lockers(g,x,z,w,y,s):
    m=Skin(g)
    g.box(x,y*s,z,w,.431,.442,m.d,.037)
    m.pad((x,(y+.215)*s,z),w-.061,.382,.039,m.i,(0,s,0))
    m.pad((x,(y+.236)*s,z),w-.103,.345,.024,m.p,(0,s,0))
    g.box(x,(y+.279)*s,z+.089,.127,.043,.039,m.i)
    if m.mid:
        for d in (-1,1):g.box(x+d*.323*w,(y+.278)*s,z-.158,.1,.033,.043,g.edge)

def boxbody(g,front,rear,w,shape):
    """Three different coachbuilt van profiles with individual panel layouts."""
    m=Skin(g)
    p,d,i=m.p,m.d,m.i
    box,rod=g.box,g.rod
    length=front-rear
    x=(front+rear)*.5
    if shape=='arched':
        half=[(0,3.263),(.488,3.24),(.83,3.175),(1.054,3.069),(w,2.963),(w,1.294),(.971,1.251)]
        windows=[(-2.657,.621),(-1.793,.621),(-.928,.621)]
    elif shape=='hipped':
        half=[(0,3.302),(.541,3.284),(.637,3.249),(w,2.644),(w,1.35),(1.042,1.264)]
        windows=[(-2.884,.711),(-.462,.628)]
    else:
        half=[(0,3.221),(.773,3.221),(1.046,3.184),(w,3.014),(w,1.293),(.986,1.223)]
        windows=[(-2.908,.492),(-.312,.548)]
    profile=m.rolled(half+[(-y,z) for y,z in half[:0:-1]],.064)
    rows=[[(a,y,z) for y,z in profile] for a in (rear,front)]
    m.sweep(rows,p)
    for row in rows:m.pipe(row,.023,d,9,True)
    eave=half[-3][1]
    for s in g.sides:
        box(x,.566*s,1.166,length,.153,.202,i)
        box(x,w*s,1.331,length,.069,.119,d,.013)
        box(x,w*s,eave-.045,length,.067,.057,d)
        box(x,(w+.009)*s,1.456,length,.03,.031,g.edge)
        for a,width in windows:
            if s==1 and shape=='square' and a< -1:continue
            m.window(a,s*w,eave-.334,width,.401,s)
            box(a,s*(w+.047),eave-.086,width+.082,.086,.039,d,.012)
        if shape=='hipped':
            for a in (-3.12,-2.344,-1.562,-.782):
                m.window(a,s*(w-.252),2.924,.495,.339,s,.654)
            for j in range(3):
                a=-1.689+j*.121
                box(a,s*(w+.009),1.972,.049,.036,1.012,d)
        elif shape=='arched':
            for j in (-1,1):
                box(-.161,s*(w+.021),1.979+j*.388,.388,.053,.056,d)
            for j in range(7):
                box(-.166,s*(w+.034),1.741+j*.084,.353,.044,.027,i)
        else:
            for j in range(2):
                a=-2.198+j*.99
                m.pad((a,w*s,2.164),.96,1.259,.062,i,(0,s,0))
                m.pad((a,(w+.018)*s,2.164),.909,1.213,.044,d,(0,s,0))
                for k in range(8):
                    box(a,(w+.068)*s,2.235+.059*k,.733,.061,.029,p,.011)
                box(a+.336,s*(w+.073),1.877,.042,.072,.189,g.edge)
        for a in (front-.132,rear+.137):
            box(a,(w+.012)*s,(eave+1.37)/2,.041,.039,eave-1.37,d)
        if m.fine:
            for j in range(21):
                a=rear+.09+j*(length-.18)/20
                rod((a,s*(w+.021),1.325),(a,s*(w+.044),1.325),.013,g.edge,7)
        box(rear+.073,s*.81,1.139,.191,.401,.15,i,.016)
        box(rear-.037,s*.81,1.139,.044,.281,.109,g.red,.017)
    doors=[(-.421,.814),(.421,.814)] if shape=='hipped' else [(-.22,.977)]
    for y,width in doors:
        m.pad((rear,y,2.192),width,1.653,.057,i,(-1,0,0))
        m.pad((rear-.023,y,2.192),width-.056,1.594,.044,p,(-1,0,0))
        box(rear-.078,y+.264,2.131,.073,.16,.031,g.edge)
        for z in (1.622,2.091,2.827):
            box(rear-.079,y-.467*width,z,.078,.139,.067,i)
    if m.mid:
        y=0 if shape=='hipped' else .693
        for s in g.sides:
            m.pipe([(rear,y+s*.204,1.127),(rear-.201,y+s*.204,1.145),
                    (rear-.201,y+s*.204,3.289),(rear+.328,y+s*.204,3.289)],.023,i)
        for j in range(8):
            rod((rear-.201,y-.204,1.193+j*.266),(rear-.201,y+.204,1.193+j*.266),.019,d)
    if shape=='square':
        box(-1.919,0,3.244,1.066,1.243,.076,d,.027)
        for s in g.sides:box(-1.919,.479*s,3.301,.964,.066,.042,i)
    elif shape=='arched':
        for x in (-2.54,-.821):
            g.disc(x,.338,3.275,.171,.112,d,32)
            g.disc(x,.338,3.348,.216,.049,p,32)

def early_van(g):
    frame(g,(-2.405,-1.285,2.38),.537,-3.358,3.299,.93,.34)
    vintage(g)
    boxbody(g,.363,-3.439,1.162,'arched')
    for s in g.sides:lockers(g,-.031,.91,.981,.817,s)

def late_van(g):
    m=Skin(g)
    m.six(locker_shift=.112)
    m.cab()
    boxbody(g,.432,-3.514,1.145,'square')

def tall_van(g):
    cargo(g,cab_only=True,locker_shift=.145)
    boxbody(g,.461,-3.684,1.192,'hipped')

BODIES.update(p15=early_van,p19=late_van,p18=tall_van)

def displaced(g,offset,draw):
    """Move the whole subassembly including the animated wheel origins."""
    assert not g.parts['Hull'][0] and len(g.parts)==1
    draw()
    for name,part in g.parts.items():
        part[0][:]=[(x+offset,y,z) for x,y,z in part[0]]
        if name.startswith('Wheel_'):
            x,y,z=part[3]
            part[3]=(x+offset,y,z)

def board_deck(g,back,front,z,rows):
    m=Skin(g)
    box,rod=g.box,g.rod
    l=front-back
    x=(back+front)/2
    box(x,0,z-.079,l,2.307,.144,m.d,.043)
    for s in g.sides:
        box(x,s*1.133,z-.01,l,.104,.107,m.i,.016)
        box(back+.094,s*.919,z-.184,.213,.399,.153,m.i,.025)
        box(back-.024,s*.919,z-.183,.022,.297,.088,g.red,.009)
        box(back+.203,s*.93,z-.414,.079,.091,.466,m.i)
        for k in range(rows):
            box(x,s*1.127,z+.087+k*.162,l-.05,.066,.154,m.p,.014)
        for j in range(7):
            a=back+.084+j*(l-.168)/6
            box(a,s*1.172,z+rows*.075,.084,.071,.169*rows+.083,m.d,.01)
            if m.mid:
                rod((a-.087,s*1.209,z-.037),(a+.087,s*1.209,z-.037),.024,g.edge,12)
                for k in range(rows):
                    rod((a,s*1.203,z+.076+k*.162),(a,s*1.219,z+.076+k*.162),.012,g.edge,7)
        if m.mid:
            for j in range(4):
                a=back+.481+j*(l-.962)/3
                m.pipe([(a-.104,s*1.196,z-.042),(a-.078,s*1.204,z-.153),
                        (a+.078,s*1.204,z-.153),(a+.104,s*1.196,z-.042)],.014,m.i)
    box(back+.2,0,z-.618,.096,2.231,.083,m.d,.017)

def carrier(g):
    # Long wheelbase, drop-side steel bed, full-width headboard, transverse spare.
    m=Skin(g)
    frame(g,(-3.19,-1.93,3.521),.553,-4.247,4.267,.98,.371)
    m.cab(dx=1.181,dz=.018)
    board_deck(g,-4.361,.593,1.352,4)
    for j in range(4):
        g.box(.602,0,1.433+j*.162,.075,2.311,.15,m.p,.012)
    for s in g.sides:
        lockers(g,-.694,.893,.999,.849,s)
        lockers(g,.573,.893,1.074,.849,s)
        g.box(1.209,.641*s,1.174,.991,.099,.154,m.i)
        g.box(1.244,.569*s,1.553,.127,.072,.829,m.d)
    g.rod((1.042,0,1.769),(1.424,0,1.769),.557,m.r,52)
    g.rod((1.026,0,1.769),(1.459,0,1.769),.291,m.d,40)
    if m.mid:
        for k in range(32):
            a=tau*k/32
            y,z=.556*sin(a),1.769+.556*cos(a)
            g.rod((1.073,y,z),(1.391,y,z),.036,m.r,8)

def semi(g):
    # Short tractor and separate trailing bogie, with a gap under the middle of the deck.
    m=Skin(g)
    displaced(g,3.53,lambda:vintage(g))
    frame(g,(1.199,2.319,5.91),.526,.371,6.789,.931,.343)
    for s in g.sides:
        lockers(g,3.295,.856,.719,.789,s)
        g.box(-2.701,.579*s,.919,8.233,.142,.291,m.i,.023)
        g.box(-2.701,.579*s,.79,8.233,.202,.051,m.d)
        for k,x in enumerate((-5.994,-4.81)):
            g.wheel(x,.95*s,.484,.477,.361,s,False,k+3)
            g.box(x,s*.592,.623,.908,.117,.086,m.i,.014)
            g.box(x,.978*s,1.014,1.142,.476,.05,m.d)
            if s==1:g.rod((x,-.95,.484),(x,.95,.484),.071,m.i)
        g.box(-6.589,s*.976,.689,.046,.415,.687,m.r)
        lockers(g,-2.162,.743,1.122,.861,s)
        g.box(.245,s*.513,.697,.334,.254,.238,m.i)
    board_deck(g,-6.928,.564,1.181,0)
    for k in range(10):
        g.box(-6.687+.768*k,0,.985,.119,1.305 if k<4 else 2.18,.121,m.d,.012)

def plank(g):
    m=Skin(g)
    frame(g,(-3.171,-2.051,3.351),.514,-4.379,4.278,.934,.356)
    displaced_cab=1.103
    m.cab(dx=displaced_cab,dy=.982,dz=-.077)
    board_deck(g,-4.382,.643,1.19,1)
    for s in g.sides:
        lockers(g,-.879,.833,.997,.846,s)
        g.box(.511,.826*s,.858,1.393,.485,.454,m.p,.065)
        for a in (.068,.927):g.box(a,s*.826,.858,.044,.503,.466,m.i,.012)
        g.box(1.387,s*.629,1.076,.468,.117,.128,m.i)
        g.box(1.206,s*.828,1.26,.765,.501,.224,m.d,.045)
        if m.mid:
            g.rod((1.45,s*.961,1.214),(1.45,s*.961,1.436),.041,m.i)

def utility_deck(g):
    m=Skin(g)
    displaced(g,.312,lambda:cargo(g,cab_only=True,locker_shift=.145))
    board_deck(g,-3.969,.411,1.405,0)
    for s in g.sides:
        g.box(-3.553,s*.44,.956,.886,.152,.224,m.i)
        g.box(-3.132,s*.891,1.298,1.213,.564,.074,m.d)
        g.box(-1.302,s*1.126,1.326,3.251,.143,.176,m.p,.031)
        if m.mid:
            for j in range(4):
                a=-2.519+j*.743
                g.box(a,s*1.202,1.32,.719,.021,.141,m.d,.01)
                g.box(a,s*1.22,1.359,.116,.029,.031,g.edge)

BODIES.update(tzm_9t217=carrier,s75_transloader=semi,s125_transloader=plank,kub_transloader=utility_deck)
