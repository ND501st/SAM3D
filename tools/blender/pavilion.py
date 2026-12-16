"""Pass 21. Original exterior sculpture, with shapes expressed in scene space.
No simulation parameters, controls, internals or equipment logic.
"""
from math import pi,tau,sin,cos,sqrt
from field_service import Skin
import enamel
from site_bodies import seam,ladder
from line_bodies import rail,vents
from crest import quilt,lid

STUDIES=set('s75_radar s125_radar son9_radar son30_radar p14 p15 p18 p19 prv11 p40 kub_radar kub_launcher osa_9a33 dummy_osa strela1_9p31 strela10 zsu_23_4 s75_launcher s125_launcher zu23 s60_gun'.split())
SITES=set('s75_radar s125_radar son9_radar son30_radar p14 p15 p18 p19 prv11'.split())
# Sun-faded variations of the field enamel. Keep exposed steel distinct.
def tones(g):
    a={'s75_radar':'494f37','s125_radar':'51543a','son9_radar':'4b503d',
       'son30_radar':'56553c','s75_launcher':'575c46','s125_launcher':'5d6048',
       'p14':'596148','p18':'484e35','p19':'545941','p15':'4b523c',
       'prv11':'495038','p40':'68694c','kub_radar':'575b40','kub_launcher':'54583e',
       'osa_9a33':'4a5136','strela1_9p31':'5c5f44','zsu_23_4':'51573b','strela10':'595c3f'}
    return g.rgb(a[g.key]) if g.key in a else g.paint

def stripe(m,pts,r,col,closed=False):
    m.pipe(pts,r,col,8,closed)

def ribbon(m,a,b,drop,n=10):
    if not m.mid:return
    def pick(t):
        x,y,z=[u*(1-t)+v*t for u,v in zip(a,b)]
        return x,y,z-drop*4*t*(1-t)
    stripe(m,[pick(j/n) for j in range(n+1)],.016,m.r)

def railings(m,x1,x2,y,z,h,n):
    if not m.mid:return
    for j in range(n+1):
        u=x1+j*(x2-x1)/n
        m.rod((u,y,z-.043),(u,y,z+h),.021,m.d)
    for v in (.45,1):
        m.rod((x1,y,z+h*v),(x2,y,z+h*v),.017,m.p)

def roundel(m,x,y,z,rx,ry,depth,tilt,openwork=False):
    g=m.g
    n=(40,24,12)[g.lod]
    def at(u,v,t=0):
        a=depth*(u*u+v*v)+t
        return (x+cos(tilt)*a-sin(tilt)*ry*v,y+rx*u,z+sin(tilt)*a+cos(tilt)*ry*v)
    def ring(r,t=0):
        return [at(r*cos(j*tau/n),r*sin(j*tau/n),t) for j in range(n)]
    edge=.024*min(1.43,rx+.3)
    if not openwork:
        m.sweep([ring(k,u) for k,u in [(.19,-edge),(.51,-edge),(.821,-edge),(1,-edge),(.999,.016),
            (.812,.016),(.502,.016),(.18,.016)]],m.p)
    else:
        for j in range(1,(7,5,3)[g.lod]):
            stripe(m,ring(j/(7,5,3)[g.lod]),edge*.41,m.p,True)
    stripe(m,ring(1),edge,m.d,True)
    if m.mid:
        stripe(m,ring(.932,-edge*2),edge*.546,m.d,True)
        steps=16 if m.fine else 8
        for j in range(steps):
            a=tau*j/steps
            stripe(m,[at(k*cos(a),k*sin(a),-edge*1.09) for k in (.048,.318,.562,.78,.991)],
                   edge*(.92 if j%2==0 else .64),m.d)
    m.rod(at(0,0,-.178),at(0,0,.073),min(rx,ry)*.161,m.d,28)
    for s in g.sides:
        stripe(m,[at(0,0,depth+.206),at(s*.52,-.799),at(s*.526,-.796,-.037)],.015,m.i)
    m.rod(at(0,0,depth+.069),at(0,0,depth+.244),edge*2.78,m.p,18)

def plinth(m,x,y,z,w,h):
    for f,rad,dep,col in [(.12,1,.241,m.d),(.41,.917,.391,m.p),(.72,.798,.261,m.i),(.913,.849,.19,m.p)]:
        m.g.disc(x,y,z+f*h,rad*w,dep*h,col,40)
    if m.fine:
        for j in range(18):
            a=j*tau/18
            m.g.disc(x+.953*w*cos(a),y+.953*w*sin(a),z+.25*h,.016,.026,m.i,6)

def trellis(m,x,y,z,length,h,thick,steps):
    p,d=m.p,m.d
    r=min(.049,h*.087)
    for s in (-1,1):
        for t in (-1,1):
            m.rod((x+s*thick,y-length,z+t*h),(x+s*thick,y+length,z+t*h),r,p)
        for j in range(steps+1):
            v=y-length+2*length*j/steps
            m.rod((x+s*thick,v,z-h),(x+s*thick,v,z+h),r*.69,d)
            if j<steps and m.mid:
                a=h*(-1 if j%2==0 else 1)
                m.rod((x+s*thick,v,z+a),(x+s*thick,v+2*length/steps,z-a),r*.764,d)
            if j%2==0:
                for t in (-1,1):m.rod((x-thick,v,z+t*h),(x+thick,v,z+t*h),r*.95,d)

def base(m,half,wide,axle,r,height,yshift=0):
    # A short wheeled exhibition stand and skirted mudguards.
    g=m.g
    b=m.box
    b(0,0,height-.07,half*2,1.608*wide,.162,m.d,.037)
    for s in g.sides:
        b(0,s*wide*.58,height-.21,half*2+.043,.148,.201,m.i,.021)
        for t in g.sides:
            x=(half-.063)*t
            b(x,.76*wide*s,height-.129,.24,.442*wide,.176,m.p,.018)
            b(x+t*.141,s*wide*.746,height-.115,.064,.227,.114,m.i,.013)
            b(x+t*.181,s*wide*.746,height-.115,.029,.18,.07,g.red if t<0 else g.lamp,.011)
    for j,x in enumerate((-axle+yshift,axle+yshift)):
        m.rod((x,-wide,r),(x,wide,r),.078,m.i,22)
        b(x,0,(r+height)/2,.251,1.189,height-r,m.d,.036)
        for s in g.sides:
            y=wide*s
            g.wheel(x,y,r,.987*r,r*.627,s,False,j)
            g.use()
            b(x,y,2*r+.082,2.276*r,.82*r,.064,m.d,.013)
            for t in g.sides:
                b(x+t*1.127*r,y,1.609*r,.044,r*.805,r+.093,m.r,.007,rot=-.112*t)
                if m.mid:
                    m.rod((x+t*r,.647*y,height-.173),(x+t*r,y,2*r+.071),.034,m.d)

