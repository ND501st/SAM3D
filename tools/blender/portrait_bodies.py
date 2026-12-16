"""Original exterior artwork. Shapes in scene space, traced from archive views.
No mechanical internals. The two subjects have independent profiles and surfacing.
"""
from math import cos, sin, tau, pi, atan2, hypot
from field_service import Skin
from carrier_bodies import rim, shoes


def plan(m, layers, colour):
    m.sweep([[(x,y,z) for x,y in pts] for z,pts in layers],colour)


def outline(back,front,width,tail,nose):
    return [(front,width-nose),(front-nose,width),(back+tail,width),(back,width-tail),
            (back,tail-width),(back+tail,-width),(front-nose,-width),(front,nose-width)]


def profile(m,path,a,b,colour):
    m.sweep([[(x,y,z) for x,z in path] for y in (a,b)],colour)


def line(m,a,b,r,c):
    if m.mid:m.rod(a,b,r,c,10)


def hand(m,x,y,z,l,s,rise=.088):
    pts=[(x-l*.5,y,z),(x-l*.46,y+.061*s,z+rise*.8),(x-l*.38,y+.069*s,z+rise),
         (x+l*.38,y+.069*s,z+rise),(x+l*.46,y+.061*s,z+rise*.8),(x+l*.5,y,z)]
    m.pipe(pts,.016,m.p)


