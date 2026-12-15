"""Village houses, small public buildings and landmarks."""
from architecture import *
from expansion import register

village = register('village')


@village('Orchard cottage','vrbice','house')
def orchard():
    z = wing(10.7,6.7,'sds',lime,green,umber_tile,side='ss',rise=3.02,stacks=1)
    canopy(0,-3.35,2.99,2.51,1.37,green,2)
    for j in (-1,1):
        with local(j*5.35,0,angle=j*90):
            crest(0,0,z+1.42,.391,green)
            for x in (-.81,.81):
                box(x,-.035,z+.77,.208,.081,.54,shadow)


@village('Reed cutter’s house','horka','house',42)
def riverside():
    z = wing(13.85,5.38,'aasd',sky,ivory,slate,side='a',base=.684,rise=2.89,stacks=2)
    canopy(4.92,-2.69,z-.315,3.82,2.21,umber,2)
    with local(-4.571,-3.926,angle=90):
        wing(3.04,4.034,'d',umber,blue,slate,side='a',back='-',base=.15,h=2.43,rise=1.19)


@village('Twin gable house','lazne','house',26)
def twin_gable():
    for i in (-1,1):
        with local(i*3.451,0,angle=90):
            z = wing(12+i*1.07,6.847,'asaa',sand,green,tile,side='sa' if i<0 else 'da',
                     h=3.04+.123*i,rise=2.68,stacks=1,spouts=False)
        with local(i*3.451,-(12+i*1.07)/2):
            sash(0,z+.413,.81,1.092,2,3,green,False)
            casing(0,z+.413,.81,1.092)
            box(0,-.06,z-.112,6.904,.17,.18,lime)


@village('Hillside press house','polany',None,46)
def press_house():
    z = wing(9,6.9,'aGa/sss',cream,wood,tile,side='hh/aa',h=[3.31,2.979],base=.105,rise=3.24)
    section('Cellar stonework')
    for x,y,a,b in sides(9,6.9):
        with local(x,y,angle=a):
            for u in (-b/2+.213,b/2-.213):
                box(u,-.105,1.72,.53,.259,3.44,rock)
            box(0,-.11,3.39,b+.22,.25,.253,rock)
    dormers(9,6.9,z,3.24,1,tile,wood)
    with local(4.49,0,angle=90):
        pipe((0,-.151,z+1.171),(0,.03,z+1.171),.521,wood,18)
        pipe((0,-.176,z+1.171),(0,-.131,z+1.171),.416,shadow,18)


@village('Garden bungalow','lazne','house')
def bungalow():
    wing(14,8.3,'wdww',moss,wood,umber_tile,form='hip',h=3.08,side='wa',rise=2.52,stacks=1)
    canopy(-1.75,-4.15,3.057,3.155,1.744,ivory,2)
    for x in (-5.25,1.75,5.25):
        box(x,-4.247,.731,2.763,.149,.578,ochre)
        for i in (-1,0,1):
            crest(x+i*.68,-4.32,.73,.235,ivory)


@village('Veranda house','dubnik','house',28)
def sunroom():
    wing(12.3,9.23,'a--s',rose,ivory,tile,form='hip',h=3.46,rise=3.273,stacks=2)
    with local(0,-5.491):
        wing(6.27,2.061,'pdpp',cream,green,verdigris,side='p',back='-',form='flat',h=2.64,base=.29)
    canopy(-.78,-6.521,2.643,1.721,.78,green)


@village('Cross-wing villa','horka','house',38)
def field_villa():
    z = wing(15.16,7.93,'--ds',butter,green,slate,side='sa',rise=3.097,stacks=1)
    with local(-4.21,-5.137,angle=90):
        wing(5.119,6.689,'a',butter,green,slate,side='ff',back='a',h=3.93,rise=3.1)
    with local(-4.21,-7.697):
        arch(0,z+1.329,.532,.161)
        box(0,-.078,z+1.079,1.068,.184,.5,glass)
    canopy(3.51,-3.972,z-.338,7.632,2.68,slate,4)


@village('Railway duplex','vrbice','house')
def railway_duplex():
    z = wing(18.831,7.33,'saddas',rock,indigo,tile,side='aa',rise=2.96,stacks=2)
    box(0,-3.741,1.793,.216,.184,3.512,brick)
    canopy(0,-3.665,z-.565,6.261,1.648,iron,3)
    dormers(18.831,7.33,z,2.96,2,tile,indigo)


@village('Village school','polany',None,26)
def school():
    wing(25.62,9.08,'www-www',butter,wood,tile,side='aa',form='hip',h=4.09,stacks=2)
    with local(0,-5.18,angle=90):
        wing(3.91,4.669,'a',cream,teal,tile,side='D',back='a',h=4.802,rise=1.965)
    dial(0,-7.158,4.359,.603)
    sign('ISKOLA',0,-7.158,3.344,.425,teal)