def festival(m):
    g=m.g
    b,p,d,i=m.box,m.p,m.d,m.i
    base(m,2.165,1.143,1.392,.544,1.257)
    for s in g.sides:
        b(2.09,s*.699,1.285,.189,1.017,.149,p,.024)
        b(1.917,s*.726,2.143,.126,.777,1.144,d,.043)
        b(1.996,s*.726,2.143,.062,.719,1.067,p,.018)
        for j in range(3):b(2.048,s*.947,1.796+j*.336,.072,.157,.068,d,.011)
        for j in range(3):b(1.915,s*.139,1.835+j*.151,.066,.249,.092,d,.012)
    b(-.009,0,1.297,4.089,2.498,.108,p,.026)
    b(0,0,2.102,3.76,2.299,1.547,p,.098)
    b(0,0,2.874,3.862,2.413,.137,d,.047)
    for s in g.sides:
        for j,x in enumerate((-1.34,-.423,.514,1.361)):
            seam(m,x,s*1.147,2.092,.796,1.358 if j==1 else 1.087,s,'door' if j==1 else 'louvre' if j==3 else 'locker')
        for j in range(3):
            m.pad((-1.865,s*.542,1.646+j*.436),.951,.364,.031,d,(-1,0,0),.052)
            m.pad((-1.907,s*.542,1.646+j*.436),.881,.303,.022,p,(-1,0,0),.036)
        railings(m,-1.847,1.829,s*1.197,2.882,.391,6)
        b(s*1.023,0,2.959,.057,2.269,.086,i,.009)
        ribbon(m,(-1.431,s*1.193,2.88),(.098,s*1.21,2.933),.243)
    ladder(m,-1.783,-1.219,.519,2.89,-1)
    plinth(m,0,0,2.932,.822,.352)
    g.use('Crown',(0,0,3.191),'Z')
    trellis(m,0,0,3.497,2.761,.211,.341,14)
    b(-.13,0,4.062,.971,3.391,.868,d,.138,.876)
    b(.376,0,4.013,.168,3.453,.669,p,.047)
    for s in g.sides:
        b(-.234,s*1.129,4.828,.626,.294,1.369,d,.052,rot=-.174)
        roundel(m,-.032,s*1.041,5.219,.989,.998,.246,.186)
        m.rod((-.386,s*1.739,3.993),(-.041,s*2.465,3.534),.086,i)
        for j in range(3):
            b(.39,.617*s,3.844+.181*j,.188,1.134,.027,d,.008)
    roundel(m,.045,2.673,3.604,.796,.796,.259,.177,True)
    b(-.112,-2.681,4.604,.512,.537,3.417,d,.087)
    for j in (-1,1):
        b(.194,-2.687+.31*j,4.646,.276,.526,3.393,p,.099,.986)
    for j in range(5):
        b(-.169,-2.678,3.354+.629*j,.524,.776,.047,i,.009)
    for j in range(6):
        m.rod((-.416,-1.891,3.734+.086*j),(-.507,1.836,3.734+.086*j),.02,i,9)
    ribbon(m,(-.233,-2.294,4.112),(-.391,-1.242,3.733),.644)

def lantern(m):
    g=m.g
    b,p,d=m.box,m.p,m.d
    base(m,1.736,1.004,1.119,.483,1.104)
    b(0,0,1.271,2.82,1.255,.301,p,.069)
    for s in g.sides:
        for j in g.sides:
            stripe(m,[(j*1.701,.522*s,1.246),(j*1.983,s*1.59,.691),(j*2.116,1.891*s,.355)],.089,d)
            g.disc(2.111*j,s*1.889,.146,.092,.279,m.i)
            g.disc(2.111*j,s*1.889,.055,.257,.109,p)
            b(.432*j,.779*s,1.29,.792,.367,.367,d,.043)
        stripe(m,[(-.517,.47*s,1.406),(-.49,.33*s,2.611),(-.314,.298*s,3.294)],.084,d)
        stripe(m,[(.536,.48*s,1.403),(.474,.37*s,2.532),(.306,.309*s,3.295)],.084,p)
        for j in range(3):
            m.rod((-.497,s*.372,1.469+.497*j),(.447,s*.372,1.938+.497*j),.041,p)
        ribbon(m,(.619,.432*s,1.404),(.296,.28*s,3.087),.458)
    b(0,0,2.427,.708,.684,1.982,d,.082,.739)
    plinth(m,0,0,2.873,.676,.423)
    g.use('Crown',(0,0,3.107),'Z')
    b(0,0,3.416,1.726,1.274,.519,p,.077)
    for s in g.sides:
        railings(m,-1.12,.741,1.051*s,3.344,.549,4)
        b(-.19,.849*s,3.313,1.926,.533,.096,d,.027)
        b(-.364,.524*s,4.203,.589,.256,1.589,d,.062,rot=-.26)
        for j in range(2):
            m.rod((-.57,s*.293,4.56+j*.242),(-.926,s*.836,4.871+j*.32),.079,d)
        # Offset enamelled planes with a graphic chevron silhouette.
        for t in g.sides:
            x=t*.651
            z=4.582+.458*t
            b(x,.991*s,z,1.698,1.888,.579,p,.114,.943,rot=-.635)
            for k in range(3):
                yy=s*(.388+.594*k)
                b(x+.192,yy,z-.238,1.555,.517,.051,d,.017,rot=-.635)
                b(x+.213,yy,z-.258,1.474,.464,.035,p,.012,rot=-.635)
            for side in (-1,1):
                b(x+side*.637,.981*s,z+.466*side,.078,1.907,.611,d,.013,rot=-.635)
            b(x-.175,.982*s,z+.244,1.752,1.892,.101,d,.033,rot=-.635)
            for j in range(4):
                b(x-.214,s*(.312+.419*j),z+.278,1.773,.031,.049,p,.009,rot=-.635)
        ribbon(m,(-.693,.739*s,3.485),(-.287,1.69*s,4.211),.292)
    for s in g.sides:
        m.pipe([(-1.519,.656*s,4.297),(-1.023,.667*s,4.793),(-.236,.483*s,5.332)],.041,d)
        b(-.316,s*.398,3.87,.612,.293,.637,d,.047,.929)
        ribbon(m,(-1.068,.657*s,4.466),(.137,s*.46,3.532),.353)
    b(.131,0,4.728,.859,.938,.787,d,.078)
    b(-.341,0,5.116,1.482,.874,.793,p,.076,.674,rot=-.53)
    b(-.674,0,5.683,1.533,.221,.273,d,.047,rot=-.543)
    ladder(m,-1.039,-1.024,2.175,3.409,-1)


def build(g):
    m=Skin(g)
    if g.key=='s75_radar':festival(m)
    elif g.key=='s125_radar':lantern(m)
    elif g.key in ('son9_radar','son30_radar'):coach(m)
    elif g.key in ('p15','p18','p19'):van(m)
    elif g.key in ('p14','prv11'):grounds(m)
    g.use()


