"""Original shelter and transport studies. Units in metres. See tools/traces/site.json."""
from math import sin,cos,pi
from field_service import Skin
from service_bodies import cargo

def seam(m,x,y,z,w,h,s,style='locker'):
    g=m.g
    n=(0,s,0)
    def plate(depth,dw,dh,c,t):
        return m.pad((x,y+s*depth,z),w-dw,h-dh,.041,c,n,t)
    plate(0,0,0,m.i,.022)
    lip=plate(.019,.034,.035,m.p,.027)
    if style=='louvre':
        plate(.042,.129,.136,m.r,.009)
        count=max(3,int((h-.13)/.068))
        pitch=(h-.13)/count
        for j in range(count):
            v=z-h/2+.065+pitch*(j+.5)
            m.sweep([[(a,y+s*dy,v+dz*pitch) for dy,dz in
                      [(.047,.35),(.067,.35),(.107,-.24),(.107,-.41),(.091,-.41),(.047,.19)]]
                     for a in (x-w/2+.058,x+w/2-.058)],m.d)
    elif style=='glass':
        m.window(x,y+.044*s,z,w-.082,h-.082,s)
        g.box(x,y+.086*s,z,.027,.027,h-.11,m.i)
    else:
        if style=='door':
            m.window(x,y+s*.044,z+h*.211,w*.647,h*.281,s)
            g.box(x,y+s*.094,z+h*.382,w*.867,.147,.032,m.d,.01)
        for a in (-1,1):
            g.box(x-w*.474,y+s*.058,z+a*h*.322,.105,.035,.069,m.d,.009)
            if m.fine:g.disc(x-w*.465,y+s*.082,z+a*h*.322,.017,.093,g.edge,12)
        if m.mid:
            a=x+w*.318
            m.pipe([(a+u,y+s*v,z-.065) for u,v in ((-.067,.041),(-.067,.101),(.067,.101),(.067,.041))],.013,g.edge)
            g.box(a+.061,y+s*.059,z-.122,.042,.037,.066,m.i,.006)
    if m.fine:
        for a in g.sides:
            for b in g.sides:
                u=x+a*(w/2-.046)
                v=z+b*(h/2-.047)
                m.rod((u,y+s*.041,v),(u,y+s*.055,v),.012,g.edge,6)

def cabin(m,x,y,l,w,b,e,t,style):
    g=m.g
    # End section and projecting roof seam. Crown rises separately from the eaves.
    def path(width,low,peak):
        if style=='barrel':
            return [(width*j/12,peak-(peak-low)*(j/12)**2) for j in range(-12,13)]
        if style=='hip':
            return [(-width,low),(-width+.265,peak-.031),(0,peak),(width-.265,peak-.031),(width,low)]
        return [(-width,low),(-width+.045,peak-.007),(width-.045,peak-.007),(width,low)]
    profile=path(w,e,t)
    m.sweep([[(a,y+u,v) for u,v in [(-w,b)]+profile+[(w,b)]] for a in (x-l,x+l)],m.p)
    cap=path(w+.057,e-.006,t+.012)
    m.sweep([[(a,y+u,v+dz) for u,v,dz in [(*p,.036) for p in cap]+[(*p,0) for p in cap[::-1]]]
             for a in (x-l-.049,x+l+.049)],g.tint(m.p,1.14))
    # Bow straps, rain gutters, riveted base rail and corner channels.
    if m.mid:
        for j in range(1,5):
            a=x+l*(j*.4-1)
            m.pipe([(a,y+u,v+.038) for u,v in cap],.014,m.d,7)
    for s in g.sides:
        yy=y+s*w
        g.box(x,yy+s*.036,e,l*2+.121,.071,.058,m.d,.017)
        g.box(x,yy,b+.031,2*l+.058,.072,.107,m.d,.009)
        for j in g.sides:
            a=x+j*(l-.031)
            g.box(a,yy,(b+e)/2,.103,.078,e-b,m.d,.008)
            if m.fine:
                for k in range(7):
                    v=b+.093+(e-b-.196)*k/6
                    m.rod((a,yy+s*.037,v),(a,yy+s*.047,v),.012,g.edge,7)
        if m.fine:
            for j in range(int(2*l/.176)):
                u=x-l+.11+j*.176
                m.rod((u,yy+s*.032,b+.032),(u,yy+s*.043,b+.032),.011,g.edge,7)
    # Inset end hatches with rounded frames and pressed ribs.
    for j in g.sides:
        a=x+j*l
        n=(j,0,0)
        z=(b+e)/2
        width=w*(1.02 if j>0 else 1.42)
        m.pad((a,y,z),width,e-b-.168,.059,m.i,n,.028)
        m.pad((a+j*.023,y,z),width-.044,e-b-.216,.052,m.p,n,.035)
        for side in g.sides:
            u=y+side*width*.406
            g.box(a+.071*j,u,z,.044,.064,e-b-.348,m.d,.018)
            for v in (-.28,.28):
                g.box(a+.099*j,u,z+v,.039,.184,.055,m.i,.01)
        if j<0:g.box(a+j*.068,y,z,.04,.029,e-b-.231,m.i)

