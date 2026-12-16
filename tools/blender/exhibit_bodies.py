"""Scenic exterior art. No controls, internal or simulated equipment."""
from math import sin,cos,tau,pi
from field_service import Skin
import pavilion
from portrait_bodies import plan,profile,outline,line,hand
from study_bodies import runners
from line_bodies import lights,trim,vents,cap,rail,rolled_edge
from crest import quilt,lid,hoop

# Individual side profiles in the existing scene space, positive X faces forward.
UNDER={
 'kub_launcher':((-2.14,-1.29,-.45,.353,1.221,2.091),1.288,.482,.346,(-2.901,.664,.288),(2.828,.679,.282),1),
 'kub_radar':((-2.144,-1.291,-.449,.351,1.22,2.092),1.29,.485,.346,(-2.905,.661,.281),(2.834,.671,.28),1),
 'strela10':((-2.099,-1.26,-.409,.398,1.216,2.057),1.193,.423,.328,(-2.8,.654,.276),(2.764,.656,.273),1),
 'p40':((-2.812,-1.862,-.903,.033,.963,1.918,2.874),1.321,.481,.361,(-3.614,.682,.309),(3.677,.71,.302),1),
 'zsu_23_4':((-2.102,-1.328,-.515,.296,1.092,1.98),1.239,.47,.339,(-2.803,.682,.275),(2.684,.679,.282),1),
 'm109':((-2.267,-1.53,-.778,-.035,.719,1.48,2.222),1.314,.461,.303,(-2.893,.609,.244),(2.833,.629,.266),0),
 'm110':((-2.279,-1.177,-.046,1.068,2.17),1.249,.513,.406,(-3.09,.694,.301),(2.997,.682,.29),0),
 'mlrs':((-2.359,-1.52,-.514,.601,1.502,2.379),1.215,.477,.344,(-3.051,.701,.289),(3.115,.688,.297),2),
 '2s1':((-2.483,-1.651,-.809,.009,.848,1.682,2.49),1.174,.416,.324,(-3.161,.689,.263),(3.139,.681,.257),1),
 '2s3':((-2.338,-1.416,-.421,.612,1.528,2.322),1.331,.48,.369,(-3.106,.701,.278),(3.022,.696,.266),1)}
ROAD={'osa_9a33','dummy_osa','strela1_9p31'}
VEHICLES=set(UNDER)|ROAD

def base(m,back,shoulder,toe,peak,width,low=.399,chin=1.011,raise_back=0):
    g=m.g
    xs,y,w,rd,rear,front,style=UNDER[g.key]
    runners(m,xs,y,w,rd,[rear,front],style,follow=True)
    inner=y-w*.61
    chin=max(1.011,chin)
    profile(m,[(back,1.09),(back+.394,low),(xs[-1]+.174,low),(toe,chin),(shoulder,1.177)],-inner,inner,m.d)
    # The lower folds of the leading section are pulled in ahead of the wheels.
    def rib(x,t,h,r,bot):
        return [(x,k,z) for k,z in [(-t,bot),(t,bot),(t,h-.097),(r,h),(-r,h),(-t,h-.097)]]
    m.sweep([rib(*v) for v in [(back,width-.088,peak+raise_back-.069,width-.198,1.101),
        (back+.382,width,peak+raise_back,width-.097,1.094),(-.311,width,peak,width-.083,1.091),
        (shoulder,width,peak,width-.099,1.089),(toe,inner,chin+.103,inner-.031,chin-.052)]],m.p)
    for s in g.sides:
        b=m.box
        b((rear[0]+front[0])*.5,(width-.114)*s,1.112,front[0]-rear[0]+.611,.277,.062,m.d,.011)
        rolled_edge(m,s,[(front[0]-.293,1.156),(front[0]+.162,1.133),(front[0]+.378,1.066),
                      (front[0]+.484,.876)],width+.035,w+.118)
        b(rear[0]-.451,s*y,.858,.053,w+.022,.513,m.r,.011,rot=.119)
        b(back-.019,s*(width-.34),1.202,.098,.298,.153,m.d,.021)
        b(back-.081,s*(width-.34),1.231,.023,.154,.073,g.red,.011)
        if m.mid:
            for x in xs:
                m.rod((x,s*width,1.168),(x,s*(width+.024),1.168),.021,m.d,6)
            line(m,(back+.412,s*width,1.199),(shoulder,s*width,1.199),.012,m.d)
            for j in range(3):
                hand(m,back+.744+.652*j,s*(width-.222),peak+raise_back*.68,.179,s,.052)

