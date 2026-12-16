"""Visual body studies for the fleet scenery. No simulation or game logic."""
from math import sin,cos,pi,tau,atan2,hypot,asin


# Oxidation strength and top fade for the eight existing static scenery props.
FINISH=dict(s125_launcher=(.29,.13),s75_launcher=(.34,.17),zu23=(.42,.19),
            s60_gun=(.33,.11),ks30_gun=(.26,.21),d30=(.39,.23),mortar_82=(.22,.19),spg9=(.31,.14))

# Artistic variants within the existing game envelopes. No measured equipment dimensions.
# wheel count, wheel spread, offset, gap accents, toe, stern, shoulder, trim, lockers, pad style, baggage
PROFILES={
 'kub_launcher':(6,.658,.002,'even',.27,.12,.84,'lip','32121',1,'roll'),
 'kub_radar':(6,.658,.002,'even',.27,.12,.84,'lip','22122',1,'case'),
 'strela10':(6,.686,-.004,'pairs',.32,.055,.90,'bare','3101',0,'rack'),
 'p40':(7,.694,.0,'even',.26,.07,.88,'lip','23213',2,'case'),
 't55':(5,.655,-.011,'front',.29,.08,.84,'bare','21211',1,'roll'),
 't55_rebels':(5,.655,-.011,'front',.29,.08,.84,'bare','20211',1,'rack'),
 'bmp1':(6,.66,-.014,'pairs',.416,.038,.925,'rubber','3001',0,'roll'),
 'bmp1_warsaw_pact':(6,.66,-.014,'pairs',.416,.038,.925,'rubber','2101',0,'case'),
 'zsu_23_4':(6,.652,-.006,'rear',.288,.082,.864,'lip','21232',2,'rack'),
 'm1':(7,.673,-.003,'even',.35,.105,.908,'skirt','11001',0,'case'),
 'm60a3':(6,.672,.006,'pairs',.31,.129,.825,'lip','32212',1,'rack'),
 'leopard1':(7,.684,-.003,'front',.354,.083,.861,'rubber','22112',2,'roll'),
 'leopard2':(7,.662,-.007,'pairs',.317,.049,.924,'skirt','11011',2,'rack'),
 'm2':(6,.65,-.009,'rear',.336,.056,.938,'skirt','21102',2,'case'),
 'm3':(6,.65,-.009,'rear',.336,.056,.938,'skirt','23201',2,'rack'),
 'marder':(6,.677,-.008,'even',.387,.026,.907,'rubber','23112',1,'roll'),
 'm113':(6,.631,-.009,'even',.314,.013,.937,'bare','101',0,'rack'),
 'm109':(6,.678,-.003,'pairs',.324,.057,.887,'bare','2121',1,'case'),
 'm110':(5,.638,.016,'rear',.294,.103,.801,'bare','01132',1,'roll'),
 'mlrs':(6,.662,-.014,'rear',.242,.067,.863,'lip','21101',0,'case'),
 't72':(6,.655,-.002,'front',.344,.107,.876,'rubber','22221',1,'case'),
 't64':(6,.644,.009,'even',.303,.092,.829,'skirt','31311',2,'roll'),
 'bmp2':(6,.664,-.011,'pairs',.381,.025,.918,'rubber','20212',0,'case'),
 '2s1':(6,.693,-.012,'even',.357,.029,.904,'lip','21201',0,'rack'),
 '2s3':(6,.665,.006,'rear',.317,.047,.862,'bare','31021',2,'case'),
 'sk105':(5,.662,-.009,'pairs',.398,.095,.835,'lip','2012',1,'rack'),
 'saurer_4k4f':(6,.64,-.005,'front',.317,.018,.926,'bare','1011',2,'roll'),
 # Body station positions expressed as fractions of the catalogue length.
 'osa_9a33':((-.338,-.026,.328),.60,.393,.174,.822,'2231','case'),
 'dummy_osa':((-.338,-.026,.328),.60,.393,.174,.822,'2101','roll'),
 'btr60':((-.34,-.134,.125,.333),.545,.318,.185,.798,'2311','roll'),
 'btr60_rebels':((-.34,-.134,.125,.333),.545,.318,.185,.798,'2011','rack'),
 'btr70':((-.354,-.147,.119,.325),.563,.368,.152,.836,'11221','case'),
 'strela1_9p31':((-.277,.264),.508,.317,.179,.851,'211','rack')
}