@village('Village post office','lazne')
def post_office():
    wing(11.63,7.741,'pdp',cream,bottle,slate,form='hip',side='aa',h=3.66,stacks=1)
    sign('POSTA',0,-3.882,3.434,.463,wine)
    for x in (-3.877,3.877):
        awning_at(x,-3.88,3.284,3.35)
    with local(1.482,-4.204):
        box(0,0,1.47,.544,.34,.84,red)
        box(0,-.178,1.661,.39,.035,.063,shadow)
        box(0,0,1.92,.611,.401,.113,red)


def awning_at(x,y,z,w):
    with local(x,y):
        awning(0,z,w)


@village('Wayside chapel','dubnik',None,54,15)
def chapel():
    z = wing(11.74,6.25,'fff',lime,wood,tile,side='D',h=5.272,rise=3.371,back='fff',style='classic')
    with local(5.89,0,angle=90):
        arch(0,2.884,.97,.193)
        crest(0,-.046,5.168,.481,red)
    with local(3.873,0):
        box(0,0,8.68,2.323,2.323,2.972,lime)
        for x,y,a,w in sides(2.323,2.323):
            with local(x,y,angle=a):
                box(0,-.036,9.062,.865,.1,1.094,shadow)
                arch(0,9.611,.435,.094,ochre)
                for j in range(6):
                    box(0,-.127,8.591+.153*j,.88,.154,.081,wood)
        box(0,0,10.23,2.47,2.47,.161,cream)
        with local(angle=45):
            drum(0,0,10.31,1.915,3.741,verdigris,4,.078)
        drum(0,0,13.94,.049,1.1,iron)
        box(0,0,14.699,.087,.78,.071,iron)


@village('Volunteer fire hall','horka',None,37,15)
def fire_hall():
    wing(14.6,9.04,'GGG',cream,red,steel,h=4.764,side='hh',base=.02,rise=1.719,style='works')
    with local(-9.128,.721):
        wing(4.18,4.89,'d/h/v',ochre,red,form='flat',h=[3.37,4.39,4.012],side='v',back='v')
        z=12.283
        box(0,0,z+.139,5.064,5.76,.172,iron)
        for x,y,a,w in sides(4.955,5.667):
            with local(x,y,angle=a):
                railing((-w/2,0),(w/2,0),z+.228,mat=red,ends=a%180==0)
        ladder(-2.365,0,.21,12.341,iron)


@village('Village inn','vrbice')
def inn():
    z = wing(17.621,9.445,'ssdss',lime,wood,tile,side='aa',h=3.524,rise=3.738,stacks=2)
    canopy(0,-4.72,3.425,17.831,2.61,umber,6,.482)
    dormers(17.621,9.445,z,3.738,3,tile,wood)
    sign('CSARDA',0,-7.371,2.722,.368,wine)
    for i in (-1,1):
        for k in range(2):
            x = i*(3.51+k*3.49)
            box(x,-7.16,.524,3.29,.154,1.048,cedar)
            box(x,-7.16,1.084,3.32,.213,.096,green)


@village('Community hall','dubnik')
def meeting_house():
    wing(22.7,12.331,'ff--ff',rose,ivory,slate,side='fff',back='aaaaaa',h=5.19,form='hip',style='classic')
    with local(0,-7.581):
        wing(7.416,3.196,'aDa',cream,green,form='flat',side='a',back='-',h=3.5)
        canopy(0,-1.598,3.433,7.82,1.707,green,4)
    crest(0,-6.185,4.764,.622,cream)


@village('Branch-line halt','polany')
def halt():
    z=wing(15.45,6.43,'adDaa',ochre,teal,tile,side='aa',back='aaDaa',h=3.82,rise=2.536,stacks=1)
    canopy(0,-3.219,z-.576,16.827,3.024,steel,6,.259)
    sign('POLANY',0,-6.255,z-.888,.401,indigo)
    with local(9.324,0):
        wing(3.276,5.182,'G',umber,wood,steel,h=2.951,side='-',back='G',base=.134,rise=1.157)


@village('Watermill','horka',None,48)
def millwheel():
    wing(12.063,8.742,'aDa/sss',rock,wood,umber_tile,h=[3.53,3.042],side='--/aa',rise=3.117,stacks=1)
    with local(6.126,.32,3.253,angle=90):
        section('Water wheel')
        pipe((0,-1.893,0),(0,.171,0),.284,iron)
        for j in range(28):
            def radial(i,r,y):
                a=TAU*i/28
                return r*math.cos(a),y,r*math.sin(a)
            for y in (-.324,-1.617):
                beam(radial(j,2.818,y),radial(j+1,2.818,y),.214,wood)
                if j%2==0:
                    beam((0,y,0),radial(j,2.808,y),.146,wood)
            beam(radial(j,2.889,-.218),radial(j,2.889,-1.731),.321,umber,.222)
        pipe((0,-1.773,0),(0,-1.572,0),.568,iron,16)


@village('Parish almshouse','vrbice')
def almshouse():
    wing(23.61,6.516,'adadada',sand,green,slate,side='a',form='hip',h=3.189,stacks=3)
    canopy(0,-3.26,3.184,23.872,1.86,slate,8,.346)
    for j in range(8):
        u=(j-3.5)*3.351
        box(u,-4.999,1.361,.261,.26,2.719,cream)
        box(u,-4.999,.29,.407,.421,.572,rock)
