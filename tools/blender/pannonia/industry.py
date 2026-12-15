"""Civil industrial architecture, rail, port, processing and utilities."""
from architecture import *
from agriculture import shelter
from expansion import register

industrial=register('industrial')


def stackyard(x,y,h,r,stripes=False):
    section('Chimney')
    with local(x,y):
        drum(0,0,0,r*1.27,h*.109,rock,20)
        drum(0,0,h*.108,r,h*.89,brick,24,.56*r)
        for j in range(10):
            t=j*.098
            drum(0,0,h*(.109+.89*t),r*(1.031-.44*t),.103,iron,24)
        if stripes:
            for j in range(3):
                t=.605+.133*j
                drum(0,0,h*(.109+.89*t),r*(1.015-.44*t),.051*h,ivory,24,r*(.991-.44*t))
        drum(0,0,h-.177,r*.669,.252,iron,24)
        drum(0,0,h+.07,r*.514,.013,shadow,24)


def tank(x,y,r,h,paint=tin):
    section('Process tanks')
    drum(x,y,0,r+.264,.476,grey,32)
    drum(x,y,.463,r,h-.451,paint,32)
    drum(x,y,h,r+.119,.593,paint,32,r*.148)
    for j in range(6):
        drum(x,y,.479+(h-.484)*j/5,r+.039,.082,iron,32)
    drum(x,y,h+.55,.277,.259,iron,16)


def dock(width,y,z):
    section('Loading platform')
    box(0,y-1.718,z/2,width,3.56,z,grey)
    box(0,y-3.47,z-.084,width+.067,.218,.164,chalk)
    for j in range(round(width/2)):
        x=(j-(round(width/2)-1)/2)*2
        box(x,y-3.613,z-.234,.22,.193,.426,iron)
    with local(width*.384,y-3.565):
        stair(0,z,1.696,round(z/.167))


@industrial('Riverside sawmill','dravec',angle=38)
def sawmill():
    z=wing(19.415,11.53,'GiiiG',cedar,green,zinc,h=4.61,base=.132,style='works',
           back='iiiii',side='GG',rise=3.19)
    with local(-15,0):
        shelter(10.671,9.943,4.24,3,wood,steel,umber)
        section('Sawn timber')
        for k in range(10):
            for i in range(5):
                box(-.731,(i-2)*1.149,.27+k*.22,7.849,1.119,.184,cedar)
        for j in range(4):
            pipe((-4.587,-3.381,.393+j*.472),(3.214,-3.381,.393+j*.472),.233,wood,12)
    stackyard(7.91,6.726,16.485,.841)
    canopy(0,-5.816,z-.767,11.485,2.818,wood,4)


@industrial('Brick kiln','belozem',angle=32,elevation=13)
def kiln():
    wing(27.36,12.217,'ffffffff',brick,iron,tile,h=4.64,base=.139,side='fff',
         back='ffffffff',style='works',rise=2.718,spouts=False)
    stackyard(1.38,.15,27.982,1.792)
    for j in range(8):
        x=(j-3.5)*3.42
        box(x,-6.221,1.251,1.78,.145,2.34,iron)
        for s in (-1,1):
            box(x,-6.318,1.28+s*.662,1.81,.077,.09,coal)


@industrial('Glassworks furnace hall','csepely_works',part='industrial',angle=35)
def glassworks():
    z=wing(29.76,14.718,'iiGiii/iiiiii',brick,iron,steel,style='works',h=[5.821,4.024],
           side='iii',base=.09,rise=3.877)
    with local(0,0,z+2.818):
        wing(24.61,4.428,'vvvvvv',steel,iron,zinc,h=2.761,base=0,style='plain',
             side='v',back='vvvvvv',rise=.755)
    for j in range(4):
        stackyard(17.163,4.651-j*3.006,19.127,1.047,True)
        pipe((17.163,4.651-j*3.006,4.5),(14.1,4.651-j*3.006,4.5),.608,iron,16)


