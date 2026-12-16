"""Art-only roof treatments. All surfaces are closed scenery shells in game space."""
from math import sin,cos,pi,tau
from portrait_bodies import plan,outline,hand,line

def quilt(m,x,y,z,l,w,h,angle=0):
    # Pinch the bundle in two places beneath the straps. Compress the underside.
    n=(24,16,8)[m.g.lod]
    def ring(t,extra=0):
        squeeze=1-.163*(abs(abs(t)-.56)<.059)-.19*abs(t)**8
        def point(a):
            u=l*.5*t
            wave=1+.042*sin(7*a+2*t)+.026*sin(4*a-1.9*t)
            v=w*.5*cos(a)*(wave*squeeze+extra)
            p=h*.5*max(-.79,sin(a))*(wave*squeeze+extra)
            return (x+u*cos(angle)-v*sin(angle),y+u*sin(angle)+v*cos(angle),z+p+.014*sin(6*t))
        return [point(tau*j/n) for j in range(n)]
    m.sweep([ring(t) for t in (-1,-.89,-.64,-.585,-.535,-.477,0,.477,.535,.585,.64,.89,1)],m.g.fabric)
    if m.mid:
        for s in (-1,1):
            m.sweep([ring(t*s,.071) for t in (.535,.586)],m.d)
            m.box(x+.28*l*s*cos(angle),y+.28*l*s*sin(angle),z+h*.437,.096,.073,.033,m.i,.008)