def ladder(m,x,y,b,t,s):
    for j in (-1,1):
        a=x+j*.189
        m.pipe([(a,y,b+.183),(a,y+s*.173,b+.183),(a,y+s*.173,t-.089),(a,y,t-.089)],.023,m.i)
    for k in range(int((t-b-.18)/.266)):
        m.rod((x-.187,y+s*.173,b+.224+k*.266),(x+.187,y+s*.173,b+.224+k*.266),.019,m.d)

def trailer(g,l,w,a,r,e,roof,left,right):
    m=Skin(g)
    b=.893
    cabin(m,0,0,l,w,b,e,2.586,roof)
    for s in g.sides:
        g.box(0,.518*s,b-.136,2*l+.172,.153,.251,m.i,.028)
        g.box(0,.518*s,b-.219,2*l+.191,.204,.065,m.d,.019)
        g.box(0,s*(w-.044),b-.034,2*l+.073,.127,.061,m.d,.016)
        for u,size,style in left if s==1 else right:
            h=e-b-.159 if style=='door' else min(e-b-.306,size*.836)
            z=(b+e)/2+(.197 if style=='glass' else 0)
            seam(m,u,s*w,z,size,h,s,style)
        for j in (-1,1):
            x=j*(l-.132)
            y=s*(w-.197)
            g.box(x,y,.655,.146,.164,.479,m.d,.018)
            g.disc(x,y,.341,.049,.523,g.edge)
            g.disc(x,y,.551,.083,.083,m.i)
            g.disc(x,y,.054,.136,.108,m.d)
            g.box(j*(l+.067),y,.814,.071,.216,.14,m.i,.021)
            g.box(j*(l+.11),y,.818,.033,.161,.087,g.red if j<0 else g.lamp,.026)
        m.rod((l-.257,s*.598,.629),(l+.879,0,.57),.062,m.i)
        m.rod((l-.511,s*.562,.719),(l+.548,.154*s,.594),.033,m.d)
        # Lower suspended storage with reinforcing bands.
        g.box(0,s*(w-.267),.608,1.16,.457,.411,m.d,.055)
        for u in (-.418,.418):g.box(u,s*(w-.267),.608,.048,.474,.428,m.i,.028)
    for j,x in enumerate((-a,a)):
        g.box(x,0,.783,.21,1.359,.146,m.i)
        m.rod((x,-w+.169,r),(x,w-.169,r),.073,m.i,24)
        for s in g.sides:
            y=s*(w-.155)
            g.wheel(x,y,r,r*.979,.29,s,False,j)
            for k in range(4):
                g.box(x,s*.583,r+.099+k*.035,.71+k*.081,.089,.033,m.i)
            if m.mid:
                for h in (-1,1):
                    g.box(x+.46*h,y,.596,.039,.339,.433,m.r,rot=h*.094)
    g.box(l+.881,0,.571,.293,.159,.11,m.d,.04)
    g.disc(l+1.064,0,.571,.099,.068,m.i)
    g.disc(l+1.064,0,.571,.055,.073,m.r)
    g.use('Legacy')
    g.aerial(2.62)
    g.use()

def short(g):
    trailer(g,2.475,1.164,1.608,.373,2.439,'flat',
            [(-1.737,1.019,'louvre'),(-.539,.936,'locker'),(.791,.844,'door'),(1.825,.732,'locker')],
            [(-1.212,1.182,'locker'),(.118,1.106,'locker'),(1.46,1.181,'louvre')])
    ladder(Skin(g),-2.09,-1.164,.205,2.41,-1)

