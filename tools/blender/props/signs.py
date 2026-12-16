from kit import *
titles=['Octagonal stop','Give way triangle','No entry disc','Village speed limit','Priority diamond','Parking marker','One way arrow','Crossroads fingerpost','Town name board','Kilometre stone','Railway crossbuck','Bus timetable','Tram stop flag','Platform number','Lane name plates','Farm shop sandwich board','Community notice board','Road chevrons','Service station pylon','Market clock']
views={j:(19,12) for j in range(1,21)}
def post(z=2.44):
    drum(0,0,0,.101,.104,stone)
    drum(0,0,.065,.041,z-.065,steel)
    for v in (.31,.567): drum(0,0,v,.042,.116,black)
def plate(x,z,w,h,bg,fg,text='',size=.122,y=-.078):
    box(x,y,z,w,.049,h,fg)
    box(x,y-.027,z,w-.047,.012,h-.047,bg)
    if text: word(text,x,y-.035,z,size,fg)
    for s in S: bolt(x+s*(w/2-.047),y-.031,z,.008,iron)
def badge(n,r,z,y,m,a):
    ring=circles((0,y,z),r,n,(0,-1,0),a)
    prism(ring,(0,.019,0),m)
def draw(i):
    z=2.14
    if i<=7:
        post(2.27)
        section('Enamel face')
        if i==1:
            badge(8,.479,z,-.071,red,pi/8)
            badge(8,.451,z,-.093,white,pi/8)
            badge(8,.424,z,-.114,red,pi/8)
            word('STOP',0,-.119,z,.146,white)
        if i==2:
            badge(3,.591,z,-.079,red,pi/6)
            badge(3,.412,z,-.1,white,pi/6)
        if i in (3,4):
            disc(0,-.067,z,.422,.047,red,40)
            if i==3: box(0,-.101,z,.64,.024,.138,white)
            else:
                disc(0,-.098,z,.346,.018,white,40)
                word('50',0,-.119,z,.242,black)
        if i==5:
            for k,(r,m) in enumerate([(.49,black),(.467,white),(.354,black),(.333,ochre)]):
                badge(4,r,z,-.068-.021*k,m,0)
        if i==6: plate(0,z,.622,.736,blue,white,'P',.409)
        if i==7:
            plate(0,z,.993,.431,blue,white)
            box(-.084,-.12,z,.594,.018,.116,white)
            prism([(.176,-.136,z-.153),(.391,-.136,z),(.176,-.136,z+.153)],(0,.021,0),white)
    elif i==8:
        post(2.821)
        section('Direction arms')
        for j,(name,s) in enumerate([('KESMARK',1),('VRBICE',-1),('LAZNE',1)]):
            z=2.566-.344*j
            x=.574*s
            plate(x,z,1.29,.287,teal,white,name,.116)
            prism([(1.214*s,-.116,z-s*.143),(1.414*s,-.116,z),(1.214*s,-.116,z+s*.143)],(0,.052,0),teal)
    elif i==9:
        for s in S:
            with local(.798*s,0): post(1.93)
        section('Town plate')
        plate(0,1.891,2.181,.61,white,black,'KESMARK',.209)
    elif i==10:
        box(0,0,.375,.391,.231,.75,stone)
        box(0,0,.733,.405,.247,.17,red)
        section('Distance')
        word('27',0,-.121,.48,.133,black)
        word('KM',0,-.125,.252,.071,black)
    elif i==11:
        post(2.44)
        section('Crossbuck')
        for s in S:
            beam((-.771,.002*s,2.166-.437*s),(.771,.002*s,2.166+.437*s),.105,white,.183)
            for v in S:
                beam((.58*v,-.058,2.166+.33*v*s),(.77*v,-.058,2.166+.437*v*s),.018,red,.183)
        bolt(0,-.071,2.166,.043)
    elif i in (12,13,14):
        post(2.59)
        section('Transit panels')
        if i==12:
            plate(0,2.426,.831,.509,blue,white,'BUS',.162)
            plate(0,1.489,.521,.805,white,blue)
            for z in steps(13,.609):
                for x in S: box(.106*x,-.116,1.489+z,.174,.011,.008,iron)
        if i==13:
            disc(0,-.082,2.44,.34,.049,teal)
            disc(0,-.119,2.44,.296,.031,ochre)
            word('T',0,-.141,2.44,.395,teal)
            plate(0,1.893,.511,.25,teal,white,'3 7',.108)
        if i==14:
            for s in S:
                plate(s*.411,2.29,.683,.709,blue,white,'2' if s==1 else '1',.384)
                box(s*.39,0,2.481,.746,.095,.077,iron)
    elif i==15:
        post(2.991)
        for j,name in enumerate(['MALOM','FENYO']):
            with local(angle=90*j-25): plate(.5,2.75-.279*j,1.16,.249,blue,white,name,.113)
    elif i==16:
        for s in S:
            for x in S: beam((x*.384,.394*s,0),(x*.384,0,1.299),.061,wood)
            box(0,.144*s,.92,.832,.049,.739,dark)
        section('Chalk face')
        plate(0,.888,.73,.637,black,white,'PIAC',.118,-.186)
        word('8-16',0,-.225,.714,.072,white)
    elif i==17:
        for s in S: box(.95*s,0,1.08,.119,.146,2.16,dark)
        box(0,0,1.562,2.13,.096,1.213,wood)
        box(0,0,2.211,2.33,.535,.111,teal)
        section('Notices')
        for j in range(5):
            for k in range(2):
                x=(j-2)*.373
                z=1.306+.538*k+R(-.044,.044)
                box(x,-.057,z,.31,.015,.452,vary(white))
                box(x,-.07,z+.136,.204,.017,.038,[teal,red,ochre][j%3])
                for v in steps(6,.175):box(x,-.069,z+v-.045,R(.129,.241),.012,.009,iron)
    elif i==18:
        for s in S: drum(s*.798,0,0,.049,1.27,steel)
        section('Chevrons')
        box(0,-.073,1.23,2.279,.064,.711,white)
        for x in steps(4,1.683):
            for s in S: beam((x-.148,-.116+.002*s,1.23+s*.296),(x+.151,-.116+.002*s,1.23),.019,red,.149)
    elif i==19:
        box(0,0,1.618,.82,.294,3.236,teal)
        box(0,0,3.563,1.653,.442,.896,red)
        section('Fuel panels')
        word('BENZIN',0,-.235,3.56,.187,white)
        for j,t in enumerate(['91','98','D']):
            plate(0,2.57-.597*j,.741,.482,white,black,t,.236,-.168)
    else:
        post(2.825)
        section('Clock hands')
        disc(0,0,2.842,.526,.272,teal,36)
        disc(0,-.149,2.842,.476,.038,white,36)
        for j in range(12):
            a=j*pi/6
            beam((.375*sin(a),-.177,2.842+.375*cos(a)),(.44*sin(a),-.177,2.842+.44*cos(a)),.026,black)
        for x,z in [(-.185,.145),(.183,.31)]: beam((0,-.202,2.842),(x,-.202,2.842+z),.038,black)
        disc(0,-.224,2.842,.041,.046,red)