def coach(m):
    from site_bodies import cabin
    g=m.g
    b,p,d=m.box,m.p,m.d
    alt=g.key=='son30_radar'
    l,w,ax,r,e,t=(2.887,1.191,1.967,.468,2.567,2.768) if alt else (2.298,1.124,1.463,.481,2.506,2.676)
    base(m,l,w+.119,ax,r,1.119)
    cabin(m,0,0,l,w,1.113,e,t,'hip' if alt else 'barrel')
    for s in g.sides:
        for j in range(4 if alt else 3):
            step=(l-.082)*2/(4 if alt else 3)
            x=-l+.082+step*(j+.5)
            glass=j==(1 if alt else 2) and s==1
            seam(m,x,w*s,2.116 if glass else 1.82,.63 if glass else step-.092,.473 if glass else e-1.259,
                s,'glass' if glass else 'louvre' if j==2 and alt else 'door' if j==0 else 'locker')
            if m.mid:
                b(x-step*.5,w*s,1.808,.044,.051,1.378,d,.006)
                b(x,s*(w+.025),e-.076,step-.104,.052,.048,d,.008)
                for k in range(4):
                    m.rod((x-step*.39+k*.226,s*w,e-.076),(x-step*.39+k*.226,s*(w+.067),e-.076),.012,m.i,6)
        for x in (-ax,ax):
            m.pipe([(x-.62,w*s,1.082),(x-.52,s*(w+.344),1.124),(x+.51,s*(w+.344),1.124),(x+.62,s*w,1.082)],.023,d)
        ribbon(m,(-l+.137,s*(w+.062),e),(.171,s*(w+.082),e),.206)
        railings(m,-l+.208,l-.273,(w-.355)*s,t-.054,.118,5)
        vents(m,l-.672,s*.432,t+.014,.766,.534,12)
    ladder(m,-2.701 if alt else -.548,-w-.138,.336,t,-1)
    plinth(m,-.357,0,t-.061,.698,.227)
    g.use('Crown',(-.357,0,t+.124),'Z')
    b(-.364,0,t+.372,.644,.537,.529,d,.081,.666)
    if alt:
        for s in g.sides:
            m.rod((-.641,0,t+.255),(-.157,s*.876,t+.953),.058,d)
        roundel(m,-.294,0,t+1.088,1.441,1.164,.386,.371,True)
        b(-.683,0,t+1.01,.474,.722,.487,p,.127)
    else:
        roundel(m,-.347,0,t+.659,1.043,.936,.264,1.092,True)
        m.rod((-.477,0,t+.237),(-.284,0,t+.835),.149,d,24)

def arbor(m,x,z1,z2,width):
    p,d=m.p,m.d
    levels=max(3,round((z2-z1)/(width*1.27)))
    def pt(s,t,j):
        w=width*(1-.36*j/levels)
        return x+s*w,t*w,z1+(z2-z1)*j/levels
    for s in (-1,1):
        for t in (-1,1):
            m.rod(pt(s,t,0),pt(s,t,levels),width*.131,p,12)
            for j in range(levels):
                n1,n2=(-s,t) if t==s else (s,-t)
                m.rod(pt(s,t,j),pt(n1,n2,j),width*.079,p,8)
                m.rod(pt(s,t,j),pt(n1,n2,j+1),width*.059,d,8)
                if m.mid:m.rod(pt(n1,n2,j),pt(s,t,j+1),width*.046,p,7)