def long(g):
    trailer(g,2.949,1.274,1.966,.406,2.269,'hip',
            [(-2.331,.679,'locker'),(-.752,1.035,'louvre'),(.47,.836,'door'),(1.73,1.396,'locker')],
            [(-1.96,1.271,'louvre'),(-.441,1.292,'locker'),(1.061,1.337,'locker'),(2.364,.788,'glass')])
    m=Skin(g)
    ladder(m,-1.617,1.274,.184,2.187,1)
    for s in g.sides:
        g.box(-2.389,s*.571,2.59,.684,.682,.123,m.d,.053)
        g.vents(-2.389,s*.571,2.66,.546,.56)

def roundtop(g):
    trailer(g,2.718,1.076,1.637,.392,2.219,'barrel',
            [(-1.806,1.091,'locker'),(.11,1.233,'locker'),(1.731,.885,'door')],
            [(-1.792,.926,'glass'),(-.414,1.28,'louvre'),(1.484,1.492,'locker')])
    ladder(Skin(g),-.946,1.076,.189,2.176,1)

def workshop(g):
    trailer(g,3.191,1.181,2.204,.403,2.315,'barrel',
            [(-2.49,1.077,'louvre'),(-1.237,1.138,'locker'),(.586,.909,'door'),(2.166,1.343,'locker')],
            [(-2.206,1.353,'locker'),(-.654,1.386,'locker'),(.957,1.393,'locker'),(2.471,1.221,'louvre')])
    m=Skin(g)
    ladder(m,-.296,1.181,.202,2.29,1)
    for s in g.sides:
        if s>0:
            for z in (.996,1.156,1.316):g.rod((-3.384,-.914,z),(-3.384,.914,z),.074,m.d,16)
        g.box(-3.397,s*.667,1.178,.182,.073,.569,m.i,.019)

BODIES=dict(son9_radar=roundtop,son30_radar=workshop,s125_radar=short,s75_radar=long)


def steps(m,x,y,z,s):
    g=m.g
    for j in g.sides:
        u=x+j*.421
        m.rod((u,y,z-.058),(u,y+s*.598,.043),.043,m.i)
        m.rod((u,y+s*.539,.041),(u,y+s*.539,.827),.021,m.i)
        m.pipe([(u,y,z+.822),(u,y+s*.539,.827),(u,y+s*.567,.736)],.024,m.p)
    for j in range(3):
        g.box(x,y+s*(.105+j*.19),z*(1-j/3)-.03,.897,.22,.061,m.d,.014)

def hut(g):
    m=Skin(g)
    twin=g.key=='p14'
    l,w,b,e=(5.191,1.214,.354,2.649) if twin else (3.116,1.244,.442,2.511)
    # Two separated parallel rooms with a joining vestibule on the large plinth.
    if twin:g.box(0,0,1.524,3.563,1.033,2.704,m.d,.103)
    for y in ([1.611,-1.611] if twin else [0]):
        cabin(m,0,y,l,w,b,e,2.866,'flat' if twin else 'barrel')
        for j in g.sides:
            g.box(0,y+j*.831,b-.147,2*l+.172,.189,.259,m.i,.022)
            for k in (-1,0,1):
                g.box(k*(l-.317),y+j*.831,.069,.763,.57,.138,g.edge,.027)
                if not twin:g.box(k*(l-.317),y+j*.831,.167,.577,.39,.13,m.d)
        for s in g.sides:
            if twin and y*s<0:continue
            yy=y+s*w
            x=l*.542*s
            seam(m,x,yy,(b+e)/2,.927,e-b-.12,s,'door')
            steps(m,x,yy,b+.097,s)
            if twin:
                for k in (-4.187,-2.917,-1.647,-.377):
                    seam(m,k*s,yy,1.63,1.076,1.344,s,'louvre' if k<-2 else 'locker')
                seam(m,s*1.093,yy,1.838,1.213,.774,s,'glass')
                g.box(s*4.327,yy+.155*s,1.424,.994,.356,1.662,m.d,.062)
                seam(m,s*4.327,yy+.326*s,1.676,.888,.863,s,'louvre')
                for dz in (.816,.919):
                    m.pipe([(s*4.336,yy+.363*s,dz),(s*4.336,yy+.42*s,dz),(s*3.57,yy+.42*s,dz),
                            (s*3.57,yy+.42*s,dz-.286),(s*3.57,yy,dz-.286)],.032,m.i)
            else:
                seam(m,-s*1.846,yy,1.493,1.315,1.151,s,'louvre')
                seam(m,-s*.215,yy,1.762,1.23,.776,s,'glass')
                for j in (-1,1):g.box(-s*.215+j*.729,yy+s*.049,1.758,.227,.07,.819,m.d,.016)
                ladder(m,-s*2.778,yy,.219,2.439,s)
            for j in range(1,16 if twin else 10):
                u=l*(2*j/(16 if twin else 10)-1)
                if m.mid:g.box(u,yy+s*.004,(b+e)/2,.022,.014,e-b-.174,m.d)
            g.box(x,yy+s*.158,e-.031,1.29,.369,.061,m.d,.014,rot=0)
    g.use('Legacy')
    g.aerial(2.9)
    g.use()