def layout(key,L,W):
    """Reference stations shared by the mesh, fitted cameras and clearance checks."""
    p=PROFILES[key]
    if isinstance(p[0],tuple):
        return [(q*L,p[1],p[1]*.976) for q in p[0]]
    n,span,centre,accent=p[:4]
    gaps=[1.0]*(n-1)
    if accent=='front':gaps[-1]=1.167
    if accent=='rear':gaps[0]=1.147
    if accent=='pairs':gaps[1::2]=[1.083]*len(gaps[1::2])
    pitch=L*span/sum(gaps)
    r=min(.381,pitch*.456)
    xs=[(centre-span*.5)*L+pitch*sum(gaps[:i]) for i in range(n)]
    rollers=[(x,r+.098,r) for x in xs]
    for s in (-1,1):
        x=s*L*.421
        dx=abs(x-xs[0 if s<0 else -1])
        a=min(.287,L*.042)
        z=.905-a
        # Leave space between the inner rims and the two elevated end wheels.
        while hypot(dx,z-r-.098)<a+r+.035:
            a-=.008
            z=.905-a
        rollers.append((x,z,a))
    return rollers

def belt(rollers,follow=False):
    # A closed loop of external tangents and circular arcs, sampled at equal pitch.
    # Keep some clearance for the chords at the two smallest radii.
    p0,p1=rollers[0],rollers[-3]
    left,right=rollers[-2:]
    run=[]
    def arc(w,a,b):
        x,z,r=w
        r+=.046
        count=max(3,round((b-a)*13))
        for k in range(count+1):
            theta=a+(b-a)*k/count
            run.append((x+r*cos(theta),z+r*sin(theta)))
    def tangent(w1,w2):
        x,z,r=w1
        u,v,t=w2
        return atan2(v-z,u-x)-pi*.5+asin((r-t)/hypot(u-x,v-z))
    q=tangent(p1,right)
    a=tangent(left,p0)
    arc(p1,-pi*.5,q)
    arc(right,q,pi*.5)
    # A shallow dip at each span on the upper run.
    for j in range(1,40):
        f=j/40
        top=.951
        if follow:
            top=(right[1]+right[2])*(1-f)+(left[1]+left[2])*f+.046
        run.append((right[0]*(1-f)+left[0]*f,top-.033*sin(4*pi*f)**2))
    arc(left,pi*.5,2*pi+a)
    arc(p0,2*pi+a,1.5*pi)
    return run

def shoes(m,rollers,y,s,width,style,follow=False):
    g=m.g
    path=belt(rollers,follow)
    lengths=[0.]
    for (x,z),(u,v) in zip(path,path[1:]+path[:1]):
        lengths.append(lengths[-1]+hypot(u-x,v-z))
    length=lengths[-1]
    pitch=(.147,.162,.155)[style]
    if min(q[2] for q in rollers)<.13:pitch=.122
    count=round(length/pitch) if m.fine else (70 if m.mid else 44)
    def sample(d):
        from bisect import bisect_right
        d%=length
        i=bisect_right(lengths,d)-1
        f=(d-lengths[i])/(lengths[i+1]-lengths[i])
        return tuple(a*(1-f)+b*f for a,b in zip(path[i],path[(i+1)%len(path)]))
    import fleet_stage as stage
    start=stage.mark(g,'Hull')
    knots=[(x,-y,z) for x,z in (sample(length*j/count) for j in range(count))]
    prototype=stage.u_index(knots)
    for j in range(count):
        if j==prototype:first=stage.mark(g,'Hull')
        x,z=sample(length*j/count)
        u,v=sample(length*(j+1)/count)
        a,b=(x+u)*.5,(z+v)*.5
        d=hypot(u-x,v-z)
        t=-atan2(v-z,u-x)
        # Basic link, contact face, transverse cleat and visible pin head.
        g.box(a,y,b,d*(.966 if m.fine else 1.014),width,.059 if m.fine else .085,m.i,rot=t)
        if m.fine:
            def pad(dx,dy,depth,l,w,h,c):
                g.box(a+dx*cos(t)-depth*sin(t),y+dy,b-dx*sin(t)-depth*cos(t),l,w,h,c,rot=t)
            if style==0:
                pad(0,0,.037,d*.749,width*.733,.031,m.r)
            elif style==1:
                pad(d*.137,0,.037,d*.256,width*.935,.031,g.tread)
            else:
                for h in (-1,1):
                    pad(0,h*width*.222,.037,d*.78,width*.386,.031,m.r)
            m.rod((x,y+s*width*.424,z),(x,y+s*width*.519,z),.026,m.d,8)
            if j%2==0:m.rod((x,y+s*width*.515,z),(x,y+s*width*.536,z),.017,g.edge,6)
        if j==prototype:last=stage.mark(g,'Hull')
    stage.record(g,start,'Hull',(first,last),knots)