def crest(m,x,z,back,nose,w,h,roundness,colour=None):
    # Three bevelled contours define an opaque display mass.
    p=colour or m.p
    plan(m,[(z,outline(x-back+.127,x+nose-.168,w*.907,roundness*.8,roundness)),
            (z+h*.238,outline(x-back,x+nose,w,roundness,roundness*1.149)),
            (z+h*.935,outline(x-back+.157,x+nose-.244,w*.864,roundness,roundness*.9)),
            (z+h,outline(x-back+.231,x+nose-.311,w*.811,roundness*.86,roundness*.817))],p)

def cases(m,x,y,z,n,l,s):
    for j in range(n):
        u=x+j*l
        m.box(u,s*y,z,l-.022,.217,.316,m.p,.024,.957)
        m.box(u,s*y,z+.162,l-.013,.245,.034,m.d,.012)
        if m.mid:
            for d in (-1,1):
                m.box(u+d*l*.28,s*(y+.116),z+.079,.051,.034,.127,m.d,.008)
            hand(m,u,s*y,z+.176,l*.385,s,.042)

def roof(m,x,z,w):
    lid(m,x+.211,.361*w,z,.661,.513)
    cap(m,x-.196,-.372*w,z,.313,.113)
    line(m,(x-.584,-.622*w,z-.139),(x-.76,-.664*w,z+.886),.008,m.i)
    for s in m.g.sides:
        if m.mid:
            for j in range(3):hand(m,x-.657+j*.498,s*w*.706,z,.184,s,.057)

def scenic(m,x,y,z,end,h,r):
    # Solid tapered outline in a single colour with no bore or interior.
    m.rod((x,y,z),(end,y,h),r,m.d,22,r*.717)

def mould(m,x,z,w,h,c):
    # Dished surface read from its outside contour only.
    n=(36,24,12)[m.g.lod]
    m.sweep([[(x+t,w*.5*f*cos(tau*k/n),z+h*.5*f*sin(tau*k/n)) for k in range(n)]
            for t,f in [(-.242,.222),(-.19,.496),(-.079,.807),(.043,1),(.078,.996),
                        (-.045,.806),(-.147,.487),(-.192,.23)]],c)
    if m.mid:
        for j in range(10):
            a=tau*j/10
            line(m,(x-.242,.098*cos(a),z+.098*sin(a)),(x+.036,w*.481*cos(a),z+h*.481*sin(a)),.019,m.d)

def step(m,radar):
    g=m.g
    b,p,d=m.box,m.p,m.d
    z=1.619 if radar else 1.48
    base(m,-3.305,2.273,3.388,z,1.527,chin=1.133)
    for s in g.sides:
        lights(m,3.022,s*1.003,1.435,1)
        for j in range(4):
            x=-2.369+j*1.243
            m.pad((x,s*1.519,1.326),1.204,.293,.016,d,(0,s,0))
            m.pad((x,s*1.537,1.326),1.153,.251,.012,p,(0,s,0))
        vents(m,-2.644,.717*s,z+.021,.863,.872,12)
        lid(m,1.91,s*.721,z+.015,.583,.624)
    pavilion.march(m,z,radar)

def wood(m):
    g=m.g
    b,p,d=m.box,m.p,m.d
    base(m,-3.113,1.686,3.246,1.548,1.421,chin=.923)
    for s in g.sides:
        vents(m,-2.436,s*.718,1.569,.8,.77,12)
        lid(m,1.279,.525*s,1.573,.611,.596)
        rail(m,-2.766,1.284,1.471,1.284,.175,s)
        lights(m,2.487,s*1.03,1.353,1)
        b(-3.095,.52*s,1.057,.106,.794,.885,d,.096)
        b(-3.167,.52*s,1.065,.064,.738,.764,p,.057)
    pavilion.woodland(m)