def lorry(g):
    cargo(g,cab_only=True,locker_shift=.145)
    m=Skin(g)
    g.box(-1.558,0,1.131,4.037,1.471,.113,m.d,.031)
    for s in g.sides:
        g.box(-1.829,s*.971,1.281,3.219,.533,.089,m.d,.045)
        g.box(-3.232,s*.994,.897,.058,.468,.739,m.r,rot=-.088)
        g.box(-1.797,s*1.194,1.307,3.191,.066,.123,m.p,.021)
        g.box(-.045,s*.974,1.519,.907,.422,.646,m.d,.061)
        seam(m,-.045,s*1.184,1.517,.849,.56,s,'locker')
        for u in (-3.119,-2.447,-1.854,-1.238,-.629):
            g.box(u,s*.98,1.346,.091,.459,.052,m.p,.012)
        g.box(-3.511,s*.827,.904,.12,.48,.186,m.i,.021)
        for j in (-1,1):
            g.rod((-3.567,s*.827+j*.121,.906),(-3.61,s*.827+j*.121,.906),.066,g.red if j==-1 else g.lamp,24)
    g.use('Legacy')
    g.cargo(-g.L*.207,1.19,g.L*.53)
    if not g.parts['Legacy'][0]:del g.parts['Legacy']
    g.use()

BODIES.update(p14=hut,prv11=hut,bm21=lorry)

