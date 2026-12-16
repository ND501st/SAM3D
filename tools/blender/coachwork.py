"""Exterior coachwork. Cab contours follow the photo study, in the existing artwork's coordinates."""
from math import sin,cos,tau

# Short near-triangular side light. A broad radius where the rake meets the post.
SIDE=[(3.089,.115),(3.93,.115),(3.917,.219),(3.298,.917),(3.091,.917)]
FRONT=[(.028,.146),(1.181,.146),(1.071,.827),(.037,.827)]


def side(a,v,h,s):
    return 3.038+(a-3.038)*.759,s*(1.367-.092*v+h),1.594+.55*v


def front(a,v,h,s):
    return 3.79-.464*v+.764*h,s*a,1.594+.55*v+.645*h


def pane(m,s,plane,outline,centre,radius):
    """Recess the glass inside a rolled channel. The outer and inner beads stand proud."""
    g=m.g
    path=m.rolled(outline,radius)
    def ring(f,h):
        a,b=centre
        return [plane(a+f*(x-a),b+f*(v-b),h,s) for x,v in path]
    m.sweep([ring(1.061,-.029),ring(1.043,.007),ring(1.021,.012)],g.tint(m.p,1.09))
    m.sweep([ring(1,.011),ring(.988,.023),ring(.953,.031),ring(.916,.028)],m.r)
    m.sweep([ring(.908,.027),ring(.898,.032)],g.glass)
    if m.fine:
        m.pipe(ring(.982,.027),.005,g.tread,6,True)
        m.pipe(ring(.917,.034),.005,m.i,6,True)


def glazing(m,s):
    g=m.g
    b,r,p,d=m.box,m.rod,m.p,m.d
    pane(m,s,front,FRONT,(.574,.481),.156)
    pane(m,s,side,SIDE,(3.404,.438),.128)
    if not m.mid:return
    # Slender rake trim and raised sill, with a shadow below the painted return.
    def edge(a,v,h=.022):
        return side(a,v,h,s)
    def wind(a,v,h=.037):
        return front(a,v,h,s)
    m.pipe([edge(3.038,.11),edge(3.046,.867),edge(3.087,.969),edge(3.346,.97),
            edge(3.962,.253)],.012,d)
    m.pipe([edge(3.054,.082),edge(3.431,.079),edge(3.951,.076)],.013,p)
    m.pipe([edge(3.806,.399,.014),edge(3.813,.43,.088),edge(3.49,.801,.088),edge(3.459,.814,.011)],.013,d)
    for j in range(5):
        a=3.156+j*.154
        r(edge(a,.082),edge(a+.079,.082),.015,g.tint(p,1.21),10)
    # Visor, top-hung fittings and separate wiping blades.
    b(3.384,s*.598,2.157,.272,1.21,.046,d,.026)
    b(3.406,s*.598,2.18,.291,1.214,.026,p,.021)
    for u in (.252,.937):
        r(wind(u-.066,.942,.044),wind(u+.053,.942,.044),.018,m.i,12)
        r(wind(u-.066,.943,.051),wind(u-.066,.989,.054),.016,p,8)
    r(wind(.933,.902,.003),wind(.933,.902,.089),.025,m.i,14)
    r(wind(.933,.902,.083),wind(.864,.733,.079),.019,d)
    r(wind(.864,.733,.079),wind(.619,.32,.069),.011,m.i)
    r(wind(.609,.32,.08),wind(.609,.32,.041),.018,d,12)
    r(wind(.247,.314,.047),wind(.989,.327,.047),.012,m.r)
    m.pipe([wind(u,v,h) for u,v,h in [(.331,.316,.049),(.499,.319,.067),
             (.728,.324,.068),(.908,.327,.049)]],.008,m.i)
    # Keep the side arm ahead of the pane.
    r((3.923,s*1.269,1.617),(3.923,s*1.269,1.717),.038,d)
    for a in (3.89,3.956):
        m.pipe([(a,s*1.269,1.659),(3.862,s*1.402,1.746),(3.817,s*1.491,1.837)],.013,d)
    m.pad((3.813,s*1.481,1.829),.179,.367,.053,d,(1,0,0),.038)
    m.pad((3.813,s*1.481,1.829),.166,.352,.046,m.r,(-1,0,0),.012)
    m.pad((3.80,s*1.481,1.829),.146,.328,.043,g.edge,(-1,0,0),.006)
    b(3.862,s*1.486,1.821,.031,.144,.039,m.i,.009)
    if m.fine:
        for j in range(13):
            v=.08+.061*j
            r(edge(3.038,v,.009),edge(3.038,v,.031),.008,g.tint(m.i,1.34),7)
        for u in (.426,.944):
            m.pipe([wind(u-.077,.128,.024),wind(u-.077,.111,.061),wind(u+.068,.112,.061),
                    wind(u+.068,.134,.016)],.009,d)