def skyline(m):
    g=m.g
    b,p,d,i=m.box,m.p,m.d,m.i
    base(m,-4.08,3.082,4.259,1.402,1.58,chin=1.036)
    b(-1.279,0,2.149,5.42,2.939,1.531,p,.091,.984)
    b(-1.279,0,2.918,5.38,2.921,.098,d,.04)
    b(2.455,0,1.977,2.027,2.787,1.24,p,.078,.923)
    for s in g.sides:
        b(3.437,s*.667,2.347,.053,1.126,.458,i,.034,rot=.093)
        b(3.466,s*.667,2.347,.046,1.034,.376,g.glass,.022,rot=.093)
        m.window(2.438,1.347*s,2.289,1.474,.463,s)
        b(3.876,s*.733,1.566,.666,1.445,.549,p,.043,.857)
        lights(m,4.216,s*1.097,1.624,1)
        for j in range(4):
            x=-3.356+1.273*j
            m.pad((x,1.455*s,2.107),1.17,1.273,.055,d,(0,s,0))
            m.pad((x,1.477*s,2.103),1.078,1.166,.043,p,(0,s,0))
            if m.mid:
                for v in (-.377,.377):b(x+v,1.514*s,2.286,.077,.065,.14,d,.013)
        cases(m,-3.561,1.506,1.393,6,.781,s)
        rail(m,-3.554,.683,1.408,2.984,.227,s)
        vents(m,-2.885,.793*s,2.991,1.003,.958,16)
    for j in range(18):
        b(4.222,(j-8.5)*.092,1.566,.044,.049,.462,i,.006)
    pavilion.skyline(m)

def build(g):
    m=Skin(g)
    import enamel
    if g.key=='osa_9a33':enamel.coach(m)
    elif g.key in ROAD:pavilion.parade(m,pavilion.amphibian(m))
    elif g.key in ('kub_launcher','kub_radar'):step(m,g.key=='kub_radar')
    elif g.key=='strela10':wood(m)
    elif g.key=='p40':skyline(m)
    elif g.key=='mlrs':ridge(m)
    elif g.key in UNDER:other(m)
    elif g.key in pavilion.STUDIES:pavilion.effigy(m)
    else:
        import exhibit_props
        exhibit_props.build(m)
    g.use()



def ridge(m):
    g=m.g
    b,p,d=m.box,m.p,m.d
    base(m,-3.518,2.627,3.62,1.437,1.453)
    profile(m,[(1.412,1.409),(3.59,1.043),(3.87,1.32),(3.913,1.921),
               (3.524,2.902),(1.473,2.886)],-1.391,1.391,p)
    b(2.486,0,2.913,2.112,2.804,.094,d,.028)
    b(3.951,0,1.32,.178,2.986,.277,d,.044)
    for s in g.sides:
        b(3.721,s*.635,2.449,.074,1.219,.723,m.i,.039,rot=-.381)
        b(3.755,s*.636,2.445,.042,1.118,.629,g.glass,.018,rot=-.381)
        for j in range(4):
            b(3.658+j*.071,s*.639,2.752-j*.166,.099,1.234,.062,d,.012,rot=-.34)
        lights(m,3.954,1.102,1.883,s,True)
        b(2.604,1.397*s,2.149,1.637,.081,1.355,d,.027)
        b(2.603,1.441*s,2.14,1.567,.052,1.296,p,.026)
        m.window(2.676,1.47*s,2.449,1.244,.536,s)
        rail(m,1.825,3.334,1.473,1.405,.087,s)
        b(1.016,1.205*s,2.038,.735,.463,1.176,d,.064)
        vents(m,1.012,s*1.192,2.644,.531,.368,9)
        cases(m,-3.013,1.347,1.436,5,.721,s)
        if m.mid:
            line(m,(3.032,s*1.412,2.648),(3.346,s*1.734,2.747),.023,d)
            b(3.358,s*1.722,2.612,.066,.209,.313,d,.022)
    g.disc(-1.393,0,1.64,1.228,.427,d)
    g.use('Rack',(-1.393,0,1.79),'Z')
    b(-1.45,0,2.538,4.138,2.753,1.53,p,.081)
    for x in (-3.463,-2.378,-.646,.503):
        b(x,0,2.566,.103,2.81,1.597,d,.017)
    for s in g.sides:
        for j in range(3):
            b(-1.427,s*1.395,1.855+.673*j,4.051,.061,.088,d,.011)
        b(-3.526,s*.672,2.557,.065,1.273,1.311,d,.021)
        if m.mid:
            quilt(m,-2.921,s*.692,3.379,.949,1.217,.126)