@industrial('Municipal water tower','kesmark',angle=31,elevation=13)
def water_tower():
    section('Pump chamber')
    drum(0,0,0,4.936,.683,grey,32)
    drum(0,0,.679,2.327,24.346,pearl,24)
    with local(y=-2.348):
        door(0,.667,1.437,2.55,teal,False,False)
        stair(0,.667,1.84,4)
    for j in range(8):
        with local(angle=45*j+22.5):
            box(0,-4.047,12.415,.723,.779,24.309,pearl)
            for k in range(4):
                beam((0,-4.061,.889+k*5.676),(2.862,-2.856,6.581+k*5.676),.227,grey)
    for k in range(4):
        drum(0,0,5.933+k*5.757,4.383,.374,grey,16)
        for j in range(4):
            with local(angle=j*90):
                with local(y=-2.334):
                    sash(0,3.023+5.692*k,.883,1.962,2,3,teal,False)
    section('Tank and service crown')
    drum(0,0,23.263,3.897,5.977,grey,40,8.862)
    drum(0,0,29.027,8.868,6.81,pearl,40)
    for z in (29.23,33.816,35.491):
        drum(0,0,z,9.029,.338,blue,40)
    for j in range(40):
        with local(angle=9*j+4.5):
            box(0,-8.942,32.461,.142,.17,6.428,grey)
            box(0,-8.856,34.792,1.024,.181,.821,glass)
    drum(0,0,35.824,9.133,1.963,tin,40,1.694)
    drum(0,0,37.726,1.583,1.412,blue,24)
    drum(0,0,39.117,1.836,.438,iron,24,.413)