def lights(m,s):
    """Low side cheeks with recessed lamps, slotted guards and amber parking lights."""
    g=m.g
    b,r,d,p=m.box,m.rod,m.d,m.p
    def pt(x,y,z):
        return x,y*s,z
    def lens(y,z,a,size,c):
        for u,h,v,q in [(-.061,.002,1.07,d),(0,.022,1,m.i),(.019,.028,.88,m.r),(.026,.04,.78,c)]:
            r(pt(a+u,y,z),pt(a+h,y,z),v*size,q,28,v*size*(.91 if u>.02 else 1))
    y=1.259
    b(4.243,s*y,1.377,.409,.279,.344,p,.048,.976)
    b(4.429,s*y,1.375,.064,.261,.293,d,.031)
    b(4.462,s*y,1.384,.024,.238,.264,m.i,.011)
    lens(y,1.382,4.473,.106,g.lamp)
    b(4.247,s*1.39,1.363,.345,.074,.297,p,.028)
    for x,t,c in [(4.317,.068,g.rgb('bd6129')),(4.155,.056,g.lamp)]:
        for a,v,k,q in [(1.412,1.442,1.25,d),(1.438,1.459,1,m.i),(1.456,1.479,.82,c)]:
            r(pt(x,a,1.407),pt(x,v,1.407),t*k,q,24)
    if not m.mid:return
    cage=m.rolled([(-.141,-.157),(.141,-.157),(.141,.157),(-.141,.157)],.078)
    m.pipe([pt(4.554,y+v,1.378+h) for v,h in cage],.011,p,8,True)
    for u in (-.081,0,.081):
        r(pt(4.556,y+u,1.239),pt(4.556,y+u,1.521),.008,d,8)
    for u in (-.12,.12):
        for h in (1.265,1.492):
            r(pt(4.432,y+u,h),pt(4.553,y+u,h),.009,d,8)
    m.pipe([pt(4.572,y-.133,1.384),pt(4.578,y+.138,1.384),pt(4.44,1.452,1.384)],.009,p)
    b(4.247,s*1.286,1.561,.49,.362,.051,d,.027)
    b(4.247,s*1.286,1.596,.514,.365,.029,p,.027)
    if m.fine:
        for j in range(-3,4):
            u=j*.018
            h=(.071**2-u**2)**.5
            r(pt(4.513,y+u,1.382-h),pt(4.513,y+u,1.382+h),.0028,g.rgb('bebba4'),6)
        for j in range(5):
            x=4.111+.071*j
            g.disc(x,s*1.425,1.618,.011,.023,m.i,6)