def rim(m,x,y,z,r,w,s,i,style,outer):
    g=m.g
    g.use('Wheel_%s_%02d'%('L' if s<0 else 'R',i),(x,y,z),'Y')
    def layer(a,b,rad,colour,n=32,end=None):
        m.rod((x,y+s*w*a,z),(x,y+s*w*b,z),r*rad,colour,n,r*end if end else None)
    layer(-.45,.416,.993,m.i if outer else m.r)
    layer(.396,.443,.891,m.p)
    if m.mid:
        layer(.436,.456,.764,m.d)
        layer(.45,.502,.534 if style!=1 else .67,m.p,32,.459 if style!=1 else .4)
        layer(.495,.536,.289,m.i,22)
        layer(.526,.566,.237,m.p,22,.181)
    if m.fine:
        g.ferrule(x,y+s*w*.45,z,r*.814,.012,m.p,30)
        g.ferrule(x,y+s*w*.485,z,r*.427,.009,m.i,24)
        n=10 if outer else (6,8,10)[style]
        for j in range(n):
            q=j*tau/n
            if outer or style!=1:
                u,v=x+r*.631*cos(q),z+r*.631*sin(q)
                m.rod((u,y+s*w*.452,v),(u,y+s*w*.464,v),r*(.079 if outer else .098),m.i,10)
            u,v=x+r*.342*cos(q),z+r*.342*sin(q)
            m.rod((u,y+s*w*.493,v),(u,y+s*w*.526,v),r*.035,g.edge,6)
    g.use()

def crawler(m,p):
    g=m.g
    L,W=g.L,g.W
    rollers=layout(g.key,L,W)
    width=W*(.171,.162,.176)[p[-2]]
    for s in g.sides:
        y=s*W*.403
        for i,(x,z,r) in enumerate(rollers):
            rim(m,x,y,z,r,width*.853,s,i,p[-2],i>=p[0])
            m.rod((x,0,z),(x,y,z),r*.26,m.i,16)
            if m.mid:
                m.rod((x+.226,s*W*.296,.616),(x,s*W*.314,z),.052,m.d,12)
        shoes(m,rollers,y,s,width,p[-2])
        g.box(0,y,1.057,L*.962,width+.073,.096,m.d,.062)
        g.box(-.479*L,y,.736,.056,width+.022,.626,m.r,.009,rot=.067)
        if m.mid:
            for j in (-1,1):
                g.box(-.482*L,y+j*.286*width,.997,.067,.098,.116,m.i,.013)
        trim=p[7]
        if trim=='bare':continue
        count=p[0]+int(trim=='skirt')
        over=W*.497+.027
        for i in range(count):
            x=L*.892*((i+.5)/count-.5)
            size=L*.892/count
            h={'lip':.143,'rubber':.295,'skirt':.477}[trim]
            if i in (0,count-1):h*=.76
            colour=m.r if trim=='rubber' else (m.p if trim=='skirt' else m.d)
            g.box(x,over*s,1.091-h/2,size-.014,.054,h,colour,.018)
            if m.mid:
                g.box(x,over*s,1.08,size-.012,.081,.045,m.d,.006)
                if trim=='skirt':
                    g.box(x,(over+.024)*s,1.056-h/2,size-.084,.028,h-.132,m.p,.009)
                for j in (-1,1):
                    u=x+j*size*.365
                    m.rod((u,over*s,1.077),(u,(over+.056)*s,1.077),.017,g.edge,7)
    return 1.104

def tyres(m,p):
    g=m.g
    L,W=g.L,g.W
    anchors=layout(g.key,L,W)
    for i,(x,r,radius) in enumerate(anchors):
        m.rod((x,-W*.41,r),(x,W*.41,r),.096,m.i,24)
        for s in g.sides:
            y=W*.404*s
            g.wheel(x,y,r,radius,W*.153,s,False,i)
            # Pressed half wings with an open space between the tyres.
            angle=.841 if len(anchors)==4 else 1.076
            rows=[]
            for v in [y-W*.091,y+W*.091]:
                rows.append([(x+(r+d)*sin(t),v,r+(r+d)*cos(t)) for d,k in ((.097,1),(.063,-1))
                             for t in [k*angle*(j/8-1) for j in range(17)]])
            m.sweep(rows,m.d)
            if m.mid:
                m.pipe(rows[1 if s>0 else 0][:17],.014,m.p)
                g.box(x-r-.096,y,r*.954,.041,W*.157,r*.905,m.r,.01,rot=.079)
            for k in (-1,1):
                m.rod((x+k*.319,W*.284*s,r+.28),(x,W*.291*s,r),.057,m.i)
    return 2*p[1]+.084


