from kit import *
titles=['Coal pile','Coal bunker','Coal scuttle','Briquette stack','Gravel windrow','Sand bank','Crushed limestone bay','River boulders','Excavated earth','Brick rubble','Ash heap','Slag mound','Scrap iron bin','Tyre dump','Broken paving','Leaf drift','Peat stack','Sawdust pile','Skip of spoil','Potato clamp']
views={j:(34,26) for j in range(1,21)}
def bay(w,d,h,m):
    box(0,d/2,h/2,w,.119,h,m)
    for s in S: box(s*w/2,0,h/2,.122,d+.112,h,m)
def draw(i):
    if i==1:
        mound(0,0,2.097,1.498,1.322,coal,.151,342)
        section('Coal scatter')
        for _ in range(49):
            a=R(0,TAU)
            r=R(.035,.121)
            blob(2.318*cos(a),1.629*sin(a),r*.72,r,r*.878,r*.72,vary(coal,.44),6,4,.28)
    elif i==2:
        bay(2.76,1.721,1.337,dark)
        for s in S:
            for y in steps(4,1.67):box(1.484*s,y,.69,.111,.129,1.38,iron)
        for z in (.12,.372):box(0,-.836,z,2.714,.102,.224,wood)
        section('Steam coal')
        mound(0,0,1.213,.751,1.262,coal,.109,204)
    elif i==3:
        lathe(0,0,0,[(.127,0),(.147,.052),(.201,.31),(.191,.314),(.124,.034)],iron)
        bow(0,0,.269,.402,.224,.014,iron)
        hoop((0,0,.301),.201,.012,iron)
        section('Coal')
        drum(0,0,.178,.177,.091,coal)
        mound(0,0,.169,.15,.113,coal,.047,37,.253)
    elif i in (4,17):
        for j in range(6):
            n=6 if i==4 else 9-j//2
            for x in steps(n,(n-1)*.234):
                for y in steps(4,.421):
                    if i==4:
                        box(x,y,j*.079+.039,.222,.129,.074,vary(coal,.36))
                        box(x,y,j*.079+.077,.152,.081,.006,shade(coal,.69))
                    else:
                        with local(x,y,j*.126,R(-6,6)):box(0,0,.061,.218,.124,.12,vary(peat,.42))
    elif i==5:
        for j in range(3):
            section('Gravel load %d'%j)
            mound(-1.4+j*1.483,R(-.225,.133),1.494,1.067,R(.751,1.212),('rock','A09484'),.053,256)
    elif i==6:
        sand=('earth','E7C490')
        mound(.417,0,1.811,1.447,1.464,sand,.034,51)
        mound(-1.007,-.349,1.131,.882,.58,sand,.023,21)
        for j in range(4):
            x=R(-1.53,-.759)
            blob(x,-.356,.436,R(.207,.486),.547,.236,sand,9,5,.17)
    elif i==7:
        bay(3.26,2.3,1.184,stone)
        section('Limestone')
        mound(0,-.176,1.493,1.196,1.316,('rock','DDD1B9'),.123,245)
    elif i==8:
        for j in range(18):
            r=R(.167,.513)
            blob(R(-1.09,1.054),R(-.68,.641),r*.61,r,r*.77,r*.62,vary(('rock','AFA18E'),.49),9,6,.131)
    elif i==9:
        for j in range(4):
            mound(j*.617-1,R(-.15,.15),.962,.851,R(.418,.758),vary(peat),.103,81)
        section('Roots')
        for j in range(19):
            x=R(-1.45,1.45)
            path([(x,-.38,.389),(x+R(-.21,.21),R(-.73,-.5),.157),(x+R(-.43,.43),R(-.82,-.54),.028)],.022,dark,6)
    elif i==10:
        mound(0,0,1.435,.812,.487,('rock','B39882'),.116,113)
        section('Broken brick')
        for j in range(81):
            a=R(0,TAU)
            r=R(.086,1.09)
            with local(1.42*r*cos(a),.826*r*sin(a),max(.036,.493*(1-r**1.61)),R(-89,89)):
                beam((-.097,0,0),(R(.017,.161),0,R(-.043,.098)),.123,vary(('stone','BB5733'),.48),.084)
    elif i==11:
        mound(0,0,.741,.512,.229,('earth','B9B1AB'),.039,81)
        section('Charred sticks')
        for j in range(25):
            with local(0,0,0,R(-180,180)):log(.347,0,.136,R(.138,.341),R(.018,.039),('bark','433434'))
    elif i==12:
        mound(0,0,1.219,1.161,1.146,('rock','62524D'),.219,145)
        for x in range(18):
            with local(angle=R(0,360)):blob(.913,0,.249,.29,.263,.213,vary(oxide),6,4,.305)
    elif i==13:
        shell(0,0,0,1.95,1.35,1.09,.064,green)
        for s in S:
            for x in steps(6,1.83):box(x,.689*s,.517,.079,.067,1.034,green)
        section('Ferrous scrap')
        box(0,0,.803,1.854,1.23,.217,iron)
        for j in range(48):
            x,y=R(-.719,.719),R(-.485,.485)
            with local(x,y,R(.936,1.148),R(0,179)):
                if j%2: tube((-.219,0,0),(.211,0,R(.082,.362)),.085,.013,oxide)
                else:beam((-.245,0,0),(.225,0,.193),.131,vary(iron,.56),.064)
    elif i==14:
        for j in range(4):
            with local(.707*cos(pi*j/2),.707*sin(pi*j/2)):
                for k in range(j+1):
                    x,y=R(-.052,.052),R(-.06,.06)
                    lathe(x,y,k*.216,[(.206,0),(.289,0),(.338,.045),(.338,.165),(.289,.211),(.206,.211)],vary(tyre,.39),22,closed=True)
                    for z in (.065,.143):hoop((x,y,k*.216+z),.339,.008,black)
    elif i==15:
        for j in range(36):
            x,y=(j%4-1.5)*.319,(j//4%3-1)*.297
            with local(x+R(-.049,.049),y+R(-.028,.028),(j//12)*.065,R(-18,18)):
                prism([(-.201,-.141,.068),(.156,-.116,.068),(.126,.097,.068),(-.174,.205,.068)],(0,0,-.068),vary(stone,.39))
    elif i==16:
        mound(0,0,.987,.711,.329,('earth','955833'),.023,47)
        section('Curled leaves')
        for j in range(490):
            t=R(.07,1.115)
            a=R(0,TAU)
            with local(.987*t*cos(a),.7*t*sin(a),max(.005,.342*(1-t**1.55)),R(0,360)):
                m=vary(rng.choice([green,('earth','DA8B37'),('earth','9F451F')]),.41)
                prism([(-.073,0,.015),(-.011,-.036,.015),(.076,0,.015),(.013,.033,.015)],(0,0,-.004),m)
    elif i==18:
        mound(.036,0,1.27,.794,.841,('earth','E8B97D'),.026,81)
        section('Shavings')
        for j in range(90):
            with local(angle=R(0,360)):
                beam((R(.7,1.197),0,.072),(1.216,.12,.01),.018,vary(pine),.009)
    elif i==19:
        box(0,0,.052,2.706,1.59,.104,ochre)
        for s in S:
            prism([(-1.382,.816*s,0),(1.382,.816*s,0),(1.943,.816*s,1.341),(-1.943,.816*s,1.341)],(0,.061,0),ochre)
            beam((s*1.351,0,.046),(s*1.901,0,1.341),1.62,ochre,.067)
            box(0,.85*s,1.34,3.928,.13,.118,iron)
            for v in S:disc(v*1.262,.813*s,.842,.095,.256,iron)
        section('Excavation spoil')
        box(0,0,.559,2.661,1.519,.805,peat)
        box(0,0,.853,3.152,1.493,.214,peat)
        mound(0,0,1.436,.552,.687,peat,.103,138,.945)
    else:
        mound(0,0,1.36,.86,.631,hay,.057,141)
        section('Tubers')
        for j in range(57):
            with local(R(-.801,.86),R(-.849,-.566),R(.043,.179),R(0,360)):
                blob(0,0,0,.093,.067,.061,vary(('earth','CAA065'),.3),8,5,.109)