def other(m):
    g=m.g
    b,p,d=m.box,m.p,m.d
    if g.key=='m110':
        base(m,-3.468,1.998,3.445,1.349,1.511)
        b(-3.588,0,.812,.318,3.099,1.161,d,.05,rot=-.16)
        b(1.787,.819,1.459,1.281,.854,.331,p,.083,.82)
        cap(m,1.731,.833,1.655,.338,.074)
        for s in g.sides:
            vents(m,1.186,-.636*s,1.362,1.214,.823,14)
            lights(m,3.381,1.007,1.097,s)
            rail(m,-3.29,-1.438,1.466,1.246,.233,s)
            cases(m,-2.922,1.227,1.422,2,.827,s)
        g.disc(-1.144,0,1.43,1.094,.274,d)
        g.use('Upper',(-1.144,0,1.55),'Z')
        for s in g.sides:
            for x in (-2.874,-1.728,-.582):
                m.pipe([(x,s*1.021,1.461),(x,s*.972,2.564),(x,s*.675,2.859),(x,0,2.927)],.036,d)
            quilt(m,-1.426,s*.845,2.721,2.937,.458,.439)
        quilt(m,-1.356,0,2.887,3.222,1.64,.262)
        crest(m,-.572,1.543,.717,.909,.718,1.171,.292)
        scenic(m,-.264,0,2.271,5.158,2.912,.212)
        return
    # Distinct shoulder profiles and deck pitches, independent rear overhangs.
    back,shoulder,toe,z,w,offset={
       'zsu_23_4':(-3.145,1.646,3.163,1.326,1.469,-.681),
       'm109':(-3.176,1.48,3.311,1.531,1.548,-1.055),
       '2s1':(-3.465,1.869,3.628,1.431,1.421,-.939),
       '2s3':(-3.581,1.568,3.556,1.527,1.577,-1.197)
    }[g.key]
    base(m,back,shoulder,toe,z,w)
    for s in g.sides:
        lights(m,toe-.173,.899,1.089,s)
        rail(m,back+.331,-1.112,w-.049,z-.096,.194,s)
        if m.mid:
            line(m,(shoulder,w*s*.912,z+.013),(toe-.139,w*s*.652,1.046),.031,d)
        b(back-.029,s*.529,(z+1.042)/2,.063,.87,z-.999,d,.023)
    if g.key=='2s3':
        for j in range(2):
            vents(m,shoulder-.484,-.46-.561*j,z+.024,.886,.486,15)
        for s in g.sides:
            trim(m,s,1.144,w-.231,z+.01,.902,.269)
            b(-3.48,s*.943,z-.012,.62,.817,.346,d,.039)
    elif g.key=='2s1':
        vents(m,shoulder-.706,-.734,z+.014,1.241,.771,21)
        for s in g.sides:
            m.pipe([(-3.323,s*1.457,1.218),(-2.819,s*1.46,1.324),(1.661,s*1.461,1.326),
                    (2.754,s*1.274,1.149)],.034,d)
            for j in range(6):b(-2.91+j*.856,s*1.441,1.293,.056,.076,.223,p,.008)
    else:
        vents(m,shoulder-.476,-.681,z+.006,.857,.95,14)
    for s in g.sides:
        line(m,(shoulder+.09,s*.017,z-.008),(toe-.129,s*.017,1.143),.015,d)
        for t in (.274,.746):
            x=shoulder+t*(toe-shoulder)
            h=z+t*(1.114-z)
            line(m,(x,s*.183,h+.011),(x,s*(w-.594),h+.011),.016,d)
            if m.mid:
                for j in range(4):g.disc(x,s*(.206+.218*j),h+.028,.018,.017,m.i,6)
        if m.mid:
            line(m,(back+.28,s*w,1.235),(shoulder,s*w,1.246),.017,d)
            for j in range(6):
                x=back+.299+j*(shoulder-back-.512)/5
                b(x,s*(w+.008),1.18,.095,.054,.147,p,.008)
                m.rod((x,s*w,1.189),(x,s*(w+.05),1.189),.023,m.i,6)
    cap(m,shoulder-.375,.762,z+.018,.343,.109)
    g.disc(offset,0,z+.037,1.142,.18,d,48)
    g.use('Upper',(offset,0,z+.083),'Z')
    if g.key=='zsu_23_4':
        pavilion.orchard(m,z,offset)
    elif g.key=='m109':
        plan(m,[(z+.065,outline(-2.882,.714,1.334,.241,.635)),
                (z+.188,outline(-3.097,.895,1.505,.292,.744)),
                (z+1.276,outline(-3.014,.488,1.311,.285,.519)),
                (z+1.322,outline(-2.993,.441,1.293,.283,.505))],p)
        for s in g.sides:
            trim(m,s,-2.63,1.246,2.468,.702,.497)
            m.pad((-3.084,s*.483,2.267),.87,.948,.052,d,(-1,0,0))
            m.pad((-3.109,s*.483,2.267),.786,.814,.046,p,(-1,0,0))
            for j in range(4):
                line(m,(-2.497+j*.479,s*1.255,2.762),(-2.497+j*.479,s*1.311,2.989),.018,d)
        cap(m,-.857,-.428,2.948,.276,.144)
        quilt(m,-2.39,-.611,2.965,.693,.841,.297)
        roof(m,-1.178,z+1.338,1.231)
        for s in g.sides:
            cases(m,-2.493,1.366,2.097,3,.693,s)
            rail(m,-2.621,-.607,1.233,2.679,.178,s)
        quilt(m,-2.446,.409,2.858,.568,1.142,.287)
        scenic(m,.271,0,2.176,5.898,2.532,.201)
    elif g.key=='2s1':
        def crown(x0,x1,width):
            # Long sides and a continuously rounded aft contour.
            return ([(x1,.419),(x1-.401,width-.167),(x1-.884,width)]+
                    [(x0+.919-.919*sin(j*pi/24),width*cos(j*pi/24)) for j in range(25)]+
                    [(x1-.884,-width),(x1-.401,.167-width),(x1,-.419)])
        plan(m,[(z+.074,crown(-2.39,.394,1.137)),(z+.166,crown(-2.52,.593,1.315)),
                (z+.868,crown(-2.315,.433,1.131)),(z+.939,crown(-2.247,.364,1.063))],p)
        g.disc(-1.02,0,z+.943,.853,.061,p,48)
        roof(m,-.911,z+.989,1.048)
        for s in g.sides:
            rail(m,-1.863,-.499,1.267,2.019,.167,s)
            quilt(m,-2.183,s*.78,2.148,.764,.625,.341)
        scenic(m,.216,0,1.971,4.638,2.266,.148)
    else:
        plan(m,[(z+.049,outline(-2.964,.447,1.295,.327,.697)),
                (z+.317,outline(-3.26,.682,1.503,.446,.619)),
                (z+.637,outline(-3.139,.547,1.482,.384,.632)),
                (z+1.176,outline(-2.926,.289,1.157,.266,.549))],p)
        cap(m,-1.86,.541,z+1.17,.362,.254)
        for s in g.sides:
            line(m,(-2.744,s*1.483,z+.626),(-.07,s*1.483,z+.626),.022,d)
        roof(m,-1.326,z+1.184,1.284)
        b(-2.994,0,2.225,.619,2.341,.512,d,.075,.964)
        for s in g.sides:
            cases(m,-2.487,1.366,2.196,2,.745,s)
            quilt(m,-2.611,.763*s,2.613,.787,.663,.348)
            rail(m,-2.139,-.893,1.196,2.528,.17,s)
        scenic(m,.118,0,2.132,5.021,2.382,.191)
