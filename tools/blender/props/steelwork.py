from kit import *
titles=['Rolled sheet coil','I beam pack','Channel sections','Angle iron bundle','Round pipe pyramid','Box section bundle','Rebar cage','Wire rod coil','Stacked steel plates','Rail lengths','Corrugated sheets','Cable tray','Flanged elbow','Valve spool','Concrete culverts','Kerbstone pallet','Hollow blocks','Roof tile pallet','Pipe stillage','Scaffold bay']
views={i:(55,21) for i in range(1,16)}
views.update({1:(48,26),7:(37,23),8:(39,43),17:(32,38),20:(33,17)})
def dunnage(x,w):
    for s in S:box(s*x,0,.059,.164,w,.118,wood)
def profile(y,z,l,w,h,t,m,form):
    box(0,y,z+t/2,l,w,t,m)
    box(0,y+(w/2-t/2 if form in ('C','L') else 0),z+h/2,l,t,h-.004,m)
    if form!='L': box(0,y,z+h-t/2,l,w,t,m)
def flange(x,y,z,axis,r):
    tube((x,y,z),plus((x,y,z),mul(axis,.064)),r,r*.448,iron,32)
    for p in circles((x,y,z),r*.815,10,axis):
        pipe(diff(p,mul(axis,.01)),plus(p,mul(axis,.087)),.021,steel,6)
def draw(i):
    if i==1:
        dunnage(.349,1.24)
        tube((-.582,0,.813),(.582,0,.813),.693,.399,steel,44)
        section('Rolled edges and straps')
        for s in S:
            for j in range(14):hoop((s*.582,0,.813),.315+.026*j,.006,iron,(1,0,0),40,4)
            tube((s*.398,0,.813),(s*.398+.038,0,.813),.701,.012,oxide,40)
    elif i in (2,3,4,10):
        dunnage(1.299,1.203)
        section('Rolled sections')
        if i==10:
            for y in steps(6,1):
                box(0,y,.132,4.677,.15,.028,oxide)
                box(0,y,.219,4.677,.029,.148,oxide)
                box(0,y,.312,4.677,.078,.047,iron)
                box(0,y,.336,4.677,.069,.008,steel)
        else:
            for j in range(3):
                for y in steps(5,1.004):
                    profile(y,.118+.281*j if i!=4 else .118+.141*j,3.724,.213,.278 if i!=4 else .14,.023,vary(iron if i==2 else oxide),'ICL'[i-2])
    elif i in (5,15,19):
        if i==19:
            dunnage(1.19,1.535)
            legs(2.38,1.429,1.39,.1,ochre)
        section('Hollow lengths')
        r=.134 if i==5 else .438 if i==15 else .098
        n=5 if i==5 else 2 if i==15 else 6
        l=1.87 if i==5 else 1.15 if i==15 else 1.662
        for j in range(n):
            for y in steps(n-j,2*r*(n-1-j)):
                z=r+1.734*r*j+(.118 if i==19 else 0)
                tube((-l,y,z),(l,y,z),r,.021 if i!=15 else .086,vary([iron,stone,oxide][[5,15,19].index(i)]),24)
                if i==15:tube((-.997,y,z),(-1.153,y,z),r+.027,.044,stone,24)
    elif i==6:
        dunnage(1.02,.851)
        section('Square hollow steel')
        for j in range(4):
            for y in steps(5,.676):
                z=.199+j*.166
                for s in S:
                    box(0,y,z+.074*s,3.037,.162,.014,iron)
                    box(0,y+.074*s,z,3.037,.014,.133,iron)
    elif i==7:
        for y,z in rect(0,.351,.641,.643):
            pipe((-1.95,y,z),(1.95,y,z),.019,oxide)
        section('Stirrups')
        for x in steps(22,3.76):
            pts=[(x,y,z) for y,z in rect(0,.352,.68,.678)]
            path(pts+[pts[0]],.012,iron,6)
    elif i==8:
        for j in range(15):
            hoop((R(-.021,.021),R(-.021,.021),j*.029+.015),.577,.016,vary(oxide),n=32)
        section('Binding wire')
        for a in range(4):
            with local(angle=90*a):path([(.51,0,0),(.51,0,.456),(.635,0,.456),(.635,0,0)],.012,iron)
    elif i in (9,11):
        dunnage(.738,1.232)
        section('Sheet')
        if i==9:
            for j in range(15):box(R(-.02,.02),R(-.02,.02),.133+j*.032,2.388,1.174,.029,vary(iron,.44))
        else:
            for j in range(9):
                for k in range(24):
                    y=-.608+k*.05
                    z=.119+j*.035
                    u=.04*(k%2)
                    beam((0,y,z+u),(0,y+.05,z+.04-u),2.314,vary(steel,.071),.011)
    elif i==12:
        for s in S:profile(.312*s,0,2.573,.064,.146,.011,iron,'C')
        for x in steps(17,2.492): box(x,0,.019,.073,.604,.032,steel)
    elif i in (13,14):
        tube((-1.07,0,.296),(.439 if i==13 else 1.07,0,.296),.181,.024,teal)
        flange(-1.114,0,.296,(1,0,0),.296)
        if i==13:
            path([(.35,0,.296),(.506,0,.343),(.626,0,.468),(.67,0,.633)],.18,teal,24)
            for x,z in [(.421,.307),(.544,.397),(.636,.517)]:blob(x,0,z,.186,.185,.182,teal,16,10)
            tube((.67,0,.582),(.67,0,1.18),.18,.023,teal)
            flange(.67,0,1.13,(0,0,1),.296)
        else:
            flange(1.114,0,.296,(-1,0,0),.296)
            section('Handwheel')
            drum(0,0,.133,.281,.461,teal,18,.201)
            drum(0,0,.591,.237,.081,iron)
            drum(0,0,.661,.046,.319,brass)
            hoop((0,0,.984),.26,.028,red)
            for p in circles((0,0,.984),.26,5):pipe((0,0,.984),p,.019,red)
    elif i in (16,17,18):
        pallet()
        section('Masonry')
        if i==16:
            for j in range(4):
                for y in steps(4,.574): box(0,y,.24+j*.19,1.112,.184,.185,vary(stone))
        if i==17:
            for x in steps(3,.781):
                for y in steps(4,.597):
                    for j in range(4):
                        z=.237+.188*j
                        for s in S: box(x,y+.078*s,z,.381,.036,.183,stone)
                        for t in (-1,0,1):box(x+.169*t,y,z,.037,.122,.183,vary(stone))
        if i==18:
            for y in S:
                for x in steps(6,1):
                    for j in range(15):
                        z=.162+.037*j
                        m=vary(('stone','B65434'),.24)
                        box(x,y*.195,z,.191,.376,.023,m)
                        for s in S:box(x+.08*s,y*.195,z+.016,.02,.372,.017,m)
    else:
        for x,y in rect(0,0,2.72,1.093):
            box(x,y,.023,.186,.184,.046,iron)
            drum(x,y,.037,.041,3.36,steel)
            for z in (.304,2.01,2.714,3.337):drum(x,y,z,.059,.08,ochre)
        section('Scaffold bars')
        for s in S:
            for z in (.335,2.056,2.751,3.371):
                pipe((-1.37,.546*s,z),(1.37,.546*s,z),.031,iron)
                pipe((1.36*s,-.55,z),(1.36*s,.55,z),.031,iron)
            pipe((-1.34,.547*s,.349),(1.34,.547*s,2.069),.027,iron)
        boards(0,0,2.121,2.87,1.052,.075,6,wood)
