from kit import *
from cargo import drumcan
titles=['Workshop bench','Bench vice','Rolling tool chest','Parts shelving','Locker bank','Sack trolley','Platform cart','Farm handcart','Hose reel','Coiled rope','Water tank','Wash basin','Zinc bucket','Watering can','Straw broom','Garden rake','Long handled spade','Cart axle','Yard scales','Drum trolley']
views={2:(45,28),7:(43,29),10:(34,42),13:(38,31),15:(21,13),16:(22,14),17:(19,15)}
def draw(i):
    if i==1:
        legs(1.73,.669,.903,.113,dark)
        boards(0,0,.913,2.039,.819,.086,5,wood)
        boards(0,0,.223,1.809,.633,.042,4,pine)
        section('Drawers')
        for x in (-.43,.43):
            box(x,-.027,.746,.778,.683,.228,wood)
            box(x,-.383,.746,.715,.041,.178,pine)
            box(x,-.423,.746,.212,.049,.033,iron)
    elif i==2:
        drum(0,0,0,.127,.032,teal,20)
        box(0,0,.089,.297,.144,.11,teal)
        for s in S:
            box(s*.113,0,.14,.067,.134,.146,teal)
            box(s*.09,0,.196,.041,.177,.041,iron)
        section('Leadscrew')
        pipe((-.12,0,.093),(.216,0,.093),.022,steel)
        drum(.193,0,.022,.01,.227,steel)
        for z in (.022,.242):blob(.193,0,z,.019,.019,.019,iron)
    elif i==3:
        for x,y in rect(0,0,.717,.42):wheel(x,y,.069,.069,.043)
        box(0,0,.514,.859,.52,.767,red)
        box(0,0,.909,.892,.537,.036,black)
        section('Sliding drawers')
        for z in steps(6,.605):
            box(0,-.27,z+.515,.807,.034,.107,shade(red,.747))
            box(0,-.296,z+.54,.706,.028,.021,steel)
    elif i in (4,5):
        if i==4:
            legs(1.665,.493,2.081,.053,iron)
            for z in steps(6,1.955):
                box(0,0,1.049+z,1.751,.551,.047,teal)
            section('Bins')
            for j in range(4):
                for k in range(5-j%2):
                    with local((k-2)*.305,0,.096+j*.391):
                        shell(0,0,0,.267,.431,.159,.017,blue if j%2 else ochre)
                        box(0,-.218,.076,.139,.009,.054,white)
        else:
            legs(1.412,.452,.168,.058,iron)
            box(0,0,1.023,1.519,.541,1.817,iron)
            section('Doors')
            for x in steps(4,1.128):
                box(x,-.272,1.018,.361,.045,1.751,vary(green))
                for z in (1.65,.37):
                    for d in steps(5,.163):box(x,-.299,z+d,.23,.031,.014,black)
                box(x+.116,-.317,.993,.034,.041,.147,steel)
                box(x,-.302,1.408,.162,.016,.069,white)
    elif i in (6,7,8,20):
        if i==6:
            pipe((-.135,-.29,.145),(-.135,.29,.145),.023,iron)
            for s in S:
                wheel(-.135,s*.265,.145,.145)
                path([(0,.211*s,.046),(-.172,.211*s,1.17),(-.377,.211*s,1.237)],.029,red)
                pipe((-.249,.211*s,1.196),(-.401,.211*s,1.241),.031,tyre)
            box(.134,0,.019,.329,.481,.038,iron)
            for z in steps(4,.825): box(-.14*(.611+z),0,.611+z,.048,.451,.067,red)
        if i==7:
            for x,y in rect(0,0,.949,.529): wheel(x,y,.119,.119,.061)
            boards(0,0,.269,1.351,.818,.081,7,wood)
            for s in S:pipe((-.608,s*.316,.28),(-.732,s*.316,1.013),.03,teal)
            pipe((-.732,-.346,1.013),(-.732,.346,1.013),.034,teal)
        if i==8:
            for s in S:
                wheel(.081,.633*s,.421,.421,.082,dark,12)
                beam((.809,.406*s,.561),(-2.167,.319*s,.728),.089,dark)
            pipe((.081,-.736,.421),(.081,.736,.421),.061,iron)
            for s in S: box(.081,.418*s,.512,.157,.137,.226,dark)
            section('Cart bed')
            with local(0,0,.598):slatbox(1.802,1.035,.611,wood)
            box(-.788,0,.322,.095,.082,.644,dark)
        if i==20:
            for x,y in rect(0,0,.592,.531):wheel(x,y,.084,.084,.051)
            box(0,0,.197,.756,.697,.084,ochre)
            with local(0,0,.238):drumcan(blue)
            for s in S:pipe((-.307,s*.285,.227),(-.508,s*.285,1.024),.026,ochre)
            pipe((-.508,-.302,1.024),(-.508,.302,1.024),.026,tyre)
    elif i==9:
        for s in S:
            path([(-.339,.28*s,.021),(.347,.28*s,.021),(0,.28*s,.466),(-.339,.28*s,.021)],.021,iron)
            disc(0,.231*s,.463,.342,.034,teal)
        disc(0,0,.463,.171,.626,iron)
        section('Hose and crank')
        for y in steps(12,.384):hoop((0,y,.463),.267,.017,green,(0,1,0))
        box(0,-.336,.535,.031,.036,.191,iron)
        disc(0,-.418,.619,.032,.181,dark)
    elif i==10:
        pts=[]
        for j in range(287):
            r=.064+j*.001
            a=j*TAU/26
            pts.append((r*cos(a),r*sin(a),.014))
        path(pts+[(.561,.27,.013),(.79,.164,.014)],.013,rope)
    elif i==11:
        for x in S:
            box(x*1.104,0,.174,.311,1.792,.348,stone)
            tube((x*1.104-.087,0,1.089),(x*1.104+.087,0,1.089),.857,.053,iron,32)
        section('Tank shell')
        pipe((-1.74,0,1.089),(1.74,0,1.089),.809,teal,32)
        for s in S:blob(1.712*s,0,1.089,.246,.803,.803,teal,20,10)
        drum(.586,0,1.841,.303,.231,iron)
        drum(.586,0,2.064,.335,.066,teal)
        path([(-1.177,0,1.81),(-1.177,0,2.159),(-.939,0,2.159)],.053,iron)
    elif i==12:
        legs(.975,.56,.653,.068,iron)
        shell(0,0,.641,1.186,.731,.267,.026,white)
        for x in S:
            path([(.348*x,.319,.867),(.348*x,.319,1.138),(.348*x,.076,1.138),(.348*x,.076,1.04)],.022,steel)
            hoop((.348*x,.318,1.17),.064,.012,red)
        drum(0,0,.662,.051,.008,iron,16)
    elif i in (13,14):
        if i==13:
            lathe(0,0,0,[(.126,0),(.181,.32),(.17,.32),(.116,.019)],steel)
            for z,r in [(.034,.134),(.268,.175),(.32,.182)]:hoop((0,0,z),r,.006,iron)
            bow(0,0,.274,.362,.259,.009,iron)
            box(0,0,.529,.129,.022,.031,dark)
        else:
            roll(0,0,0,.192,.341,teal)
            bow(0,0,.325,.314,.151,.019,teal)
            bow(-.181,0,.137,.061,.169,.023,teal)
            pipe((.122,0,.067),(.542,0,.428),.057,teal,14,.024)
            pipe((.521,0,.416),(.581,0,.462),.024,brass,16,.079)
    elif i in (15,16,17):
        drum(0,0,.183,.024,1.41,wood,12)
        section('Head')
        if i==15:
            for j in range(84):
                x=R(-.169,.169)
                y=R(-.04,.04)
                pipe((x,y,0),(x*.24,y*.56,R(.283,.348)),.014,vary(hay),5)
            for z in (.19,.227): box(0,0,z,.185,.059,.014,red)
        if i==16:
            box(0,0,.138,.661,.055,.056,iron)
            for x in steps(15,.621): pipe((x,0,.145),(x,-.036,.003),.009,iron)
            drum(0,0,.142,.031,.135,iron)
        if i==17:
            prism([(-.119,-.012,.311),(-.108,-.012,.065),(0,-.012,0),(.108,-.012,.065),(.119,-.012,.311)],(0,.026,0),iron)
            drum(0,0,.117,.032,.281,iron)
            bow(0,0,1.581,.229,.16,.017,teal)
            box(0,0,1.583,.237,.032,.041,teal)
    elif i==18:
        pipe((0,-.958,.434),(0,.958,.434),.079,iron)
        for s in S:
            wheel(0,.844*s,.434,.434,.215,tyre,8)
            disc(0,.851*s,.434,.265,.139,red)
            for x in range(6):
                a=x*TAU/6
                disc(.125*cos(a),.933*s,.434+.125*sin(a),.023,.048,steel,6)
    else:
        box(0,0,.092,1.02,.681,.184,green)
        boards(.103,0,.212,.773,.648,.061,6,wood)
        box(-.403,0,.614,.157,.197,1.119,green)
        disc(-.402,0,1.212,.273,.206,iron)
        disc(-.402,-.11,1.212,.229,.037,white)
        beam((-.402,-.141,1.212),(-.563,-.141,1.309),.017,red)
        for j in range(18):
            a=j*pi/12-.61
            disc(-.402+.193*cos(a),-.129,1.212+.193*sin(a),.011,.013,black,6)