def shell(m,b,lip,toe,stern,shoulder):
    g=m.g
    L,W=g.L,g.W
    # Cross sections along the body. The lower tub stays between the wheel wells.
    def belly(x,f,z,top):
        return [(x*L,y*W,h) for y,h in [(-f,top),(-f,z+.062),(-f*.78,z),
                                        (f*.78,z),(f,z+.062),(f,top)]]
    m.sweep([belly(-.477,.218,.749,lip),belly(-.476+stern*.363,.289,.407,lip),
             belly(.475-toe*.48,.294,.413,lip),belly(.476,.207,.827,lip)],m.d)
    def deck(z,a,c,w,d):
        v=W*w
        return [(x,y,z) for x,y in m.rolled([(a*L,-v*.831),((a+d*.58)*L,-v),
            ((c-d)*L,-v),(c*L,-v*.722),(c*L,v*.722),((c-d)*L,v),
            ((a+d*.58)*L,v),(a*L,v*.831)],.041)]
    m.sweep([deck(lip-.041,-.467,.465,.394,.053),deck(lip+.013,-.487,.498,.486,.062),
             deck(lip+.049,-.482,.488,.482,.057)],m.d)
    base=min(lip+.033,b-.092)
    mid=base+(b-base)*.259
    m.sweep([deck(base,-.475,.485,.433,.054),deck(mid,-.473,.478,.434,.056),
             deck(b,-.474+stern*.34,.478-toe*.33,.402*shoulder,.035)],m.p)
    end=.478-toe*.33
    a=-.474+stern*.34
    g.box((a+end)*L*.5,0,b-.011,L*(end-a-.012),W*shoulder*.762,.044,m.d,.095)
    for s in g.sides:
        y=s*W*.326
        for j in g.sides:
            x=j*L*.464
            z=lip+.115
            g.box(x,y,z,.207,.214,.174,m.d,.046)
            m.rod((x+j*.092,y,z),(x+j*.145,y,z),.093,m.i,24)
            m.rod((x+j*.143,y,z),(x+j*.151,y,z),.074,g.lamp if j>0 else g.red,24)
            if m.mid:
                m.pipe([(x+j*.146,y+q,z+h) for q,h in
                        [(-.113,-.086),(-.113,.099),(-.089,.122),(.089,.122),(.113,.099),(.113,-.086)]],.012,m.i)
        g.box(-.464*L,s*W*.184,.832,.194,.392,.103,m.i,.017)
        if m.mid:
            m.pipe([(-.463*L,y*.613,.875),(-.496*L,y*.613,.728),
                    (-.496*L,y*.456,.728),(-.463*L,y*.456,.875)],.027,m.d)
        g.vents(-.321*L,s*W*.169,b+.038,L*.148,W*.219)
        if g.tracked and b>1.31:
            g.box(-L*.448,W*.184*s,lip+.105,.403,.542,.174,m.p,.053)
        if m.mid:
            # Recessed side rail and small tie-down loops.
            for i in range(11):
                x=(i-5)*L*.079
                g.disc(x,W*.469*s,lip+.057,.013,.026,g.edge,8)