def hoop(m,x,y,z,rx,ry,a,b,h):
    if not m.mid:return
    n=17 if m.fine else 9
    def at(j,t):
        q=a+(b-a)*j/n
        return (x+rx*cos(q),y+ry*sin(q),z+t+.023*sin(2*q))
    for t in (0,h):
        m.pipe([at(j,t) for j in range(n+1)],.014,m.d)
    for j in (0,n//3,2*n//3,n):
        u,v,w=at(j,0)
        m.pipe([(x+.79*(u-x),y+.79*(v-y),w-.048),(u,v,w),at(j,h)],.016,m.p)

def rimlight(m,x,y,z,r):
    if not m.mid:return
    for k in range(12):
        a=k*tau/12
        m.g.disc(x+r*cos(a),y+r*sin(a),z,.017,.026,m.d,6)

def seam(m,path):
    if m.fine:m.pipe(path,.011,m.d)

def lid(m,x,y,z,l,w):
    m.box(x,y,z,l,w,.058,m.d,.031,.91)
    m.box(x,y,z+.042,l*.967,w*.944,.036,m.p,.018,.952)
    if m.mid:
        for j in (-1,1):
            line(m,(x-l*.32*j-.046,y+w*.431,z+.059),(x-l*.32*j+.046,y+w*.431,z+.059),.018,m.i)
        hand(m,x,y-w*.246,z+.059,min(l*.43,.21),1,.038)

def round_shape(m,x,series):
    # Smooth the transverse silhouette using neighbouring contour slopes.
    shape={'m60a3':(.098,.076,.135),'leopard1':(.127,.067,.107),
           't55':(.068,.018,.027),'t55_rebels':(.068,.018,.027),
           't72':(.144,.048,.093),'t64':(.128,.029,.08)}[m.g.key]
    tail,kink,fullness=shape
    steps=(4,2,1)[m.g.lod]
    n=(64,36,18)[m.g.lod]
    loops=[]
    for k in range(len(series)-1):
        q,a,b,c=series[max(0,k-1)],series[k],series[k+1],series[min(len(series)-1,k+2)]
        for j in range(steps+int(k==len(series)-2)):
            t=j/steps
            z,rear,fore,w,d=[A+(B-A)*t*t*(3-2*t)+.41*t*(1-t)*((1-t)*(B-Q)-t*(C-A)) for Q,A,B,C in zip(q,a,b,c)]
            z=a[0]+(b[0]-a[0])*t
            f=(z-series[0][0])/(series[-1][0]-series[0][0])
            row=[]
            for i in range(n):
                theta=tau*i/n
                u,v=cos(theta),sin(theta)
                dx=u*(fore if u>0 else rear*(1+tail*(1-f)))
                dy=w*v*(1-.096*u+fullness*u*u)
                row.append((x+d+dx,dy,z+f*(1-f)*kink*(2*u-1.4*v*v)))
            loops.append(row)
    m.sweep(loops,m.p)

def add(m):
    g=m.g
    b,r,p,d,i=m.box,m.rod,m.p,m.d,m.i
    s=g.key
    if s=='m1':
        # Taper the upper edge and break up the unbroken rear slab.
        plan(m,[(2.184,outline(-2.182,.831,1.258,.211,.27)),
                (2.274,outline(-2.093,.631,1.178,.206,.182))],p)
        lid(m,-1.596,.072,2.282,.621,1.429)
        quilt(m,-2.231,-.329,2.266,1.389,.466,.262,pi/2)
        for v in (-1,1):
            b(-1.48,v*1.441,2.206,1.291,.249,.109,d,.047,.874)
            for a in (-1.974,-1.569,-1.078):
                b(a,v*1.557,2.049,.041,.053,.316,p,.006)
            seam(m,[(-2.115,v*1.325,2.176),(-.714,v*1.4,2.192),(.52,v*1.371,2.191),(1.524,v*.253,2.203)])
        hoop(m,-.557,-.618,2.375,.46,.459,2.34,5.662,.119)
        rimlight(m,-.566,-.621,2.423,.316)
        b(.285,-.581,2.449,.316,.534,.107,d,.019,.858)
    elif s=='m60a3':
        quilt(m,-1.89,.121,2.378,1.456,.51,.338,pi/2)
        quilt(m,-1.313,1.169,2.242,.79,.467,.322,-.261)
        hoop(m,-.606,-.481,2.734,.482,.491,2.12,5.741,.13)
        rimlight(m,-.649,-.481,2.966,.257)
        b(-.903,-.463,2.971,.254,.267,.112,d,.026,.837)
        for v in (-1,1):
            hoop(m,-.19,0,1.941,1.679,1.408,1.02*v,2.235*v,.157)
            b(-1.38,v*.925,2.233,.461,.261,.159,p,.034,.881,rot=-.132)
    elif s=='leopard1':
        quilt(m,-1.844,.094,2.211,1.646,.469,.333,pi/2)
        hoop(m,-.106,0,1.884,1.75,1.455,1.703,4.411,.259)
        rimlight(m,-.398,-.478,2.463,.281)
        lid(m,-1.061,-.244,2.298,.451,.756)
        for v in (-1,1):
            b(-1.217,1.162*v,2.109,.497,.265,.265,d,.051,.868)
            hand(m,-1.21,v*1.172,2.234,.211,v,.043)
        b(1.482,.169,2.646,.379,.532,.051,p,.014,.921)
    elif s=='leopard2':
        # Two levels at the back, clear stepped corners and a broken roof line.
        lid(m,-1.636,.384,2.474,1.17,1.106)
        lid(m,-1.643,-.735,2.466,1.136,.796)
        quilt(m,-2.624,-.444,2.479,1.352,.423,.301,pi/2)
        for v in (-1,1):
            for x in (-2.578,-1.841,-1.104):
                hand(m,x,1.58*v,2.451,.234,v,.059)
            b(-2.887,1.271*v,2.132,.376,.479,.591,p,.048,.963)
            b(-3.085,1.268*v,2.143,.03,.378,.474,d,.008)
            b(-3.107,1.268*v,2.143,.027,.31,.412,p,.006)
            for a in (.398,1.21):
                seam(m,[(a,v*1.617,1.882),(a,v*1.617,2.396),(a,v*1.48,2.465)])
        rimlight(m,-.385,-.642,2.594,.284)
        hoop(m,-.375,-.668,2.556,.429,.448,2.545,5.652,.129)
        b(.788,-.557,2.516,.482,.581,.149,d,.055,.891)
    elif s.startswith('t55'):
        alt=s.endswith('rebels')
        hoop(m,.299,0,1.735,1.449,1.44,2.335,3.945,.15)
        if alt:
            quilt(m,-.957,.032,2.132,1.173,.346,.225,pi/2)
            quilt(m,-.467,-1.141,2.113,.722,.366,.272,-.51)
        else:
            b(-.624,.876,1.995,.572,.221,.343,p,.041,.828,rot=-.157)
            b(-.644,.885,2.17,.614,.252,.052,d,.013,rot=-.157)
            r((-.948,-.831,1.917),(-.948,-.213,1.917),.12,g.fabric,24)
        lid(m,-.144,-.268,2.304,.367,.252)
        rimlight(m,.197,-.478,2.46,.302)
    elif s=='t72':
        quilt(m,-1.382,-.086,2.064,1.841,.41,.256,pi/2)
        for v in (-1,1):
            hoop(m,.163,0,1.763,1.701,1.532,.63*v,1.947*v,.141)
            for k in range(4):
                a=.492+.229*k
                x,y=.137+1.382*cos(a),1.457*v*sin(a)
                b(x,y,1.914,.343,.238,.291,d,.049,.829,rot=.447)
                b(x+.047,y,2.055,.283,.231,.041,p,.015,rot=.447)
        rimlight(m,.156,-.493,2.303,.328)
        lid(m,-.76,.072,2.117,.415,.667)
    elif s=='t64':
        quilt(m,-1.104,.035,2.102,1.613,.398,.237,pi/2)
        for v in (-1,1):
            hoop(m,.302,0,1.763,1.536,1.389,1.575*v,2.559*v,.12)
            for k in range(3):
                x=.356+.318*k
                b(x,(1.26-.126*k)*v,1.905,.318,.195,.373,d,.023,.889,rot=.115)
                b(x+.012,(1.29-.126*k)*v,1.949,.277,.181,.263,p,.023,.872,rot=.115)
        rimlight(m,.062,-.471,2.258,.277)
        b(.02,-.552,2.281,.371,.367,.132,d,.039,.819)
    else:
        b(-1.056,0,2.428,.512,1.339,.088,d,.013,.967)
        for v in (-1,1):
            lid(m,-.996,v*.413,2.488,.435,.55)
            b(-.904,.844*v,2.101,.697,.094,.428,p,.027)
            seam(m,[(-1.181,.894*v,1.954),(-1.181,.894*v,2.273),(-.628,.894*v,2.273)])
            hand(m,-.954,v*.743,2.323,.171,v,.064)
        hoop(m,-.061,-.348,2.521,.311,.325,2.273,5.811,.109)
        b(.041,-.366,2.542,.303,.287,.111,p,.028,.756)