@industrial('Flour mill','mezovar',angle=29)
def flour_mill():
    z=wing(19.439,12.211,'aDGaa/aaaaa/aaaaa/fffff',butter,wood,tile,h=[4.361,3.558,3.558,4.414],
           side='aaa',back='aaaaa',style='works',rise=3.79)
    dormers(19.439,12.211,z,3.79,4,tile,wood)
    for j in range(4):
        x=11.672+(j%2)*3.813
        y=(j//2-.5)*4.105
        tank(x,y,1.897,13.527,pearl)
    box(13.624,0,14.457,7.621,7.943,.854,grey)
    with local(13.735,0,14.84):
        wing(7.416,3.528,'iii',sand,green,zinc,h=2.628,base=0,side='a',back='iii',style='works',rise=.827)
    canopy(0,-6.125,3.971,12.247,2.256,steel,2)


@industrial('Rail cold store','capital_port',part='industrial')
def cold_store():
    z=wing(32.146,19.421,'G-G-G',zinc,indigo,form='flat',h=5.232,base=1.081,plinth=grey,
           side='-vv-',back='G-G-G',style='works')
    dock(32.341,-9.72,1.081)
    canopy(0,-9.725,5.987,33.675,4.137,blue,6)
    for j in range(3):
        sign(str(1+j),10.715*(j-1),-13.888,5.727,.617,indigo)
        with local((j-1)*8.78,2.465,z+.224):
            box(0,0,1.117,5.376,6.402,2.217,grey)
            for s in (-1,1):
                drum(0,1.464*s,2.198,1.319,.28,iron,20)
                for k in range(6):
                    box(0,1.464*s+(k-2.5)*.294,2.518,1.982,.075,.089,tin)


@industrial('Quayside warehouse','capital_port',part='industrial',angle=40)
def wharf():
    z=wing(35.681,13.046,'GiiGiiG/fffffff',brick,green,slate,h=[4.491,4.631],
           base=1.139,side='iii',back='iiiiiii',style='works',rise=4.716)
    dock(36.09,-6.564,1.139)
    dormers(35.681,13.046,z,4.716,5,slate,green)
    for x in (-15.292,0,15.292):
        with local(x,-6.563):
            box(0,-1.831,9.932,.331,4.054,.26,iron)
            for s in (-1,1):
                beam((s*.811,0,8.211),(0,-3.16,9.814),.134,iron)
            drum(0,-3.619,6.11,.045,3.856,iron,8)
            box(0,-3.619,6.074,.363,.412,.378,brass)


@industrial('Vehicle assembly bays','vehicle_works',part='industrial',angle=38)
def vehicle_hall():
    z=wing(27.747,37.211,'iGGi',pearl,blue,form='flat',h=7.334,base=.074,side='iiiiiiii',
           back='iGGi',style='works')
    vault(27.924,37.223,z+.46,5.396,steel,glass,iron)
    with local(16.946,-3.576):
        wing(6.243,30.038,'D/aa',brick,ivory,form='flat',h=3.354,side='aaaaaaa',style='modern')
    for i in (0,1):
        sign(str(i+1),(-.5+i)*6.939,-18.685,7.751,.851,blue)


@industrial('Heavy press shop','vehicle_works',part='industrial',angle=35)
def press_shop():
    wing(17.341,30.971,'iGi/iii',steel,iron,zinc,base=.075,h=[7.673,4.326],side='iiiiii',
         back='iGi',style='works',rise=2.853)
    for s in (-1,1):
        with local(13.786*s,0):
            wing(10.368,30.849,'iG',brick,green,steel,h=6.932,side='iiiiiii',base=.2,
                 back='ii',rise=1.617,style='works')
        for i in range(4):
            vent(s*13.786,(i-1.5)*7.911,8.335,.831)


@industrial('Weaving sheds','saldanj',part='industrial',angle=32)
def weaving():
    for j in range(4):
        with local((j-1.5)*8.148,0,angle=90):
            wing(27.132,8.019,'iiiiii',brick,teal,slate,h=4.812,side='iG' if j==1 else 'ii',
                 base=.122,back='iiiiii',style='works',rise=3.097)
        with local((j-1.5)*8.148,-13.611):
            arch(0,5.371,.986,.173)
    stackyard(-13.423,11.322,21.62,1.311)


@industrial('Hydroelectric turbine hall','rava_dam',angle=37)
def hydro():
    z=wing(35.681,18.051,'TTTTTT',rock,teal,form='flat',h=12.05,side='TGT',back='TTTTTT',
           style='works',base=.16)
    for i in range(7):
        x=(i-3)*5.853
        box(x,-9.289,6.053,.64,.776,12.106,grey)
        box(x,-9.552,.761,1.013,1.382,1.522,rock)
    for i in range(3):
        x=(i-1)*11.831
        pipe((x,-9.192,2.428),(x,-14.544,2.428),2.086,tin,24)
        for k in range(4):
            y=-14.79+k*1.567
            pipe((x,y,2.428),(x,y+.286,2.428),2.231,iron,24)
        pipe((x,-14.817,2.428),(x,-14.794,2.428),1.871,shadow,24)
    attic(-8.46,.143,z+.224,14.329,6.349)
    ladder(16.148,-9.391,.23,13.573,iron)


@industrial('Coal screening plant','kesmark_sugar',angle=39)
def screening():
    with local(-7.345,0):
        shelter(11.43,10.131,6.362,3,iron,None,None)
        with local(z=6.29):
            wing(11.521,10.271,'ii/vv',steel,iron,zinc,h=3.71,base=.233,
                 side='ii',back='ii',style='works',rise=2.156)
        for s in (-1,1):
            drum(2.841*s,0,1.921,.426,4.454,iron,12,2.651)
    section('Covered conveyor')
    beam((-2,0,10.39),(17.092,0,1.914),3.061,steel,2.663)
    for s in (-1,1):
        for k in range(11):
            box(-1.494+k*1.772,s*1.568,10.164-.788*k,.137,.129,2.626,iron)
        for h in (-1,1):
            beam((-2,1.562*s,10.39+h*1.322),(17.089,s*1.562,1.917+h*1.322),.158,iron)
        for x in (3.296,10.554):
            h=9.756-.442*x
            box(x,1.281*s,h/2,.217,.21,h,iron)
            box(x,1.281*s,.299,.701,.697,.598,grey)
    with local(17.038,0):
        wing(4.724,5.25,'G',grey,green,steel,h=3.24,base=.082,side='a',back='G',style='works',rise=1.144)


@industrial('Water filtration house','dravec')
def filter_house():
    z=wing(21.357,10.917,'ifDfi',sand,teal,tile,h=5.583,side='ff',back='fffff',
           style='classic',rise=3.37,form='hip')
    for j in (-1,1):
        tank(j*13.871,1.13,3.121,5.387,verdigris)
        pipe((j*13.871,1.081,5.523),(j*13.871,1.081,7.472),.169,iron)
        pipe((j*13.871,1.081,7.392),(j*8.346,1.081,7.392),.171,iron)
        ladder(j*13.871,-2.273,.18,6.31,tin)


@industrial('Iron foundry','csepely_works',angle=36)
def foundry():
    wing(32.523,16.533,'iGiiGi',brick,green,steel,base=.132,h=7.016,side='iii',back='iiiiii',
         style='works',rise=4.313)
    with local(0,0,10.018):
        wing(28.526,6.137,'vvvvvvv',iron,rust,steel,h=3.269,base=.043,
             side='vv',back='vvvvvvv',style='plain',rise=1.49)
    for i in range(2):
        stackyard(-12.611+i*6.713,8.72,27.021-2.661*i,1.497,True)
    for j in range(6):
        vent((j-2.5)*4.856,0,14.112,.637)


@industrial('Blending house','chemical_works',angle=35)
def blending():
    with local(-5.431,0):
        wing(14.484,12.773,'iGi/iii/vvv',pearl,blue,form='flat',h=[4.291,3.782,3.044],side='iii',
             back='iii',base=.157,style='works')
    for j in range(3):
        x=4.016+3.991*j
        tank(x,1.541,1.838,11.741,ivory)
        drum(x,1.541,9.56,1.918,.663,blue,32)
        pipe((x,-.205,7.517),(x,-2.911,7.517),.19,iron)
        drum(x,-2.831,1.039,.189,6.567,iron)
    for j in range(3):
        pipe((1.723,-3.349,1.074+.49*j),(12.176,-3.349,1.074+.49*j),.176,tin)
    box(6.523,-1.374,6.603,10.852,1.831,.25,iron)
    railing((1.573,-2.241),(11.894,-2.241),6.721,mat=brass)
    for x in (3.367,7.201,11.176):
        box(x,-1.655,3.272,.148,.164,6.544,iron)
    ladder(11.563,-2.511,.096,7.664,brass)


@industrial('Weighbridge office','capital_port',angle=41)
def weighbridge():
    wing(7.36,5.678,'pd',brick,teal,zinc,h=3.174,base=.437,side='pp',form='hip',rise=1.774)
    canopy(0,-2.868,3.272,8.523,1.498,teal,0)
    with local(0,-6.551):
        box(0,0,.186,16.467,4.136,.372,grey)
        box(0,0,.381,15.348,3.831,.094,iron)
        for i in range(18):
            box((i-8.5)*.838,0,.431,.797,3.796,.067,grey)
        for s in (-1,1):
            railing((-7.911,2.004*s),(7.911,2.004*s),.365,.782,2.543,brass)
            with local(s*8.178,0,angle=s*90):
                prism([(-2.068,-3.752,.061),(2.068,-3.752,.061),(2.068,0,.41),
                       (-2.068,0,.41)],(0,0,-.061),grey)


@industrial('Rail repair hall','nv_station',part='industrial',angle=41)
def repair_hall():
    wing(22.541,38.238,'GGG',brick,indigo,zinc,h=7.464,base=.033,side='ffffffff',back='GGG',
         rise=4.536,style='works')
    with local(0,0,10.06):
        wing(8.12,36.312,'ii',steel,iron,zinc,h=2.913,base=.102,side='iiiiiiii',back='ii',
             style='plain',rise=1.446)
    for x in (-7.516,0,7.516):
        for s in (-1,1):
            box(x+.73*s,-20.813,.062,.13,3.647,.124,iron)
        for j in range(5):
            box(x,-19.536-.68*j,.022,2.563,.237,.044,wood)


@industrial('Spinning mill','kesmark_sugar',angle=31)
def spinning_mill():
    wing(34.75,14.11,'ffDfDff/fffffff/fffffff',brick,iron,slate,h=4.268,base=.309,
         side='fff',back='fffffff',rise=3.171,style='classic')
    with local(-14.16,-6.557):
        z=wing(6.69,7.631,'D/t/t/ff',brick,bottle,form='flat',h=4.271,side='a',back='-',style='classic')
        cupola(0,0,z+.356,5.732,True,sand)
    for j in range(4):
        vent(-7.841+j*6.669,0,15.936,.474)
    stackyard(13.033,6.783,25.42,1.173)
