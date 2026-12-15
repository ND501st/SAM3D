from kit import *
titles=['Park lantern','Twin boulevard lamps','Gooseneck street lamp','Concrete avenue light','Square yard floodlight','Rail platform lamps','Globe promenade lamp','Three arm candelabrum','Short path light','Workshop tripod light','Timber utility pole','Concrete line pole','Telegraph crossarms','Pole transformer','Street junction cabinet','Meter pedestal','Cast iron hydrant','Village hand pump','Water standpipe','Drain inspection cover']
views={j:(23,13) for j in range(1,20)}
views[20]=(30,48)
def mast(h,m=black):
    lathe(0,0,0,[(.209,0),(.209,.091),(.168,.119),(.141,.46),(.112,.544),(.082,.599),(.058,h-.111),(.106,h-.081),(.107,h)],m)
    for z,r in [(.147,.163),(.474,.142),(.58,.094),(h-.156,.065)]:
        hoop((0,0,z),r,.011,brass)
    flute(0,0,.18,.151,.232,m)
def lantern(x,z):
    with local(x,0,z):
        drum(0,0,0,.092,.123,black,8,.192)
        drum(0,0,.122,.179,.479,lens,6,.277)
        for j in range(6):
            with local(angle=60*j): pipe((.184,0,.111),(.286,0,.625),.019,black,7)
        lathe(0,0,.594,[(.334,0),(.335,.053),(.102,.23),(.042,.29)],black,6)
        blob(0,0,.914,.062,.062,.093,brass)
def light(x,z):
    blob(x,0,z-.06,.449,.205,.131,lens,16)
    blob(x,0,z+.05,.485,.234,.136,iron,16)
    for t in steps(6,.339): box(x+t,0,z+.16,.019,.206,.057,iron)
def flood(x,z,w=.68):
    with local(x,0,z):
        box(0,0,0,w,.221,.74*w,iron)
        box(0,-.116,0,w*.91,.045,w*.64,black)
        box(0,-.143,0,w*.842,.018,w*.572,lens)
        for j in steps(6,w*.78): box(j,-.157,0,.01,.012,w*.595,iron)
        for s in S: box(s*w*.53,0,-.16,.042,.081,.401,iron)
        box(0,0,-.341,w*1.14,.093,.054,iron)
def ins(x,z):
    drum(x,0,z,.02,.216,iron)
    for j in range(3): drum(x,0,z+.048+j*.062,.081,.061,('china','AAC1AB'),12,.047)