def bow(m):
    g=m.g
    b,r,p,d=m.box,m.rod,m.p,m.d
    b(4.205,0,1.561,.817,2.59,.092,p,.063)
    b(4.603,0,1.558,.07,2.473,.096,d,.019)
    b(4.626,0,1.599,.051,2.482,.029,p,.01)
    # Broad wraparound painted bow. Back the full face so the rubbing strips meet the metal.
    def skin(u):
        x=3.28+1.291*u
        h=.491+.97*u
        w=1.213-.062*u
        return [(x+a,v,h+c) for a,v,c in [(0,-w,0),(0,w,0),(-.114,w,.088),(-.114,-w,.088)]]
    m.sweep([skin(0),skin(.977),skin(1.052)],p)
    for s in g.sides:
        glazing(m,s)
        lights(m,s)
        if not m.mid:continue
        for h,a,v in [(.619,3.173,3.381),(.982,3.069,3.831),(1.432,2.813,4.048)]:
            r((a,1.337*s,h),(v,1.337*s,h),.024,g.tint(p,1.08),12)
        m.pipe([(3.118,s*1.374,1.451),(3.027,s*1.478,1.288),(2.844,s*1.477,1.288),
                (2.817,s*1.333,1.384)],.012,d)
        # Small handle, corner plate and the transverse strip over the front lip.
        m.pipe([(2.338,s*1.374,2.113),(2.29,s*1.443,2.174),(1.957,s*1.443,2.174),
                (1.901,s*1.374,2.113)],.013,d)
        for t in (.343,.958):
            m.pipe([(3.292,s*t,.48),(4.575,s*t,1.441),(4.599,s*t,1.541)],.026,d)
            m.pipe([(3.589,s*t,.689),(3.397,s*t,.459),(3.284,s*t,.523)],.023,m.i)
        m.pipe([(4.229,s*.593,1.596),(4.229,s*.593,1.661),(4.229,s*.794,1.661),
                (4.229,s*.794,1.596)],.011,d)
        if m.fine:
            for q in range(5):
                a=.141+.183*q
                b(4.619,a*s,1.561,.041,.139,.047,d,.007)
                r((4.629,a*s,1.561),(4.656,a*s,1.561),.014,m.i,6)
            for k in range(8):
                g.disc(4.119+.054*k,s*.989,1.614,.012,.021,d,7)
    shoulder(m)


def cases(m,pt,bar,s):
    """Painted box sculptures. Rolled edges, quiet inset panels and sparse decal relief."""
    g=m.g
    d,p=m.d,m.p
    olive=g.tint(p,1.19)
    faded=g.rgb('757759')
    ink=g.rgb('30342d')
    paper=g.rgb('b5b294')
    def patch(u,y,w,h,r,c,depth=.012):
        outline=m.rolled([(-w,-h),(w,-h),(w,h),(-w,h)],r)
        m.sweep([[pt(a,y+v,q) for v,q in outline] for a in (u,u+depth)],c)
    for j in (-1,0,1):
        import fleet_stage as stage
        start=stage.mark(g)
        v=j*.332
        section=m.rolled([(-.159,-.211),(.159,-.211),(.159,.211),(-.159,.211)],.029)
        m.sweep([[pt(u,v+a*f,b*f) for a,b in section] for u,f in
                 [(-1.786,.97),(-1.769,1),(1.747,1),(1.777,.97)]],g.tint(p,1+.07*s*j))
        for t in g.sides:
            u=t*1.754
            patch(u,v,.168,.222,.032,d,.066*t)
            patch(u+t*.062,v,.157,.211,.027,olive,.023*t)
            patch(u+t*.084,v,.142,.195,.047,ink,.008*t)
            patch(u+t*.091,v,.132,.183,.045,faded if t==1 else d,.008*t)
            if not m.mid:continue
            bar(.004,v+t*.122,.213,3.466,.039,.018,olive)
            bar(-.012,v+t*.137,-.207,3.437,.027,.024,d)
            for h in (-.166,.166):
                bar(t*1.85,v,h,.017,.179,.021,d)
            if not m.fine:continue
            for k in (-.121,.121):
                for h in (-.189,0,.189):
                    m.rod(pt(t*1.832,v+k,h),pt(t*1.856,v+k,h),.009,m.i,7)
            for a in (-1.508,1.281):
                bar(a,v,.216,.242,.168,.019,d)
                bar(a,v,.229,.221,.142,.013,p)
                bar(a+.066,v,.241,.026,.097,.017,olive)
        stage.record(g,start)
    # Dark breaks between the three volumes. Shade the recesses independently from the top.
    for u in (-1.571,-.488,.607,1.503):
        bar(u,0,.003,.073,1.018,.463,d)
        if m.mid:
            bar(u,0,.242,.054,1.032,.018,olive)
            bar(u,s*.521,.009,.071,.032,.183,olive)
            bar(u,s*.541,-.019,.049,.027,.083,m.i)
            for j in range(3):
                bar(u,(j-1)*.324,.258,.113,.099,.024,d)
                if m.fine:
                    bar(u,(j-1)*.324,.275,.065,.063,.019,olive)
    if not m.mid:return
    for h in (-.17,.175):
        bar(0,s*.496,h,3.475,.034,.031,olive)
        bar(0,s*.5,h-.018,3.467,.024,.014,d)
    for u in (-1.024,.055,1.05):
        bar(u,s*.49,.006,.778,.017,.211,d)
        bar(u,s*.499,.006,.738,.012,.179,p)
        if m.fine:
            for a in (-.328,.328):
                for h in (-.057,.065):
                    m.rod(pt(u+a,s*.501,h),pt(u+a,s*.516,h),.009,m.i,6)
    if not m.fine:return
    # Fictional paint swatches and worn strokes. No functional labels.
    for u in (-1.237,.211,1.123):
        bar(u,s*.509,.023,.169,.012,.105,ink)
        for j in range(4):
            bar(u-.008,s*.516,.051-j*.017,.129-.019*(j%3),.005,.007,paper)
        bar(u+.12,s*.508,.016,.031,.011,.061,g.rgb('965842'))
    for j in range(26):
        u=1.581*sin(j*37.23)
        bar(u,.515*s,.173,.017+.016*cos(j*1.5),.006,.007,g.edge if j%4 else m.i)
    m.pipe([pt(a,.52*s,w) for a,w in [(-.268,-.088),(-.244,.028),(-.191,.046),(-.063,.046),
                       (-.033,-.087)]],.012,d)