def btr(m,post=False):
    g=m.g
    p,d,i,b,r=m.p,m.d,m.i,g.box,m.rod
    for j,x in enumerate((-2.42,-.85,.95,2.53)):
        r((x,-1.17,.667),(x,1.17,.667),.084,i,20)
        for s in g.sides:
            g.wheel(x,s*1.16,.667,.65,.421,s,False,j)
            if m.mid:
                # Domed painted centre, with a broad pressed flange over the hub.
                g.use('Wheel_%s_%02d'%('L' if s<0 else 'R',j))
                r((x,1.391*s,.667),(x,1.431*s,.667),.224,p,32,.19)
                r((x,1.426*s,.667),(x,1.46*s,.667),.121,d,20,.113)
                r((x,1.457*s,.667),(x,1.472*s,.667),.096,p,18)
                for k in range(6):
                    q=tau*k/6
                    u,v=x+.162*cos(q),.667+.162*sin(q)
                    r((u,1.416*s,v),(u,1.437*s,v),.016,d,6)
                g.use()
    # The lower shell narrows between the tyres. The sheer line continues to
    # a separate pointed foredeck, with the outer lip turning down at the nose.
    plan(m,[(.52,outline(-3.08,2.99,.65,.19,.21)),
            (.86,outline(-3.53,3.32,.88,.18,.31)),
            (1.414,outline(-3.68,3.738,.897,.15,.26))],d)
    plan(m,[(1.376,outline(-3.64,3.72,1.277,.39,.812)),
            (1.447,outline(-3.69,3.8,1.4,.38,.957)),
            (1.487,outline(-3.68,3.774,1.393,.38,.948))],p)
    plan(m,[(1.477,outline(-3.62,3.728,1.387,.39,.935)),
            (1.686,outline(-3.343,3.293,1.299,.365,.524)),
            (2.326,outline(-2.532,2.526,1.031,.273,.164)),
            (2.393,outline(-2.435,2.427,.996,.274,.152))],p)
    plan(m,[(2.391,outline(-2.401,2.425,.999,.245,.235)),
            (2.416,outline(-2.393,2.418,.991,.242,.227))],d)
    # Long continuous pitched strip along each flank. Patches are laid in its frame.
    for s in g.sides:
        # Oblique facets sweep back from the tip to the first wheel opening.
        m.sweep([[(x,s*y,z) for x,y in sec] for z,sec in (
            (.881,[(3.342,.58),(3.286,.868),(3.254,.901),(3.239,.635)]),
            (1.177,[(3.585,.604),(3.155,1.267),(3.119,1.246),(3.112,.63)]),
            (1.417,[(3.777,.617),(2.942,1.399),(2.886,1.376),(2.868,.612)]))],p)
        line(m,(2.956,s*1.392,1.466),(3.142,1.268*s,1.18),.025,p)
        line(m,(3.142,1.268*s,1.18),(3.764,.622*s,1.422),.027,d)
        if m.mid and not post:
            for x in (-1.445,-.141,1.064):
                b(x,.431*s,2.434,.78,.644,.038,d,.048)
                b(x,.431*s,2.461,.743,.604,.024,p,.042)
                hand(m,x,.417*s,2.472,.292,s,.036)
            for j in range(13):
                b(-2.329+.053*j,.483*s,2.439,.033,.751,.041,i,.008,rot=-.17)
            g.disc(-1.342,.818*s,2.456,.124,.114,p,24)
            line(m,(-1.342,s*.818,2.491),(-1.395,s*.819,2.848),.012,d)
        def side(x,z,t=0):
            return x,s*(1.39-(z-1.477)*.421+t),z
        def patch(x,z,w,h,c,off=.001,depth=.024,corner=.068):
            loop=m.rolled([(x-w/2,z-h/2),(x+w/2,z-h/2),
                           (x+w/2-.048,z+h/2),(x-w/2-.048,z+h/2)],corner)
            m.sweep([[side(u,v,t) for u,v in loop] for t in (off,off+depth)],c)
        patch(-.071,1.949,.857,.546,d)
        patch(-.071,1.949,.813,.511,p,.021,.038)
        for x in (-.708,1.846):
            patch(x,2.082,.177,.217,d)
            patch(x,2.082,.127,.177,i,.021)
            patch(x,1.905,.253,.127,p)
        for x in (-1.58,1.22,2.422):
            if m.mid:hand(m,*side(x,1.821),.69,s)
        for x in (-1.196,1.987):
            if m.mid:hand(m,*side(x,2.297),.524,s,.049)
        for x in (-1.632,.042,1.74):
            if m.mid:
                m.pipe([(x+dx,1.354*s,z) for dx,z in
                       [(-.19,1.43),(-.112,1.083),(-.079,1.046),(.079,1.046),(.112,1.083),(.19,1.43)]],.018,d)
        if m.fine:
            line(m,side(-2.13,1.55),side(-2.13,2.29),.009,d)
            line(m,side(-1.99,1.572),side(-.885,1.572),.01,d)
            for x in (-2.127,-.887,-.532,.548,1.421,2.166):
                for z in (1.612,2.178):
                    r(side(x,z),side(x,z,.031),.022,d,6)
            for z in (1.837,2.133):
                r(side(.327,z-.081,.059),side(.327,z+.081,.059),.025,p)
            for x in (2.15,1.98,-1.76,-1.55):
                b(x,s*.86,2.437,.132,.096,.053,d,.015)
        # Stern detail. Inclined covers and a slender rack.
        r((-2.418,s*1.037,2.323),(-3.333,s*1.258,1.673),.109,i,22)
        r((-2.593,s*1.079,2.202),(-3.163,s*1.217,1.789),.152,p,26)
        r((-3.284,s*1.247,1.712),(-3.473,s*1.264,1.69),.083,i,18)
        b(-3.628,s*.841,1.173,.126,.367,.454,p,.03)
        m.pad((-3.692,.84*s,1.263),.168,.085,.028,g.red,(-1,0,0))
        if m.mid:
            for u in (.26,.584,.915):
                line(m,(-2.429,s*u,2.426),(-3.562,s*u,1.724),.018,d)
            for j in range(6):
                line(m,(-2.5-j*.185,0,2.404-j*.115),(-2.5-j*.185,s*.923,2.404-j*.115),.014,d)
        # Sloped twin windscreen surrounds and overhanging brows.
        def wind(y,z,t):
            return 3.293-(z-1.686)*1.198+t,s*y,z
        for a,c,t in [(0,i,.032),(.042,g.glass,.047)]:
            path=m.rolled([(.098+a,1.772+a),(.836-a,1.772+a),(.794-a,2.09-a),(.098+a,2.09-a)],.039)
            m.sweep([[wind(u,v,h) for u,v in path] for h in (t-.027,t)],c)
        b(2.941,s*.452,2.125,.48,.804,.035,p,.025,rot=-.09)
        b(2.639,s*.492,2.264,.086,.226,.068,i,.015,rot=.85)
        if not post:g.disc(2.057,s*.489,2.437,.377,.049,d,40)
        if not post:g.disc(2.057,s*.489,2.47,.336,.037,p,40)
        b(3.263,s*.994,1.641,.335,.252,.132,p,.031)
        r((3.191,.995*s,1.782),(3.422,.995*s,1.782),.102,d,24)
        r((3.42,.995*s,1.782),(3.453,.995*s,1.782),.079,g.lamp,24)
        if m.mid:
            for x in (3.233,3.423):
                m.pipe([(x,(.991+dy)*s,z) for dy,z in [(-.149,1.61),(-.146,1.932),(-.109,1.99),(.1,1.99),(.151,1.931),(.151,1.488)]],.012,d)
            line(m,(3.055,s*.992,1.978),(3.431,s*.992,1.978),.012,d)
    if post:return
    b(3.788,0,1.426,.188,1.437,.334,p,.025,rot=.414)
    b(3.836,0,1.223,.094,1.733,.076,d,.018)
    r((-3.582,0,1.132),(-3.751,0,1.132),.472,d,36)
    r((-3.743,0,1.132),(-3.785,0,1.132),.417,p,36)
    for j in range(9):
        b(-3.792,0,.827+j*.077,.03,2*(.412**2-(.077*(j-4))**2)**.5,.037,d,.011)
    # Single opaque scenery silhouette, with the inherited gallery animation.
    g.use('Upper',(.476,0,2.41),'Z')
    g.disc(.476,0,2.442,.773,.068,d,48)
    r((.476,0,2.47),(.476,0,2.859),.771,p,48,.461)
    g.disc(.476,0,2.874,.457,.032,p,40)
    r((1.133,0,2.668),(2.333,0,3.198),.053,d,16,.024)
    r((1.087,0,2.659),(1.387,0,2.772),.095,p,20,.065)
    g.use()