def carrier(g):
    m=Skin(g)
    late=g.key=='pu12m'
    r=.579 if late else .559
    lip=1.233 if late else 1.192
    # The belly narrows between wheels, then sweeps up to the bow.
    def section(x,w,z,top):
        return [(x,y,t) for y,t in m.rolled([(-w,top),(-w,z+.187),(-w*.651,z),
                        (w*.651,z),(w,z+.187),(w,top)],.083)]
    m.sweep([section(x,w,z,lip+.031) for x,w,z in
             [(-3.627,.677,.914),(-3.376,.801,.428),(-3.08,.82,.373),
             (2.829,.82,.373),(3.311,.762,.647),(3.676,.672,.948)]],m.d)
    axles=(-2.64,-.926,.926,2.64) if late else (-2.642,-1.011,.846,2.497)
    for j,x in enumerate(axles):
        m.rod((x,-1.123,r),(x,1.123,r),.117,m.i,28)
        for s in g.sides:
            g.wheel(x,1.104*s,r,r*.978,.46,s,False,j)
            m.rod((x-.427,.803*s,.916),(x,.813*s,r),.036,m.d)
    def ring(z,w,a,b,cut):
        p=[(b,w*.705),(b-cut,w),(a+.258,w),(a,w-.234),(a,-w+.234),
           (a+.258,-w),(b-cut,-w),(b,-w*.705)]
        return [(x,y,z) for x,y in m.rolled(p,.087)]
    m.sweep([ring(lip,1.321,-3.636,3.746,.475),ring(lip+.083,1.384,-3.728,3.798,.541),
             ring(lip+.146,1.362,-3.719,3.775,.537)],m.p)
    m.sweep([ring(lip+.063,1.399,-3.747,3.809,.538),ring(lip+.101,1.399,-3.747,3.809,.538)],m.i)
    h=g.H*.704
    m.sweep([ring(lip+.126,1.279,-3.603,3.703,.529),ring(h-.051,1.063,-3.336,3.305,.612),
             ring(h,1.004,-3.306,3.266,.614)],m.p)
    # Distinct shoulder boxes, access covers and lashing loops.
    for s in g.sides:
        y=s*1.253
        for u,w in ([(-2.142,1.658),(-.578,1.284),(.775,1.294)] if late else
                    [(-2.451,1.035),(-1.244,1.211),(.375,1.867)]):
            g.box(u,y,h-.102,w,.229,.336,m.p,.043)
            g.box(u,y,h+.058,w+.021,.254,.048,m.d,.029)
            for j in (-1,1):
                x=u+j*w*.322
                g.box(x,y+s*.12,h-.023,.055,.038,.107,m.i,.009)
                if m.mid:
                    g.box(x,y+s*.145,h-.057,.049,.029,.055,g.edge,.005)
        m.pipe([(1.663,y,h-.24),(1.792,y,h+.034),(2.651,y,h+.034),(2.766,y,h-.246)],.021,m.i)
        for x in (-3.254,3.11):
            if m.mid:m.pipe([(x-.079,s*1.26,lip+.14),(x-.079,s*1.26,lip+.238),
                               (x+.079,s*1.26,lip+.238),(x+.079,s*1.26,lip+.14)],.021,m.i)
        g.box(-3.621,.867*s,lip+.184,.108,.228,.192,m.i,.042)
        g.box(-3.684,.867*s,lip+.194,.035,.176,.116,g.red,.017)
        for x in (-2.517,-1.542):
            g.vents(x,s*.482,h+.014,.823,.717 if late else .622)
        y=.779*s
        g.box(3.498,y,lip+.278,.269,.349,.277,m.d,.058,rot=.384)
        for x,radius,c in ((3.578,.133,m.i),(3.642,.111,g.edge),(3.659,.089,g.lamp)):
            m.rod((x,y,lip+.281),(x+.023,y,lip+.281),radius,c,24)
        if m.mid:
            m.pipe([(3.645,y-.151,lip+.146),(3.675,y-.151,lip+.446),
                    (3.675,y+.151,lip+.446),(3.645,y+.151,lip+.146)],.017,m.i)
    # Low glazed forward cabin with a sloping screen, raised drip lip and rubber seals.
    end=2.673 if late else 2.805
    top=g.H-.061
    back=.498 if late else .738
    def strip(z,a,b,w):
        return [(x,y,z) for x,y in m.rolled([(a,-w),(b,-w),(b,w),(a,w)],.143)]
    m.sweep([strip(h-.039,back,end,1.013),strip(top-.022,back+.151,end-.331,.921)],m.p)
    m.sweep([strip(top-.071,back+.057,end-.266,.987),strip(top-.015,back+.088,end-.293,.968),
             strip(top+.031,back+.213,end-.418,.877)],m.d)
    for s in g.sides:
        for t,c in ((0,m.r),(.042,g.glass)):
            loop=m.rolled([(.066+t,h+.059+t),(.873-t,h+.059+t),(.791-t,top-.108-t),(.066+t,top-.108-t)],.054)
            m.sweep([[(end-.331*(z-h+.039)/(top-h+.017)+d,y*s,z) for y,z in loop]
                     for d in (t*.505-.006,t*.505+.021)],c)
        m.window((back+end)*.5-.087,s*.964,(top+h)/2-.024,end-back-.775,top-h-.178,s,.147)
        g.box(back+.643,.993*s,(top+h)/2-.023,.037,.041,top-h-.171,m.i,rot=.147)
        if m.mid:
            m.rod((end+.028,s*.257,h+.074),(end-.164,s*.584,h+.329),.013,m.i)
            m.rod((end-.15,s*.258,h+.319),(end-.15,s*.761,h+.319),.012,m.i)
    g.hatch(-.478,0,h+.026,.372)
    if late:
        g.box(-.181,-.731,h+.139,1.065,.488,.247,m.d,.056)
        g.box(-.181,-.731,h+.276,1.08,.513,.059,m.p,.019)
    else:
        g.roll(-.148,.755,h+.129,.921,.148)
    g.use('Legacy')
    g.disc(0,0,h+.83,.04,1.65,m.i)
    g.use()

BODIES.update(pu12=carrier,pu12m=carrier)