def shoulder(m):
    """Cab brow and side cheeks from the two outlines on the supplied front-quarter view."""
    b,r,p,d=m.box,m.rod,m.p,m.d
    g=m.g
    light=g.tint(p,1.18)
    # Fan the brow out to the top of the window post and then rise to a short flat crest.
    # Fit these two decorative groups separately to the annotated roof contours.
    # Use the original deck plane as the baseline, including the grips and raised trim.
    verts=g.parts['Hull'][0]
    def brow(start):
        for k in range(start,len(verts)):
            a,v,h=verts[k]
            verts[k]=(3.40+.896*(a-3.51),v,2.15+1.204*(h-2.15))
    def cheek(start):
        for k in range(start,len(verts)):
            a,v,h=verts[k]
            verts[k]=(1.029+.769*(a-1.559),v,2.15+1.194*(h-2.15))
    begin=len(verts)
    def section(x,y,top,roll):
        rim=top-roll
        return [(x,v,h) for v,h in [(-y,2.127),(y,2.127),(y-.012,rim),
                            (y-.114,top),(.114-y,top),(.012-y,rim)]]
    m.sweep([section(*row) for row in [(1.641,1.312,2.355,.039),(1.705,1.327,2.401,.041),
        (2.024,1.327,2.412,.045),(2.427,1.324,2.413,.046),(3.042,1.31,2.293,.043),
        (3.404,1.233,2.203,.029),(3.51,1.168,2.173,.024)]],p)
    brow(begin)
    # Leave a visible strip of flat roof behind the brow, as in the side study.
    for s in g.sides:
        if m.mid:
            b(1.375,s*.861,2.154,.468,.827,.025,d,.014)
            b(1.375,s*.861,2.168,.412,.761,.023,p,.012)
            for a in (1.205,1.545):
                b(a,s*.888,2.186,.025,.409,.014,light,.003)
        begin=len(verts)
        # Closed shoulder panels with individually pressed faces and a lower shadow line.
        b(-.052,s*1.163,2.179,3.255,.393,.079,d,.035)
        def rib(x,h,f=1):
            return [(x,s*(1.16+f*(y-1.16)),z) for y,z in [(.956,2.182),(1.353,2.182),
                    (1.34,h-.121),(1.246,h-.031),(1.179,h),(.967,h)]]
        m.sweep([rib(x,h,t) for x,h,t in [(-1.663,2.354,.81),(-1.563,2.398,.953),
                 (-1.137,2.442,1),(.822,2.477,1),(1.412,2.484,1),(1.559,2.48,.95)]],d)
        for j in range(5):
            x=-1.537+.613*j
            z=min(2.486,2.406+.035*j)
            m.sweep([rib(x+u,z+v,w) for u,v,w in [(0,-.018,1),(.027,.004,1.077),
                      (.563,.015,1.077),(.599,-.006,1)]],light if j==2 else p)
            if not m.mid:continue
            b(x+.304,s*1.368,2.223,.498,.018,.028,light,.005)
            b(x+.315,s*1.145,z+.013,.404,.159,.021,d,.008)
            b(x+.315,s*1.145,z+.029,.359,.137,.017,p,.007)
            if m.fine:
                for t in (.061,.526):
                    r((x+t,s*1.335,2.244),(x+t,s*1.378,2.244),.012,m.i,7)
                for t in (.084,.499):
                    m.pipe([(x+t,s*1.361,2.262),(x+t,s*1.353,z-.112),
                            (x+t,s*1.258,z-.018)],.008,light)
        cheek(begin)
        if not m.mid:continue
        begin=len(verts)
        # Shoulder stampings and the small horizontal grip in the marked photo.
        for x in (1.806,1.992,2.189):
            m.pipe([(x,s*1.324,2.164),(x+.028,s*1.324,2.342),(x+.034,s*1.229,2.403)],.015,light)
        m.pipe([(2.417,s*1.304,2.284),(2.433,s*1.39,2.271),(2.808,s*1.384,2.241),
                (2.847,s*1.296,2.242)],.014,d)
        for x in (2.427,2.829):
            b(x,s*1.319,2.263 if x<2.5 else 2.239,.059,.029,.057,d,.009)
        b(2.079,s*1.326,2.163,.098,.041,.043,m.i,.008)
        b(2.079,s*1.351,2.163,.062,.011,.027,m.r)
        brow(begin)
        begin=len(verts)
        b(1.537,s*1.148,2.313,.096,.292,.249,p,.026,.847)
        m.pad((1.587,s*1.177,2.315),.151,.177,.039,d,(1,0,0))
        for v in (-.047,0,.047):
            b(1.618,s*(1.174+v),2.317,.038,.022,.143,light,.006)
        m.pipe([(1.483,s*1.15,2.477),(1.406,s*1.15,2.575),(1.182,s*1.15,2.575),
                (1.156,s*1.15,2.484)],.014,d)
        cheek(begin)
        begin=len(verts)
        # Thin layered skins continue down the slope instead of floating above it.
        b(2.076,s*.586,2.416,.562,.889,.024,d,.021)
        b(2.074,s*.586,2.434,.528,.859,.018,p,.021)
        b(2.882,s*.604,2.326,.837,.942,.024,d,.019,rot=.208)
        b(2.886,s*.604,2.341,.796,.906,.015,p,.023,rot=.208)
        for v in (.312,.883):
            r((2.431,s*v,2.42),(3.34,s*v,2.229),.012,light)
        r((2.382,s*.429,2.434),(2.382,s*.759,2.434),.02,d,12)
        if m.fine:
            for j in range(11):
                x=2.478+j*.074
                g.disc(x,s*1.081,2.421-.207*(x-2.478),.011,.023,m.i,6)
        brow(begin)
        if m.fine:
            begin=len(verts)
            for j in range(6):
                b(-.874+j*.059,s*1.369,2.27,.027,.018,.071,d,.004,rot=.071)
            cheek(begin)