def build(g):
    m=Skin(g)
    if g.key=='m2':
        bradley(m)
    else:
        btr(m)


def bradley(m):
    g=m.g
    p,d,i,b,r=m.p,m.d,m.i,g.box,m.rod
    rollers=[(x,.418,.32) for x in (-2.092,-1.343,-.589,.404,1.187,1.927)]
    rollers.extend([(-2.79,.629,.276),(2.676,.616,.289)])
    for s in g.sides:
        y=1.375*s
        for j,(x,z,rad) in enumerate(rollers):
            rim(m,x,y,z,rad,.426,s,j,1,j>=6)
            r((x,0,z),(x,y,z),.081,i)
            if m.mid:
                r((x+.208,s*.976,.61),(x,y*.83,z),.067,d)
        shoes(m,rollers,y,s,.52,2)
    profile(m,[(-2.94,.38),(2.306,.38),(3.223,1.195),(2.824,1.44),(-3.028,1.41)],-1.09,1.09,d)
    # Chamfered shoulders, a descending front plane and a raised rear deck.
    def row(x,w,z):
        k=min(.41,(z-1.052)*.598)
        return [(x,y,h) for y,h in [(-1.644,1.033),(1.644,1.033),
               (1.728,z-k),(w,z),(-w,z),(-1.728,z-k)]]
    m.sweep([row(*q) for q in [(-3.047,1.334,1.994),(-2.613,1.182,2.114),
             (-1.93,1.151,2.114),(1.203,1.151,2.114),(2.236,1.342,1.698),
             (3.198,1.541,1.268)]],p)
    b(-.371,0,2.104,4.03,2.333,.059,p,.057)
    b(-2.186,0,2.168,1.294,2.076,.094,d,.088,rot=-.064)
    b(-2.191,0,2.211,1.186,2.02,.061,p,.072,rot=-.064)
    # The front glass and grilles follow the top plane. Each side has its own recess.
    pitch=.417
    for s in g.sides:
        b(2.564,s*.804,1.589,.976,1.029,.073,d,.026,rot=pitch)
        b(2.562,s*.804,1.622,.947,.998,.036,i,.021,rot=pitch)
        for j in range(5):
            b(2.571,s*(.329+j*.236),1.651,.974,.048,.064,p,.013,rot=pitch)
        if m.mid:
            for j in range(15):
                u=(j-7)*.058
                b(2.569+u*cos(pitch),s*.804,1.642-u*sin(pitch),.021,.935,.026,d,.005,rot=.774)
        b(3.096,s*1.307,1.457,.463,.626,.061,p,.031,rot=.156)
        b(3.108,s*1.306,1.337,.206,.525,.197,i,.021)
        for k in (-1,1):
            y=s*(1.297+k*.128)
            r((3.169,y,1.337),(3.247,y,1.337),.097,d,24)
            r((3.245,y,1.337),(3.257,y,1.337),.073,g.lamp if k<0 else g.rgb('ae5928'),24)
        b(3.173,s*1.354,1.027,.054,.652,.274,d,.021,rot=-.379)
        line(m,(2.081,s*1.395,1.817),(3.123,s*1.64,1.32),.051,d)
        for k in range(2):
            x=-.047-k*1.119
            y=s*1.441
            r((x,y,1.837),(x,y+s*.093,1.94),.156,d,24,.129)
            r((x,y+s*.092,1.939),(x,y+s*.13,1.968),.121,p,24,.086)
        # Folded tapered return between the descending panels and side sheet.
        m.sweep([[(x,s*y,z) for y,z in pts] for x,pts in (
            (2.066,[(1.33,1.26),(1.739,1.271),(1.734,1.734),(1.36,1.794)]),
            (3.132,[(1.36,1.14),(1.734,1.154),(1.727,1.226),(1.427,1.264)]))],p)
        if s<0:b(1.363,-.637,2.028,.32,1.017,.079,d,.026,rot=.384)
        # Broad skirt facets retain their individual front and rear cuts.
        rear=-2.002 if g.key=="m3" else -2.912
        for j,(a,c) in enumerate([(rear,-1.578),(-1.562,-.311),(-.295,1.277),(1.293,3.137)]):
            end=c if j!=3 else c-.396
            start=a if j else a+.106
            crest=c if j!=3 else 2.122
            pts=[(start,.683),(end,.683)]
            if j==3:pts.extend([(c,1.133),(c,1.228)])
            pts.extend([(crest,1.691),(a,1.691)])
            profile(m,pts,s*1.669,s*1.76,p)
            profile(m,[(a,1.685),(crest,1.685),(crest-.106,1.748),(a+.014,1.748)],s*1.409,s*1.757,p)
            line(m,(start,s*1.738,.707),(end,s*1.738,.707),.023,d)
            if m.mid:
                for x in (a+.161,end-.185):
                    b(x,s*1.771,1.129,.093,.038,.214,d,.013)
                    b(x,s*1.791,1.129,.068,.03,.186,p,.011)
                    r((x-.076,s*1.802,1.129),(x+.076,s*1.802,1.129),.023,d,12)
                    if m.fine:
                        for z in (1.057,1.201,1.403):
                            r((x,s*1.76,z),(x,s*1.821,z),.019,i,6)
                line(m,(a+.016,s*1.76,1.137),(end,s*1.76,1.137),.005,d)
                x=start+.235
                m.pipe([(x+dx,1.731*s,z) for dx,z in [(0,.71),(0,.601),(.024,.581),(.155,.581),(.177,.607),(.177,.71)]],.012,d)
            if m.fine:
                for k in range(3):
                    x=a+(crest-a)*(k+.5)/3
                    b(x,s*1.777,1.484,.049,.044,.059,d,.012)
                hand(m,a+.313,1.65*s,1.738,.222,s,.045)
        # Catch light on the rolled returns and on the short straps.
        if m.mid:
            for j in range(2):
                b(3.167,s*(1.047+j*.531),1.344,.241,.039,.197,p,.006)
            b(3.124,s*1.315,1.23,.297,.571,.042,p,.012)
            m.pipe([(3.064,s*.527,.996),(3.187,s*.527,1.079),(3.219,s*.527,.913),
                    (3.193,s*.527,.857),(3.132,s*.527,.851),(3.104,s*.527,.917)],.025,d)
            for x in (.598,.864,1.177):
                b(x,1.419*s,1.936,.171,.232,.056,d,.012,rot=.16)
            for j in range(4):
                x=-2.68+j*.341
                line(m,(x,1.64*s,1.84),(x+.117,1.304*s,2.223),.017,d)
            for x in (-2.383,-1.499,-.368,.63):
                line(m,(x,1.678*s,1.746),(x,1.193*s,2.118),.008,d)
            line(m,(-1.628,s*1.694,1.736),(1.234,s*1.694,1.736),.012,d)
            line(m,(1.278,1.139*s,2.119),(2.19,s*1.338,1.749),.024,p)
        # Angular rear pockets, deep-set tail lamps and an open luggage rail.
        profile(m,[(-3.257,1.097),(-2.849,1.097),(-2.803,1.941),(-3.133,1.894),(-3.257,1.633)],1.044*s,1.63*s,p)
        m.pad((-3.239,1.34*s,1.531),.428,.697,.061,d,(-1,0,0),.048)
        m.pad((-3.281,1.34*s,1.508),.399,.594,.054,p,(-1,0,0))
        m.pad((-3.308,1.341*s,1.739),.21,.106,.042,g.red,(-1,0,0))
        if m.mid:
            for h in (1.806,1.956,2.098):
                line(m,(-2.731,s*1.622,h),(-1.709,s*1.622,h),.018,d)
            for x in (-2.716,-2.382,-2.048,-1.714):
                m.pipe([(x,s*1.292,1.836),(x,s*1.612,1.816),(x,s*1.623,2.095),(x,s*1.211,2.208)],.017,p)
            for h in (1.019,1.371):
                line(m,(-3.12,s*.997,h),(-3.129,s*.731,h),.039,d)
    m.pad((-3.017,0,1.203),2.197,1.635,.154,i,(-1,0,0),.064)
    m.pad((-3.078,0,1.211),2.123,1.552,.113,p,(-1,0,0),.049)
    m.pad((-3.119,.283,1.173),.812,1.269,.102,d,(-1,0,0))
    m.pad((-3.141,.283,1.173),.749,1.209,.092,p,(-1,0,0))
    m.pad((-3.162,.283,1.607),.39,.159,.037,i,(-1,0,0))
    r((3.22,-1.636,1.182),(3.22,1.636,1.182),.073,d,24)
    for y in (-1.546,-.795,-.258,.258,.795,1.546):
        r((3.22,y-.035,1.182),(3.22,y+.035,1.182),.081,p,18)
    b(3.023,0,1.402,.415,2.096,.062,p,.012,rot=pitch)
    b(2.687,0,1.549,1.09,.527,.067,p,.021,rot=pitch)
    b(1.731,.834,1.926,.92,.864,.102,d,.086,rot=.384)
    b(1.739,.834,1.982,.874,.813,.088,p,.082,rot=.384)
    if m.mid:
        for j in range(8):
            b(1.356,-1.071+j*.119,2.067,.208,.098,.058,d,.011,rot=.387)
    upper(m)