def draw(i):
    if i<=9:
        h=[3.32,5.67,4.19,6.47,3.84,4.38,2.63,3.4,.73][i-1]
        if i==4: drum(0,0,0,.171,h,stone,10,.096)
        else: mast(h,teal if i in (3,6,9) else black)
        section('Fixtures')
        if i in (1,8):
            lantern(0,h)
            if i==8:
                for s in S:
                    path([(0,0,h-.82),(.57*s,0,h-.55),(.716*s,0,h-.28)],.043,black)
                    hoop((.297*s,0,h-.465),.18,.023,black,(0,1,0))
                    lantern(.716*s,h-.28)
        elif i in (2,4):
            for s in (S if i==2 else (1,)):
                pipe((0,0,h-.064),(1.75*s,0,h+.41),.052,iron)
                pipe((0,0,h-.72),(1.122*s,0,h+.233),.026,iron)
                light(2.002*s,h+.429)
        elif i==3:
            bow(.546,0,h-.03,1.092,.645,.053,teal)
            drum(1.092,0,h-.201,.359,.189,teal,24,.122)
            blob(1.092,0,h-.244,.186,.186,.179,lens,16)
        elif i==5:
            box(0,0,h,.063,1.02,.083,iron)
            for s in S: flood(.396*s,h+.333,.712)
            box(0,0,h,.997,.091,.083,iron)
        elif i==6:
            box(0,0,h,2.86,.11,.147,teal)
            for s in S:
                beam((0,0,h-.935),(1.1*s,0,h),.069,teal)
                x=1.303*s
                drum(x,0,h-.35,.033,.351,iron)
                drum(x,0,h-.474,.336,.208,teal,20,.09)
                drum(x,0,h-.63,.161,.165,lens,20,.215)
        elif i==7: blob(0,0,h+.31,.342,.342,.342,lens,24,14)
        else:
            drum(0,0,h,.14,.337,lens,14)
            for j in range(5): drum(0,0,h+.061*j,.203,.034,teal,16,.161)
            drum(0,0,h+.325,.218,.085,teal,16,.066)
    elif i==10:
        for j in range(3):
            with local(angle=j*120):
                pipe((.556,0,.011),(0,0,.878),.032,ochre)
                pipe((0,0,.301),(.321,0,.395),.017,black)
        drum(0,0,.29,.041,1.47,iron)
        drum(0,0,.827,.057,.197,ochre)
        section('Caged lamp')
        flood(0,2.087,.612)
    elif i in (11,12,13,14):
        h=6.9
        if i==12:
            for s in S: box(.109*s,0,h/2,.081,.212,h,stone)
            for z in steps(18,6.61): box(0,0,h/2+z,.184,.192,.119,stone)
        else:
            drum(0,0,0,.161,h,('bark','76533C'),14,.114)
            for z in (.47,.61,h-.16): drum(0,0,z,.167 if z<1 else .129,.067,iron)
        section('Crossarms and insulators')
        for j in range({11:1,12:2,13:4,14:2}[i]):
            w=3.29 if i==13 else 2.41-j*.51
            z=h-.36-j*.646
            box(0,0,z,w,.159,.139,wood if i!=12 else iron)
            for s in S: beam((0,0,z-.519),(s*w*.329,0,z),.049,iron)
            for x in steps(8 if i==13 else 4,w-.21): ins(x,z)
        if i==14:
            section('Transformer housing')
            box(0,-.34,3.71,1.53,.999,.128,iron)
            with local(0,-.513,3.76):
                drum(0,0,0,.41,1.165,green,24)
                for z in (.067,.981,1.17): drum(0,0,z,.455,.072,iron,24)
                for a in range(20):
                    with local(angle=a*18): box(.428,0,.567,.129,.058,.825,green)
                for x in steps(3,.511): ins(x,1.207)
    elif i in (15,16):
        w,d,h=(1.23,.521,1.3) if i==15 else (.569,.388,1.65)
        box(0,0,.115,w+.068,d+.072,.23,stone)
        box(0,0,h/2+.105,w,d,h-.21,green if i==15 else iron)
        box(0,0,h,w+.094,d+.117,.078,iron)
        section('Access panels')
        for x in (steps(2,w*.49) if i==15 else [0]):
            b=w*.477 if i==15 else .504
            box(x,-d/2,.54*h,b,.047,.792*h,('paint','849587'))
            for z in steps(8,.235): box(x,-d/2-.034,z+.387,b*.726,.038,.012,iron)
            bolt(x+b*.36,-d/2-.036,.739,.027,black)
            if i==16:
                box(0,-.231,1.238,.39,.037,.352,black)
                disc(0,-.263,1.238,.126,.036,lens)
                beam((0,-.29,1.238),(.071,-.29,1.299),.011,red)
    elif i==17:
        lathe(0,0,0,[(.199,0),(.199,.063),(.127,.08),(.127,.715),(.16,.754),(.161,.798),(.116,.88),(.04,.926)],red)
        for z in (.114,.495,.715): drum(0,0,z,.151,.043,iron)
        section('Side caps')
        for s in S:
            pipe((0,0,.596),(.229*s,0,.596),.083,red)
            pipe((s*.221,0,.596),(s*.263,0,.596),.106,iron,8)
            pipe((s*.252,0,.596),(s*.297,0,.596),.042,brass,6)
    elif i in (18,19):
        mast(1.367,teal if i==18 else iron)
        section('Spout')
        path([(0,0,1.135),(.347,0,1.135),(.41,0,1.04),(.41,0,.96)],.052,brass)
        if i==18:
            disc(-.045,0,1.305,.091,.273,iron)
            path([(0,0,1.312),(-.27,0,1.535),(-.617,0,1.188),(-.782,0,.761)],.037,teal)
            pipe((-.766,0,.802),(-.849,0,.623),.044,dark)
        else: hoop((0,0,1.396),.14,.019,red)
    else:
        drum(0,0,0,.451,.057,stone,40)
        drum(0,0,.052,.371,.021,iron,40)
        hoop((0,0,.074),.342,.012,black,n=40)
        section('Cast tread')
        for x in steps(12,.57):
            for y in steps(12,.57):
                if hypot(x,y)<.31:
                    with local(x,y,.078,45): box(0,0,0,.041,.017,.013,iron)