def sail(m,x,z,w,h,pitch,mode):
    # The silhouette and the spacing of the visible strands are art-directed per object.
    g=m.g
    p,d=m.p,m.d
    n=(24,16,10)[g.lod]
    def at(u,v,q=0):
        if mode=='crest':
            return (x+pitch*u*u+h*(.185*v*v-.159*v)+q,w*u,z+h*(v*(1-.274*u**4)+.106*u*u))
        if mode=='wide':
            return (x+pitch*u*u+.457*v*v-.176*v+q,w*u,z+h*v*(1-.517*u**6)-.929*u*u)
        if mode=='tall':
            return (x+pitch*v*v+.253*u*u-.176*v+q,w*u*(1-.846*v**6),z+h*v)
        return (x+pitch*u*u+.311*v*v-.219*v+q,w*u,z+h*v*(1-.941*u**4)**.54+.947*u*u)
    r=.039 if mode=='wide' else .032 if mode=='crest' else .026
    for j in range(n+1):
        u=2*j/n-1
        stripe(m,[at(u,v) for v in (-1,-.666,-.333,0,.333,.666,1)],r*(1 if j%3==0 else .44),p)
        if j%4==0 and mode!='wide':
            stripe(m,[at(u,-1),at(u,0,-.424),at(u,1)],r*.97,d)
    nv=(10,6,4)[g.lod]
    for k in range(nv+1):
        v=k*2/nv-1
        stripe(m,[at(2*j/n-1,v) for j in range(n+1)],r*(1.224 if k in (0,nv,nv//2) else .414),d if k%2 else p)
    if m.fine and mode!='wide':
        for j in range(2*n):
            u=(j+.5)/n-1
            stripe(m,[at(u,t) for t in (-1,-.5,0,.5,1)],.007,p)
    if mode=='wide':
        for j in range(-8,9):
            stripe(m,[at(j/8,v) for v in (0,.25,.5,.75,1)],.019,p)
    # One deep shadow across the back breaks up the wire silhouette.
    for s in (-1,1):
        for j in range(6):
            a=s*j/6
            u=s*(j+1)/6
            stripe(m,[at(a,0),at(u,0,-.336),at(a,0,-.336),at(a,0)],r*1.023,d)
        stripe(m,[at(s*.786,0),at(0,0,-.751),at(0,s*.784)],r*1.79,p)

def van(m):
    from road_bodies import early_van,tall_van,late_van
    g=m.g
    b,p,d=m.box,m.p,m.d
    {'p15':early_van,'p18':tall_van,'p19':late_van}[g.key](g)
    g.use()
    x={'p15':-.779,'p19':-1.431,'p18':-1.799}[g.key]
    tall=g.key=='p18'
    early=g.key=='p15'
    for s in g.sides:
        railings(m,-3.328,.288,.809*s,3.161,.23,5)
        b(-1.555,s*.819,3.198,3.767,.139,.091,d,.017)
        b(-2.895,s*.432,3.279,.744,.497,.166,p,.037)
        if m.mid:
            ribbon(m,(-3.205,s*1.16,2.873),(-1.028,s*1.16,2.975),.228)
            for j in range(4):b(-3.013+j*.929,.707*s,3.176,.079,.693,.064,d,.017)
    plinth(m,x,0,3.202,.711,.296)
    if tall:
        arbor(m,x,3.439,7.471,.258)
        g.use('Crown',(x,0,7.348),'Z')
        trellis(m,x,0,7.448,7.517,.107,.088,20)
        for j in range(15):
            y=(j-7)*1.024
            m.rod((x,y,6.713),(x,y,8.184),.033,d,10)
            for t in (-1,1):
                z=7.448+t*.735
                m.rod((x-1.083,y,z),(x+1.116,y,z),.023,p,10)
                for k in range(-2,3):
                    u=x+.48*k
                    m.rod((u,y-.281,z),(u,y+.281,z),.012,m.i,8)
        for s in g.sides:
            stripe(m,[(x,0,7.477),(x,0,8.741),(x,s*4.998,7.457)],.016,d)
    else:
        z=4.142 if early else 4.278
        arbor(m,x,3.439,z,.377)
        g.use('Crown',(x,0,z),'Z')
        arbor(m,x,z-.056,z+2.169,.279)
        for j in range(2):
            h=z+.403+j*(1.874 if early else 1.777)
            b(x,0,h,.602,.863,.539,d,.064)
            sail(m,x+.367,h,3.128 if early else 3.579,.931 if early else 1.138,.857,'swept')
            for s in g.sides:
                m.rod((x-.151,0,h-.252),(x+.978,s*2.383,h+.489),.037,d,9)
                ribbon(m,(x-.228,s*.242,h+.104),(x+.128,s*1.338,h+.218),.28)
            m.rod((x+.092,0,h),(x+1.461,0,h+.314),.048,d)
            m.rod((x+1.433,0,h+.314),(x+1.679,0,h+.362),.116,p,16)

def grounds(m):
    import site_bodies
    g=m.g
    # The local room shells stay intact. The old generic top is omitted.
    g.aerial=lambda z:None
    site_bodies.hut(g)
    g.parts.pop('Legacy',None)
    g.use()
    if g.key=='p14':
        plinth(m,0,0,2.804,1.498,.587)
        arbor(m,0,3.337,5.394,.767)
        g.use('Crown',(0,0,5.334),'Z')
        arbor(m,0,5.293,16.487,.446)
        sail(m,.579,10.133,14.556,5.082,4.613,'wide')
        for s in g.sides:
            stripe(m,[(0,0,5.349),(3.458,s*11.104,8.924),(.234,0,10.233)],.078,m.d)
            stripe(m,[(.15,0,16.37),(2.076,s*8.717,13.756)],.022,m.i)
            stripe(m,[(0,0,5.341),(7.016,s*.456,6.225),(8.483,0,6.936)],.104,m.p)
        m.box(8.391,0,7.017,.518,1.411,.776,m.d,.063)
    else:
        plinth(m,0,0,2.801,1.091,.393)
        arbor(m,0,3.179,6.321,.472)
        g.use('Crown',(0,0,6.189),'Z')
        sail(m,-.441,7.87,1.873,4.203,1.519,'tall')
        for s in g.sides:
            stripe(m,[(.758,.176*s,4.049),(-1.383,.479*s,6.864),(-.071,.477*s,10.016)],.062,m.d)
            stripe(m,[(-.372,s*1.733,7.185),(2.231,0,7.621),(.163,.866*s,9.943)],.031,m.p)
        m.box(2.222,0,7.633,.772,.486,.914,m.d,.058)


def amphibian(m):
    from portrait_bodies import profile,hand
    from line_bodies import lights
    g=m.g
    b,p,d,r=m.box,m.p,m.d,m.rod
    short=g.key=='strela1_9p31'
    dummy=g.key=='dummy_osa'
    if short:
        rear,front,w,rd,y,wheelw,axles=-2.834,2.928,1.158,.514,.924,.353,(-1.571,1.517)
        sill,cap,arch=1.337,1.943,1.147
    else:
        rear,front,w,rd,y,wheelw,axles=-4.298,4.385,1.383,.623,1.112,.439,(-2.847,-.223,2.511)
        sill,cap,arch=1.586,2.283,1.394
    inner=y-wheelw*.616
    def section(x,a,top,bottom):
        return [(x,u,h) for u,h in [(-a*.817,bottom),(a*.817,bottom),(a,bottom+.112),
                 (a,top-.088),(a-.115,top),(.115-a,top),(-a,top-.088),(-a,bottom+.112)]]
    m.sweep([section(*q) for q in [(rear,.914*inner,sill,.898 if short else 1.019),
        (rear+.753,inner,sill,.484),(.313,inner,sill,.397),(front-1.026,inner,sill,.467),
        (front,.869*inner,sill,sill-.273)]],d)
    def edge(x,u,z,a,v):
        return [(x,j,k) for j,k in [(-u,z),(u,z),(a,v-.097),(a-.096,v),(.096-a,v),(-a,v-.097)]]
    m.sweep([edge(*q) for q in [(rear,w-.079,arch-.023,w-.051,sill+.044),
        (rear+.316,w-.017,arch-.035,w,sill+.057),(front-.755,w-.017,arch-.028,w,sill+.041),
        (front,w-.198,sill-.185,w-.123,sill+.022)]],p)
    for j,x in enumerate(axles):
        r((x,-y,rd),(x,y,rd),.095,m.i,20)
        for s in g.sides:
            g.wheel(x,s*y,rd,rd,wheelw,s,False,j)
            if short:
                lip=[(x+(rd+.1)*sin(t*pi/24),rd+(rd+.1)*cos(t*pi/24)) for t in range(-12,13)]
            else:
                lip=[(x-.883,.48),(x-.684,1.022),(x-.441,arch-.012),(x+.425,arch-.012),(x+.77,.837),(x+.837,.486)]
            stripe(m,[(a,s*(w+.001),v) for a,v in lip],.021,d)
            if short:
                # Orient the two quarter sweeps using their local chord.
                for first in (-12,0):
                    m.sweep([[(x+(rd+e)*sin(t*pi/24),s*o,rd+(rd+e)*cos(t*pi/24))
                            for e,o in [(.1,inner),(.1,w),(.156,w),(.156,inner)]]
                            for t in range(first,first+13)],d)
            else:
                profile(m,lip+[(a,v+.058) for a,v in lip[::-1]],s*inner,s*w,d)
            if m.mid:b(x-rd-.214,y*s,.509,.046,wheelw,.497,m.r,rot=.13)
    for s in g.sides:
        gap=rd+(.167 if short else .247)
        for j,(a,c) in enumerate(zip([rear+.019]+[x+gap for x in axles],[x-gap for x in axles]+[front-.036])):
            aa=a+.192 if j else a+.314
            cc=c-.192 if j!=len(axles) else c-.784
            lo=.525 if short else .614
            v=[(a,arch+.026),(c,arch+.026),(c,arch-.163),(cc,lo+.088),(cc-.089,lo),(aa+.032,lo),(a,arch-.388)]
            if j==len(axles):
                v=[(a,arch+.026),(c,arch+.026),(c-.358,arch-.327),(a+.373,lo+.106),(a+.074,lo+.197)]
            if j==0:v=[(a,arch+.032),(c,arch+.032),(c-.084,lo+.042),(a+.459,lo+.115),(a,arch-.245)]
            profile(m,v,s*inner,s*(w-.027),p)
            if not short:
                for k in (0,1):
                    z=arch-.132-.284*k
                    b((a+c)*.5,s*(w-.007),z,c-a-.116-.226*k,.065,.043,d,.012)
                if 0<j<len(axles):hand(m,(a+c)/2,s*w,lo+.146,.267,s,.081)
        stripe(m,[(rear+.022,s*(w-.038),sill-.093),(rear+.278,s*w,sill-.095),
                  (front-.835,s*w,sill-.105),(front-.036,s*(w-.11),sill-.102)],.022,d)
    deck=sill+.044
    nose=front-(1.016 if short else .379)
    sweep=.495 if short else .587
    nextx=nose-sweep
    x0=-.644 if short else front-2.058
    m.sweep([edge(*q) for q in [(rear+.069,w-.108,deck-.053,w-.237,cap-.315 if short else cap-.239),
        (rear+.66,w-.019,deck-.064,w-.189,cap-.244 if short else cap-.192),
        (x0-.713,w-.02,deck-.059,w-.232,cap-.219 if short else cap-.151),
        (x0,w-.027,deck-.052,w-.176,cap),(nextx,w-.031,deck-.047,w-.152,cap),
        (nose,w-.071,deck-.096,w-.112,deck+.119)]],p)
    for s in g.sides:
        def glass(k,col,shift):
            pts=m.rolled([(.053+k,deck+.143+k),(w-.152-k,deck+.143+k),(w-.291-k,cap-.067-k),(.059+k,cap-.067-k)],.056)
            m.sweep([[(nose-sweep*(h-deck-.119)/(cap-deck-.119)+a,s*u,h) for u,h in pts]
                     for a in (shift,shift+.024)],col)
        glass(0,m.r,.018)
        glass(.048,g.glass,.042)
        if not short:
            for k,col,off in [(0,m.r,.011),(.041,g.glass,.037)]:
                path=m.rolled([(nextx-.754+k,deck+.073+k),(nose-.13-k*1.91,deck+.073+k),
                               (nextx-.051-k,cap-.068-k),(nextx-.752+k,cap-.071-k)],.055)
                m.sweep([[(u,(w-.037-.22*(h-deck)+a)*s,h) for u,h in path] for a in (off,off+.022)],col)
            b(x0+.412,s*.631,cap+.028,.827,1.084,.066,p,.027)
            for j in range(5):
                x=rear+.614+j*1.215
                m.pad((x,(w-.052)*s,deck+.188),1.137,.326,.022,d,(0,s,0))
                m.pad((x,(w-.038)*s,deck+.188),1.089,.281,.018,p,(0,s,0))
                if m.mid:
                    for t in (-1,1):b(x+t*.389,s*(w-.009),deck+.265,.071,.039,.116,d,.013)
            vents(m,-3.213,s*.598,cap-.172,1.346,.916,16)
            b(-3.374,s*.839,cap-.116,1.109,.528,.079,d,.021)
            rail(m,-3.962,-1.94,w-.19,cap-.243,.181,s)
            b(rear+.051,.623*s,deck+.111,.088,1.087,.444,d,.045)
            b(rear-.004,.623*s,deck+.111,.054,1.003,.362,p,.033)
            if dummy:quilt(m,-3.119,s*.726,cap+.058,1.332,.745,.426)
        else:
            vents(m,-2.077,s*.489,cap-.236,1.122,.642,12)
            b(nextx-.346,s*.494,cap+.053,.626,.712,.103,p,.036,.95)
            b(nextx+.134,s*.47,cap+.112,.286,.717,.1,d,.026,.842,rot=.116)
            rail(m,-2.437,-.861,w-.132,cap-.294,.174,s)
            m.pad((-1.147,(w-.12)*s,deck+.138),.655,.244,.032,d,(0,s,0))
            for k in range(4):
                b(-2.157+k*.423,s*(w-.015),sill-.035,.081,.078,.141,d,.007)
        if m.mid:
            r((nose-.021,s*.186,deck+.159),(nextx+.171,s*.546,cap-.153),.013,m.r)
            r((nextx+.163,s*.272,cap-.157),(nextx+.163,s*.747,cap-.157),.016,m.r)
            m.pipe([(nose-.086,s*(w-.122),sill),(nose-.082,s*(w+.112),sill+.217),
                    (nose-.209,s*(w+.137),sill+.414)],.018,d)
            m.pad((nose-.204,s*(w+.137),sill+.454),.137,.234,.034,d,(1,0,0))
            stripe(m,[(front-.62,s*(w-.357),sill),(front-.607,s*(w-.321),sill+.29),
                      (front-.321,s*(w-.321),sill+.293),(front-.238,s*(w-.334),sill)],.022,d)
        lights(m,front-.282,w-.462,sill+.118,s,True)
        for j in range(3):
            g.disc(front-.161,s*(.308+j*.221),sill+.037,.024,.036,d,8)
    b(front-.12,0,sill-.124,.269,w*1.638,.104,d,.021)
    b(front-.137,0,sill-.294,.079,w*1.668,.369,p,.038,.959,rot=-.352)
    for j in range(5):b(front-.092,(j-2)*.374,sill-.284,.048,.038,.372,d,.007,rot=-.352)
    return cap if short else cap-.112


def parade(m,z):
    g=m.g
    b,r,p,d=m.box,m.rod,m.p,m.d
    small=g.key=='strela1_9p31'
    dummy=g.key=='dummy_osa'
    x=-.264 if small else -.617
    plinth(m,x,0,z-.023,.756 if small else 1.064,.224)
    if small:
        enamel.strela_finish(m,True)
        enamel.shared_top(m,x,z+.138)
        return
    g.use('Rack',(x,0,z+.082),'Z')
    b(x,0,z+.514,1.736,1.828,.671,d,.156,.85)
    b(x+.164,0,z+.979,1.49,1.317,.779,p,.087,.887)
    b(x+.697,0,z+1.209,.933,1.216,1.073,p,.128,.816)
    for s in g.sides:
        if dummy:
            quilt(m,x-.245,s*1.05,z+.881,3.049,.946,.868)
        else:
            b(x-.253,s*1.069,z+.914,3.366,1.021,.442,p,.024,rot=-.19)
            for j in range(3):
                y=s*(.731+j*.341)
                b(x+1.416,y,z+1.231,.081,.325,.374,d,.017,rot=-.19)
                b(x+1.46,y,z+1.237,.035,.269,.309,p,.014,rot=-.19)
                b(x-.292,y,z+1.143,3.296,.042,.049,d,.009,rot=-.19)
                b(x-1.911,y,z+.589,.049,.303,.369,d,.01,rot=-.19)
            for t in (-1.709,-1.221,-.133,.972,1.103):
                b(x+t*.982,1.069*s,z+.964+t*.189,.061,1.075,.501,d,.007,rot=-.19)
            b(x-.119,s*1.611,z+.938,2.612,.046,.081,p,.011,rot=-.19)
            stripe(m,[(x-.664,s*.612,z+.617),(x-1.696,s*.822,z+.279),(x-.221,s*1.323,z+.639)],.051,d)
        m.rod((x+.632,.48*s,z+1.103),(x+1.306,s*.543,z+1.108),.276,d,20)
        ribbon(m,(x-.798,s*.611,z+1.026),(x-.338,s*.842,z+.708),.457)
        b(x+1.184,s*.482,z+1.521,.378,.234,.318,d,.06)
        m.pad((x+1.365,s*.486,z+1.524),.165,.21,.043,p,(1,0,0))
    # A shallow polygonal fairing, a single closed decorative shell.
    def mask(a,f):
        return [(a+x,u*f,z+1.089+v*f) for u,v in [(-.497,-.47),(.497,-.47),(.567,-.352),(.567,.389),
                    (.389,.568),(-.389,.568),(-.567,.389),(-.567,-.352)]]
    m.sweep([mask(1.131,.929),mask(1.431,1),mask(1.571,.979),mask(1.66,.858)],p)
    b(x+.031,0,z+1.511,.618,.539,.862,d,.091,.706)
    g.use('Crown',(x,0,z+1.776),'Z')
    if dummy:quilt(m,x,0,z+1.996,1.472,.608,.632,pi/2)
    else:
        b(x,0,z+1.831,.431,.528,.279,p,.039)
        sail(m,x+.06,z+2.094,1.153,.476,.38,'crest')
        for s in g.sides:
            stripe(m,[(x+.214,s*1.021,z+1.974),(x-.167,0,z+2.01),(x+.318,s*.461,z+2.33)],.025,d)


def skyline(m):
    from line_bodies import lights
    g=m.g
    b,d,p=m.box,m.d,m.p
    # Rounded cab shoulders, split lights, door beads, and a taller grille.
    for s in g.sides:
        b(2.441,s*1.362,1.91,1.52,.084,1.028,d,.038)
        b(2.449,s*1.409,1.91,1.457,.043,.954,p,.019)
        m.window(2.497,s*1.431,2.205,1.012,.441,s)
        b(2.846,s*1.489,2.205,.048,.047,.454,d,.011)
        b(1.934,s*1.459,1.926,.243,.038,.049,m.i,.009)
        b(2.49,s*1.508,1.261,1.339,.253,.072,d,.022)
        for j in range(4):
            m.rod((1.824+j*.384,s*1.509,1.234),(1.824+j*.384,s*1.374,1.437),.019,d)
        m.pipe([(3.18,s*1.313,2.44),(3.24,s*1.682,2.572),(3.377,s*1.701,2.203)],.021,d)
        m.pad((3.378,s*1.701,2.24),.178,.295,.03,m.i,(1,0,0))
        m.pipe([(3.528,s*.158,2.122),(3.551,s*.612,2.457),(3.554,s*.898,2.473)],.014,m.r)
        b(3.91,s*1.162,1.83,.956,.587,.101,d,.04)
        for k in range(2):
            seam(m,-2.941+k*2.348,s*1.512,2.097,.921,.869,s,'louvre' if not k else 'locker')
        ladder(m,-1.263,s*1.527,1.074,2.984,s)
        b(-4.033,s*.632,2.211,.142,1.011,1.426,d,.042)
        b(-4.128,s*.642,2.213,.068,.958,1.361,p,.032)
        for j in range(3):b(-4.182,s*.99,1.71+.466*j,.091,.182,.081,d,.024)
    b(2.481,0,2.573,2.127,2.657,.114,p,.056)
    b(3.853,0,1.838,.764,1.865,.175,p,.058,.902)
    b(4.218,0,1.143,.279,3.073,.198,d,.023)
    plinth(m,-.767,0,2.947,1.124,.294)
    g.use('Crown',(-.767,0,3.141),'Z')
    for s in g.sides:
        stripe(m,[(-1.539,s*.627,3.148),(-.726,s*.511,3.913),(-1.092,s*.371,5.576),(-.688,s*.263,6.619)],.107,d)
        stripe(m,[(.019,s*.552,3.151),(-.131,s*.372,4.033),(-.224,s*.314,5.014),(-.688,s*.263,6.619)],.109,p)
        ribbon(m,(-1.194,.591*s,3.208),(-1.09,.361*s,5.56),.231)
        for j in range(5):b(-.619,s*.433,3.596+j*.51,.845,.17,.12,p,.031,rot=.472*(-1)**j)
    sail(m,-.337,5.689,5.411,1.978,1.424,'crest')
    for s in g.sides:
        m.rod((-.761,.242*s,4.183),(.994,4.38*s,5.623),.052,d)
        m.rod((-.666,.231*s,6.451),(.994,4.38*s,5.623),.046,d)
        m.pipe([(-.176,s*.508,5.231),(1.936,s*.239,5.78),(2.332,s*.228,6.389)],.047,d)
    b(2.238,0,6.245,.279,.581,.537,p,.072,rot=.274)

def march(m,z,radar):
    from line_bodies import lights
    g=m.g
    b,d,p=m.box,m.d,m.p
    for s in g.sides:
        b(-3.298,.758*s,1.188,.095,.963,.694,d,.047)
        m.pad((-3.371,s*.761,1.214),.931,.562,.057,p,(-1,0,0))
        for j in range(4):
            x=-2.365+j*1.243
            for t in g.sides:
                b(x+t*.394,s*1.558,1.382,.098,.053,.071,d,.009)
            b(x,s*1.558,1.302,.225,.046,.044,d,.017)
        railings(m,-2.891,1.758,s*1.396,z-.055,.119,7)
        b(2.437,s*.511,z-.062,.327,.617,.202,p,.043,.951,rot=.281)
        b(2.591,s*.511,z-.023,.071,.512,.098,m.i,.022,rot=.281)
        b(2.61,s*.509,z-.016,.059,.487,.059,g.glass,.013,rot=.281)
        b(2.918,s*.716,1.289,.669,.766,.072,d,.018,rot=.32)
        b(2.918,s*.715,1.321,.601,.706,.054,p,.014,rot=.32)
        m.pipe([(2.117,1.326*s,z),(2.279,1.433*s,z+.261),(2.889,1.312*s,z+.129),
                (3.066,1.161*s,1.282)],.021,d)
    if radar:
        plinth(m,-.376,0,z-.017,1.298,.278)
        g.use('Crown',(-.376,0,z+.204),'Z')
        b(-.421,0,z+.647,2.561,2.354,.86,p,.124,.96)
        for s in g.sides:
            for j in range(3):seam(m,-1.241+j*.811,s*1.157,z+.644,.747,.703,s,'locker' if j else 'louvre')
            b(-.937,s*.917,z+1.188,1.179,.584,.338,d,.031)
            railings(m,-1.593,.786,s*1.151,z+.981,.379,4)
            b(-.248,s*.722,z+1.755,.644,.226,1.463,p,.063,.888,rot=-.144)
            stripe(m,[(-1.221,s*.643,z+1.072),(-.287,s*.798,z+2.244),(.284,s*.893,z+1.124)],.072,d)
            ribbon(m,(-.771,s*.852,z+1.154),(.012,s*.861,z+2.439),.261)
        b(-.511,0,z+1.996,.576,.891,1.861,d,.106)
        roundel(m,-.563,0,z+2.712,1.203,1.119,.284,.166)
        # Continuous sculpted lower lip, with asymmetric shoulders.
        def railpoint(u,v,q):
            return (.477+.456*u*u-.069*v+q,1.774*u,z+1.772+.193*u*u+v*(.298+.252*u*u)*(1-.273*u**12))
        for j in range(10):
            m.sweep([[railpoint(u,v,q) for v,q in [(-1,0),(1,0),(1,-.083),(-1,-.083)]]
                for u in ((j-5)/5,(j-4)/5)],p)
        for s in g.sides:
            b(.296,s*.679,z+1.742,.593,.619,.516,d,.116)
            stripe(m,[(.802,s*1.503,z+1.967),(1.477,s*.17,z+1.921),(1.507,0,z+2.197)],.024,d)
        b(1.427,0,z+2.107,.297,.418,.364,p,.059)
        for j in range(6):
            b(-1.735,0,z+.369+j*.096,.059,1.649,.043,d,.007)
        return
    plinth(m,-.352,0,z-.012,1.122,.413)
    g.use('Rack',(-.352,0,z+.27),'Z')
    b(-.226,0,z+.553,2.126,1.743,.353,p,.096,.879)
    for s in g.sides:
        b(-.161,1.029*s,z+.599,1.99,.373,.46,p,.047)
        for j in range(3):seam(m,-.783+j*.607,1.221*s,z+.591,.568,.384,s)
        railings(m,-1.313,.794,1.257*s,z+.657,.332,5)
        stripe(m,[(-1.224,s*1.168,z+.697),(.818,s*1.148,z+1.633),(1.426,s*1.148,z+1.946)],.078,d)
        ribbon(m,(-1.464,s*1.26,z+.897),(.512,s*1.266,z+.946),.228)
    for j in (-1,0,1):
        y=j*.859
        b(-.287,y,z+1.341,4.216,.372,.197,d,.032,rot=-.397)
        # Low gallery saddles bridge the daylight below the slimmer painted castings.
        import enamel as artwork
        _,stand=artwork.tilted(m,-.043,y,z+1.737,.397)
        for t,drop in [(-0.306, 0.144), (0.158, 0.146)]:
            stand(t*6.012,0,-drop-.101,.233,.291,.255,m.d,.027)
            stand(t*6.012,0,-drop-.011,.255,.317,.059,m.p,.017)
        enamel.enamel_prop(m,-.043,y,z+1.737,6.012,.397,'kub')


def woodland(m):
    g=m.g
    b,d,p=m.box,m.d,m.p
    for s in g.sides:
        for j in range(6):
            x=-2.568+.736*j
            m.pad((x,s*1.413,1.293),.704,.261,.021,d,(0,s,0))
            m.pad((x,s*1.436,1.297),.649,.211,.021,p,(0,s,0))
            b(x,s*1.464,1.384,.156,.055,.045,d,.007)
        b(2.361,s*.574,1.496,.368,.759,.228,p,.036,.893,rot=.258)
        b(2.543,s*.577,1.527,.106,.656,.17,d,.027,rot=.258)
        b(2.596,s*.577,1.532,.024,.56,.086,g.glass,.009,rot=.258)
        b(2.963,s*.421,1.286,.463,.742,.037,d,.009,rot=.306)
        stripe(m,[(1.737,1.274*s,1.491),(2.177,1.283*s,1.627),(2.661,s*1.076,1.601),(2.797,1.056*s,1.299)],.022,d)
        m.pipe([(-3.203,.622*s,1.221),(-3.257,.671*s,1.302),(-3.239,.846*s,1.298),(-3.208,.867*s,1.201)],.018,d)
        for t in (-1,1):b(-3.19,s*.924,1.047+t*.209,.065,.132,.082,d,.012)
    plinth(m,-1.059,0,1.544,.816,.172)
    enamel.strela_finish(m,False)
    enamel.shared_top(m,-1.059,1.671)


def orchard(m,z,offset):
    from portrait_bodies import outline,plan
    g=m.g
    b,d,p=m.box,m.d,m.p
    g.use()
    b(1.919,0,1.333,.628,1.389,.268,p,.045,.865,rot=.184)
    b(2.141,0,1.464,.249,.72,.094,d,.021,rot=.184)
    for s in g.sides:
        b(1.265,s*1.153,1.408,.602,.528,.197,p,.048)
        b(1.698,s*1.084,1.329,.237,.521,.152,d,.042)
        for j in range(5):
            x=-2.773+j*.887
            b(x,s*1.441,1.188,.847,.109,.156,d,.013)
            b(x,s*1.473,1.19,.796,.067,.127,p,.008)
    g.use('Upper',(offset,0,z+.083),'Z')
    plan(m,[(1.42,outline(-2.308,.963,1.318,.312,.336)),
            (1.579,outline(-2.522,1.126,1.487,.278,.359)),
            (1.926,outline(-2.472,1.093,1.457,.281,.369)),
            (2.221,outline(-2.071,.593,1.147,.296,.391))],p)
    for s in g.sides:
        # Raised shoulders with a rolled upper edge and recessed rectangular side panels.
        def curve(z0,x0,x1,w0,w1,q):
            return (z0,[(x1-q,w0),(x1,w0+q),(x1,w1-q),(x1-q,w1),(x0+q,w1),(x0,w1-q),(x0,w0+q),(x0+q,w0)])
        m.sweep([[(x,s*y,h) for x,y in path] for h,path in [
            curve(1.896,-1.951,1.206,.311,1.392,.153),curve(2.236,-1.851,1.209,.294,1.412,.173),
            curve(2.418,-1.627,1.063,.343,1.287,.18),curve(2.501,-1.513,.961,.407,1.191,.194)]],p)
        for j in range(3):seam(m,-1.973+j*.706,s*1.461,1.736,.636,.288,s)
        railings(m,-1.538,.329,s*1.33,2.293,.14,4)
        m.rod((.737,.56*s,1.903),(3.303,.079*s,2.763),.058,d,18)
        m.rod((.628,.51*s,2.103),(3.284,.079*s,2.937),.055,m.i,18)
        lid(m,-.799,.842*s,2.517,.612,.479)
        stripe(m,[(.297,.416*s,2.267),(.676,.342*s,2.563),(1.223,s*.239,2.29)],.038,d)
    b(.597,0,2.137,.937,.752,.649,d,.076,.743,rot=-.24)
    b(-1.803,0,2.481,.463,.436,1.066,d,.079)
    for s in g.sides:
        m.rod((-1.726,.367*s,2.128),(-1.982,.218*s,2.938),.053,d)
    g.use('Crown',(-1.861,0,2.739),'Z')
    roundel(m,-1.849,0,2.997,.707,.737,.179,.072)


def effigy(m):
    """Solid decorative stand-ins. Retain only the existing display loop."""
    from exhibit_props import quilt,wagon
    g=m.g
    b,r,p,d,i=m.box,m.rod,m.p,m.d,m.i
    def stage(long):
        g.disc(0,0,.113,.934,.209,d,40)
        plinth(m,0,0,.174,.781,.473)
        for s in g.sides:
            for t in g.sides:
                x,y=(1.43 if long else 1.68)*s,1.269*t
                m.sweep([[(u+x*f,v+y*f,w) for u,v,w in
                         [(-.229,-.158,.167),(.198,-.158,.167),(.198,.158,.387),(-.229,.158,.387)]]
                         for f in (.152,.944)],p)
                g.disc(x*.929,y*.929,.123,.235,.238,d,24)
                g.disc(x*.929,y*.929,.373,.128,.291,p,18)
                b(x*.867,y*.867,.329,.482,.443,.226,d,.054)
        g.use('Rack',(0,0,.532),'Z')
        b(-.059,0,.818,1.708,1.586,.535,p,.129,.868)
        for s in g.sides:
            seam(m,-.153,.779*s,.796,1.071,.387,s)
            b(-.755,.764*s,1.007,.384,.323,.341,d,.023)
            b(.649,.769*s,.967,.311,.41,.368,p,.041)
            ribbon(m,(-.623,s*.894,.926),(.392,s*.939,.874),.326)
        b(-.246,0,1.233,.874,1.096,.573,d,.096,.787)
    if g.key=='s75_launcher':
        stage(True)
        b(-.219,0,1.443,5.866,.524,.327,d,.047,rot=-.213)
        for s in g.sides:
            b(-.341,s*.272,1.399,5.231,.091,.317,p,.015,rot=-.213)
            for j in range(6):
                b(-2.383+j*.815,.327*s,.97+.176*j,.064,.057,.307,i,.011,rot=-.213)
            stripe(m,[(-1.687,.328*s,1.067),(-.22,.533*s,.911),(1.068,.259*s,1.671)],.087,p)
        # Low gallery saddles bridge the daylight below the slimmer painted castings.
        import enamel as artwork
        _,stand=artwork.tilted(m,.012,0,1.979,.213)
        for t,drop in [(-0.287, 0.181), (0.181, 0.258)]:
            stand(t*8.461,0,-drop-.101,.233,.291,.255,m.d,.027)
            stand(t*8.461,0,-drop-.011,.255,.317,.059,m.p,.017)
        enamel.enamel_prop(m,.012,0,1.979,8.461,.213,'s75')
        quilt(m,-.251,.666,1.191,.891,.362,.245)
    elif g.key=='s125_launcher':
        stage(False)
        b(-.219,0,1.296,1.192,2.615,.413,d,.073)
        for s in g.sides:
            b(-.427,s*1.025,1.407,1.293,1.417,.454,p,.079,rot=-.364)
            ribbon(m,(-.721,s*.843,1.172),(-.546,s*1.571,1.392),.424)
            for u in (.592,1.416):
                b(-.176,s*u,1.594,3.933,.293,.183,d,.032,rot=-.362)
                b(-.157,s*u,1.629,3.967,.315,.073,p,.022,rot=-.362)
                # Low gallery saddles bridge the daylight below the slimmer painted castings.
                import enamel as artwork
                _,stand=artwork.tilted(m,.031,s*u,2.032,.362)
                for t,drop in [(-0.291, 0.131), (0.146, 0.198)]:
                    stand(t*5.836,0,-drop-.101,.233,.291,.255,m.d,.027)
                    stand(t*5.836,0,-drop-.011,.255,.317,.059,m.p,.017)
                enamel.enamel_prop(m,.031,s*u,2.032,5.836,.362,'s125')
    else:
        compact=g.key=='zu23'
        if compact:
            wagon(m,[0],1.025,.462)
            b(-.231,0,.693,2.14,1.479,.218,d,.081)
            b(-.398,0,.798,1.673,1.603,.116,p,.079)
            g.disc(-.042,0,.873,.779,.183,d,44)
            g.use('Upper',(-.07,0,.923),'Z')
            b(-.119,0,1.051,.959,1.083,.394,p,.108,.793)
            for s in g.sides:
                b(-.612,s*.697,1.014,.499,.653,.096,d,.033)
                b(-.816,s*.695,1.261,.093,.49,.452,m.g.fabric,.038,.88,rot=-.16)
                b(-.579,s*.684,1.083,.444,.449,.134,m.g.fabric,.047)
                b(.253,s*.486,1.313,.697,.371,.417,d,.061)
                b(.267,s*.485,1.492,.726,.399,.072,p,.021)
                m.rod((-.349,s*.516,.908),(-.058,s*.242,1.478),.084,d)
                b(-.003,s*.184,1.459,1.375,.239,.247,p,.046,rot=-.226)
                r((.391,.157*s,1.531),(2.811,.157*s,2.104),.061,i,18,.034)
                stripe(m,[(-.531,s*.477,1.214),(-.633,s*.389,1.506),(-.273,s*.293,1.703)],.023,p)
            b(-.208,0,1.437,.821,.661,.431,d,.064,.746,rot=-.194)
            quilt(m,-.292,0,1.646,.651,.639,.236)
        else:
            wagon(m,[-1.317,1.013],.912,.456)
            b(-.152,0,.722,3.584,1.371,.227,d,.053)
            plinth(m,-.212,0,.761,.746,.296)
            for s in g.sides:
                b(-.197,.79*s,.794,1.962,.264,.146,p,.036)
                b(-.747,.764*s,.939,.556,.32,.222,d,.037)
            g.use('Upper',(-.212,0,.927),'Z')
            b(-.377,0,1.246,1.442,1.353,.547,p,.086,.767)
            for s in g.sides:
                b(-1.018,.534*s,1.197,.911,.563,.164,d,.027)
                b(-1.205,s*.534,1.341,.499,.414,.141,m.g.fabric,.055)
                b(-1.446,s*.536,1.587,.082,.44,.49,m.g.fabric,.035,rot=-.13)
                b(-.311,.411*s,1.522,.934,.283,.776,d,.057,.621)
                b(.234,s*.697,1.697,.139,.897,1.371,p,.059,.769,rot=-.26)
                b(.114,s*.697,2.114,.19,.838,.049,d,.018,rot=-.26)
                stripe(m,[(.174,.977*s,1.574),(-.262,.892*s,1.165),(-.991,.69*s,1.166)],.042,i)
                ribbon(m,(-1.089,s*.617,1.223),(-.518,s*.493,1.616),.331)
            b(-.422,0,1.735,1.737,.643,.523,d,.062,.823,rot=-.158)
            r((-.287,0,1.797),(5.431,0,2.729),.127,i,24,.069)
            quilt(m,-.849,0,1.937,.817,.694,.334)


def pose(g):
    """Initial gallery composition for independently moving artwork.
    Rotate around the scene pivot, preserving UV, winding and the original loop.
    """
    a={'p40':-1.428,'p18':1.15,'prv11':1.036,'s125_radar':-.61,'kub_radar':.526}.get(g.key,0)
    mirror=g.key=='s75_radar'
    if not (a or mirror):return
    points,faces,_,(x,y,_),_,_=g.parts['Crown']
    if mirror:
        points[:]=[(u,2*y-v,z) for u,v,z in points]
        faces[:]=[tuple(reversed(face)) for face in faces]
    elif a:
        c,s=cos(a),sin(a)
        points[:]=[(x+c*(u-x)-s*(v-y),y+s*(u-x)+c*(v-y),z) for u,v,z in points]