def upper(m):
    # An asymmetric faceted silhouette, modelled in horizontal contours.
    g=m.g
    p,d,i,b,r=m.p,m.d,m.i,g.box,m.rod
    g.use('Upper',(-.496,0,2.137),'Z')
    g.disc(-.496,0,2.172,.941,.112,i,48)
    g.disc(-.496,0,2.24,.985,.072,d,48)
    foot=[(.681,.42),(.283,.829),(-.762,1.024),(-1.49,.893),(-1.965,.687),
          (-1.965,-.716),(-1.52,-.904),(-.626,-1.102),(.127,-.884),(.656,-.47)]
    waist=[(.898,.484),(.337,1.014),(-.739,1.206),(-1.55,1.042),(-2.065,.757),
           (-2.065,-.749),(-1.487,-1.117),(-.674,-1.271),(.265,-1.089),(.856,-.512)]
    top=[(.541,.359),(.176,.846),(-.728,.943),(-1.631,.891),(-1.849,.695),
         (-1.849,-.623),(-1.411,-.854),(-.666,-.929),(.046,-.816),(.484,-.424)]
    plan(m,[(2.243,foot),(2.411,waist),(2.46,waist),(2.842,top)],p)
    plan(m,[(2.84,top),(2.867,[(x*.976,y*.976) for x,y in top])],d)
    # Painted relief and shallow highlights only, no internals.
    profile(m,[(.412,2.484),(.977,2.457),(1.024,2.723),(.484,2.81)],-.391,.391,d)
    r((.953,0,2.618),(1.342,0,2.645),.149,p,28,.086)
    r((1.325,0,2.644),(3.068,0,2.763),.046,i,18,.034)
    r((2.886,0,2.751),(3.124,0,2.767),.05,d,16)
    # Projecting left contour and a stepped roof break the symmetry of the footprint.
    b(-.41,1.253,2.611,1.184,.545,.637,d,.063)
    b(-.398,1.298,2.635,1.108,.515,.573,p,.052)
    for x in (-.964,.156):
        m.pad((x,1.283,2.631),.537,.609,.041,d,(-1 if x<0 else 1,0,0),.04)
        m.pad((x+(-.039 if x<0 else .039),1.283,2.631),.491,.554,.036,p,(-1 if x<0 else 1,0,0))
    for x in (-.75,-.165):
        b(x,1.556,2.628,.033,.044,.561,d,.008)
        for z in (2.446,2.779):b(x,1.592,z,.086,.063,.101,i,.012)
    b(.134,.577,2.913,.445,.426,.36,p,.038,slope=.902)
    m.pad((.348,.577,2.986),.365,.148,.023,i,(1,0,0))
    for s in g.sides:
        g.disc(-.696,s*.406,2.893,.374,.082,d,32)
        g.disc(-.696,s*.406,2.956,.316,.069,p,32)
        if m.mid:
            for j in range(6):
                a=j*tau/6
                b(-.696+.322*cos(a),s*.406+.322*sin(a),2.946,.116,.107,.059,i,.016)
            for x in ((-1.476,-1.206) if s<0 else ()):
                b(x,-1.051,2.592,.207,.141,.223,d,.013,rot=.291)
            hand(m,-1.43,.71*s,2.848,.405,s,.083)
            line(m,(-1.62,s*.623,2.855),(-1.695,s*.63,3.686),.009,i)
    if m.mid:
        for s in g.sides:
            line(m,(.194,.847*s,2.841),(.339,1.011*s,2.465),.011,d)
            line(m,(-.673,.937*s,2.842),(-.679,1.207*s,2.457),.009,d)
            line(m,(-1.386,.861*s,2.832),(-1.485,1.066*s,2.464),.011,d)
            for j in range(4):
                x=-1.448+j*.371
                g.disc(x,.776*s,2.875,.026,.021,i,8)
        for z in (2.433,2.598,2.767):
            m.pipe([(-1.61,-.931,z),(-2.129,-.812,z),(-2.166,.739,z),(-1.59,.939,z)],.017,d)
        for y in (-.723,-.246,.246,.723):
            line(m,(-2.164,y,2.413),(-2.164,y,2.784),.015,p)
    g.use()