def bags(m,b,lip,layout_code,gear):
    g=m.g
    L,W=g.L,g.W
    for s in g.sides:
        y=W*.414*s
        pitch=(.709 if g.tracked else .611)*L/len(layout_code)
        for i,code in enumerate(layout_code):
            if code=='0':continue
            x=-.409*L+pitch*(i+.5)
            h=min(.384,max(.138,b-lip-.027))*{'1':.706,'2':.934,'3':1.131}[code]
            if g.truck:h=.147
            z=lip+.047
            w=W*.141
            g.box(x,y,z+h*.5,pitch-.035,w,h,m.p,.038)
            g.box(x,y,z+h,pitch-.017,w+.023,.037,m.d,.018)
            if m.mid:
                for j in g.sides:
                    u=x+j*pitch*.307
                    g.box(u,y+s*w*.499,z+h-.061,.046,.033,.113,m.i,.007)
                    m.rod((u-.032,y+s*(w*.5+.017),z+h-.041),
                          (u+.032,y+s*(w*.5+.017),z+h-.041),.012,g.edge,8)
                if code=='3':
                    for j in range(5):
                        g.box(x+(j-2)*pitch*.089,y+s*w*.502,z+h*.5,pitch*.042,.027,h*.724,m.d,.007)
            if i==0 and not g.truck:
                top=z+h+.016
                if (gear=='roll' and s<0) or (s>0 and gear=='case'):
                    if m.fine:g.roll(x,y,top+.119,pitch*.926,.145)
                    else:m.rod((x-.44*pitch,y,top+.117),(x+.44*pitch,y,top+.117),.134,g.fabric,20)
                elif gear=='rack' and s>0:
                    for k in g.sides:
                        u=x+k*pitch*.418
                        m.pipe([(u,y+k*w*.487,top),(u,y+k*w*.487,top+.217),
                                (u,y-k*w*.487,top+.217),(u,y-k*w*.487,top)],.018,m.i)
                        m.rod((x-.418*pitch,y+k*w*.487,top+.217),(x+.418*pitch,y+k*w*.487,top+.217),.018,m.i)
                    g.box(x,y,top+.088,pitch*.743,w*.806,.172,g.fabric,.049)
                else:
                    g.box(x,y,top+.072,pitch*.856,w*.848,.147,m.d,.042)
                    for j in g.sides:g.box(x+j*pitch*.24,y,top+.078,.045,w*.882,.156,m.i,.006)

def cockpit(m,lip,b,short):
    g=m.g
    L,W=g.L,g.W
    a=(.155 if short else .206)*L
    end=.436*L
    z=b+.557 if not short else 2.339
    w=W*.351
    def row(h,back,front,width):
        return [(x,y,h) for x,y in m.rolled([(back,-width),(front,-width),
                                               (front,width),(back,width)],.111)]
    m.sweep([row(lip+.042,a,end,w),row(b+.027,a,end-.024,w),
             row(z,a+.116,end-.273,w-.089)],m.p)
    m.sweep([row(z-.028,a+.064,end-.231,w-.031),row(z+.017,a+.084,end-.248,w-.05),
             row(z+.039,a+.149,end-.304,w-.118)],m.d)
    for s in g.sides:
        for margin,c in [(0,m.r),(.034,g.glass)]:
            pts=m.rolled([(.044+margin,b+.074+margin),(w-.132-margin,b+.074+margin),
                          (w-.199-margin,z-.081-margin),(.044+margin,z-.081-margin)],.049)
            m.sweep([[(end-.024-.249*(v-b-.027)/(z-b-.027)+d,s*y,v) for y,v in pts]
                     for d in (margin*.523-.003,margin*.523+.02)],c)
        m.window((a+end)*.5-.081,(w-.041)*s,(b+z)/2,end-a-.516,z-b-.167,s,.089/(z-b))
        if m.mid:
            m.pipe([(end-.051,s*.122,b+.068),(end-.156,s*.441,b+.253)],.013,m.i)
            m.rod((end-.156,s*.293,b+.253),(end-.156,s*.631,b+.253),.011,m.i)
            g.box(a+.294,s*(w-.009),b-.05,.146,.045,.027,g.edge)

def build(g):
    from field_service import Skin
    m=Skin(g)
    p=PROFILES[g.key]
    b=1.48 if g.tank else min(1.94,g.H*.704)
    if g.radar:b=1.58
    if g.truck:b=1.19
    if g.tracked:
        lip=crawler(m,p)
        toe,stern,shoulder=p[4:7]
        layout_code=p[8]
    else:
        lip=tyres(m,p)
        toe,stern,shoulder=p[2:5]
        layout_code=p[5]
    shell(m,b,lip,toe,stern,shoulder)
    bags(m,b,lip,layout_code,p[-1])
    if g.key in ('m113','saurer_4k4f'):
        g.disc(.13*g.L,0,b+.043,.351,.079,m.d,40)
        for s in g.sides:
            g.box(-.084*g.L,s*.204*g.W,b+.026,.918,.72,.05,m.p,.067)
            g.box(-.084*g.L,s*.204*g.W,b+.058,.831,.656,.025,m.d,.062)
    if not g.tracked or g.truck:cockpit(m,lip,b,g.truck)
    return b
