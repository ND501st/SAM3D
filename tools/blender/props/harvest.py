from kit import *
titles=['Round hay bale','Tied straw brick','Rye sheaf','Haycock','Wheat stook','Field drying rack','Beet hopper','Pumpkin patch','Grain spill','Tied feed sack','Seed sacks on skid','Maize drying screen','Manure heap','Compost bay','Cattle manger','Milk churn','Orchard hive','Field scarecrow','Farm barrow','Watering trough']
views={1:(53,18),4:(27,16),10:(25,21),13:(32,19),18:(24,14)}
def sheaf():
    for i in range(72):
        a=i*2.4
        l=R(.25,1)
        p=lambda r,h:(r*l*cos(a),r*l*sin(a),h)
        mid=p(.1,.49)
        pipe(p(.245,0),mid,.021,vary(hay),5)
        pipe(mid,p(.30,R(.9,1.22)),.02,vary(hay),5,.029)
    for j in range(4): hoop((0,0,.46+j*.017),.124,.011,dark)
def draw(i):
    if i==1:
        pipe((-.62,0,.695),(.62,0,.695),.695,hay,36)
        section('Twine and rolled ends')
        for x in steps(4,1.02): hoop((x,0,.695),.697,.009,rope,(1,0,0),36)
        for s in S:
            pts=[]
            for j in range(183):
                a=j*.315
                r=.025+.00355*j
                pts.append((s*.622,r*cos(a),.695+r*sin(a)))
            path(pts,.011,shade(hay,.57),5)
        for j in range(260):
            a=R(0,TAU)
            x=R(-.6,.6)
            pipe((x,.694*cos(a),.695+.694*sin(a)),(x+R(-.042,.042),.712*cos(a+.119),.695+.712*sin(a+.119)),.004,vary(hay,.38),4)
    elif i==2:
        for x in steps(14,.96):
            box(x,0,.205,.074,R(.49,.535),R(.382,.41),vary(hay))
        section('Binding')
        for x in S:
            for s in S:
                box(.31*x,.269*s,.206,.018,.012,.412,dark)
            box(.31*x,0,.409,.018,.55,.011,dark)
    elif i in (3,5):
        if i==3: sheaf()
        else:
            for j in range(5):
                section('Sheaf %d'%j)
                with local(.366*cos(TAU*j/5),.366*sin(TAU*j/5),0,72*j): sheaf()
            for z in (.52,.57): hoop((0,0,z),.487,.016,rope)
    elif i==4:
        drum(0,0,0,.054,2.75,dark)
        section('Straw skirts')
        for j in range(12):
            r=1.29*(1-(j/12)**1.55)
            drum(0,0,j*.201,r,.28,vary(hay,.09),23,r*.69)
            for a in range(48):
                with local(angle=7.5*a+R(-3,3)):
                    pipe((r*R(1,1.07),0,j*.201+.02),(r*.73,.035,j*.201+.27),.023,vary(hay,.36),5)
    elif i==6:
        for x in S:
            for s in S: beam((x*1.2,s*.59,0),(x*1.2,0,1.95),.094,dark)
        section('Hay rails')
        for j in range(5):
            for s in S: box(0,(.565-.125*j)*s,.26+j*.394,2.93,.082,.108,vary(wood))
    elif i==7:
        slatbox(1.29,.88,.74,pine,5)
        section('Sugar beet')
        box(0,0,.59,1.2,.79,.1,peat)
        for x in steps(7,1):
            for y in steps(5,.59):
                z=R(.691,.77)
                blob(x,y,z,.093,.083,.104,('earth','DFBF91'),7,5,.15)
                drum(x,y,z+.079,.032,.047,green,6)
    elif i==8:
        for j,(x,y,r) in enumerate([(-.27,.05,.26),(.21,.13,.221),(.11,-.23,.16),(.49,-.09,.122)]):
            section('Gourd %d'%j)
            for t in range(11):
                a=t*TAU/11
                blob(x+r*.62*cos(a),y+r*.62*sin(a),r*.76,r*.4,r*.4,r*.755,vary(('earth','FA902B')),9)
            pipe((x,y,r),(x+.042,y,r*1.85),r*.097,dark,8)
    elif i in (9,13):
        manure=i==13
        m=('earth','604331') if manure else ('earth','EAC77C')
        mound(0,0,1.58 if manure else .59,1.17 if manure else .48,.83 if manure else .18,m,.107 if manure else .018,260)
        if manure:
            section('Straw bedding')
            for j in range(110):
                a=R(0,TAU)
                r=R(.82,1.03)
                x,y=1.56*r*cos(a),1.18*r*sin(a)
                pipe((x,y,.051),(x+R(-.17,.17),y+.11,.01),.009,shade(hay,.58),4)
    elif i==10: sack(0,0,0)
    elif i==11:
        pallet()
        section('Bagged seed')
        for x in steps(3,.72):
            for y in S:
                with local(x,y*.18,.146,R(-5,5)):
                    blob(0,0,.15,.208,.194,.165,vary(canvas),12,8,.073)
                    hoop((0,0,.173),.2,.009,red)
    elif i==12:
        for s in S:
            box(.81*s,0,1,.09,.11,2,dark)
            box(.81*s,0,.055,.117,.81,.11,wood)
        for z in (.35,1.91): box(0,0,z,1.75,.083,.096,wood)
        section('Maize cobs')
        for x in steps(14,1.42):
            pipe((x,0,.31),(x,0,1.95),.006,rope)
            for z in steps(5,1.13):
                pipe((x,0,1+z),(x+.015,-.064,1.25+z),.055,vary(ochre,.29),9,.022)
    elif i==14:
        legs(1.51,1.13,1.1,.11,dark)
        for j in range(6):
            box(0,.643,.095+j*.171,1.64,.045,.138,vary(wood))
            for s in S: box(.83*s,0,.095+j*.171,.045,1.29,.138,vary(wood))
            if j<2: box(0,-.64,.095+j*.171,1.63,.048,.14,wood)
        section('Garden compost')
        mound(0,.015,.766,.534,.83,peat,.075)
    elif i==15:
        for x in S:
            for s in S: beam((x*.94,s*.47,0),(x*.94,-s*.58,1.29),.092,dark)
        shell(0,0,.27,2.31,.56,.24,.054,wood)
        section('Feeding rails')
        for s in S:
            box(0,s*.54,1.25,2.34,.088,.096,wood)
            for x in steps(13,2.23): beam((x,.21*s,.42),(x,.54*s,1.24),.046,vary(pine))
    elif i==16:
        lathe(0,0,0,[(.16,0),(.17,.039),(.17,.405),(.158,.437),(.106,.506),(.106,.551),(.13,.568),(.13,.583)],steel,28)
        section('Lid and handles')
        for h in (.036,.094,.412): hoop((0,0,h),.169,.008,iron)
        drum(0,0,.584,.12,.019,iron,24,.09)
        bow(0,0,.594,.111,.051,.011,steel)
        for s in S:
            bow(s*.173,0,.403,.153,.061,.012,iron)
            pipe((s*.148,0,.357),(s*.249,0,.403),.012,iron)
    elif i==17:
        legs(.54,.505,.316,.068,dark)
        for j,m in enumerate([teal,pine,white]):
            z=.342+.184*j
            box(0,0,z,.63,.56,.181,m)
            box(0,-.287,z,.202,.021,.03,black)
            box(0,-.332,z-.033,.31,.113,.021,wood)
        section('Roof')
        box(0,0,.81,.713,.648,.079,iron)
        box(0,0,.85,.728,.66,.012,steel)
    elif i==18:
        box(0,0,1.075,.07,.08,2.15,dark)
        box(0,0,1.65,1.78,.074,.061,wood)
        section('Work coat')
        lathe(0,0,.911,[(.31,0),(.194,.31),(.23,.69),(.086,.853)],('sacking','52686F'),11)
        for s in S:
            pipe((0,0,1.63),(s*.717,0,1.598),.14,('sacking','52686F'),10,.092)
            for j in range(12): pipe((s*.645,0,1.6),(s*R(.79,.927),R(-.09,.09),R(1.49,1.72)),.014,hay,5)
        blob(0,0,1.888,.179,.151,.211,rope,14)
        for s in S: disc(.059*s,-.144,1.919,.02,.018,black,10)
        drum(0,0,2.01,.311,.032,hay,24)
        drum(0,0,2.04,.186,.141,hay,24,.131)
    elif i==19:
        wheel(-.47,0,.183,.183)
        pipe((-.47,-.167,.183),(-.47,.167,.183),.023,iron)
        for s in S:
            beam((-.53,.123*s,.18),(.918,s*.312,.597),.047,teal)
            beam((.33,s*.215,.013),(.33,s*.215,.45),.039,iron)
            pipe((.81,.30*s,.564),(1.06,.32*s,.644),.038,tyre)
        section('Tray')
        shell(0,0,.409,.94,.604,.27,.019,teal)
        for s in S: box(0,.296*s,.681,.953,.023,.024,iron)
    else:
        shell(0,0,.1,2.31,.82,.591,.082,stone)
        for s in S: box(.84*s,0,.053,.223,.74,.106,stone)
        section('Float and water')
        box(0,0,.54,2.15,.657,.021,('china','63837A'))
        path([(.98,0,.21),(.98,0,.817),(.74,0,.817),(.74,0,.678)],.026,iron)
        blob(.632,0,.582,.097,.077,.064,brass)
