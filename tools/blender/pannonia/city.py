"""City residential, commercial, institutional and transport architecture."""
from architecture import *
from expansion import register

city = register('city')


def slab(width,depth,schedule,side,material,trim,entry):
    hs=[3.35]+[2.81]*schedule.count('/')
    z=wing(width,depth,schedule,material,trim,form='flat',h=hs,side=side,style='modern',
           back='w'*int(width/4.1),plinth=grey)
    canopy(entry,-depth/2-.04,3.162,4.831,2.173,trim,2,.04)
    attic(entry,-1.272,z+.217,4.186,4.01)
    for i in (-1,1):
        vent(.329*width*i,depth*.306,z+.18)
    return z


@city('Ten-storey tower','capital','flats',31,16)
def tower_flats():
    z=slab(19.87,15.12,'wwDww'+'/BwTwB'*9,'awa',pearl,teal,0)
    for s in (-1,1):
        box(s*1.973,-7.649,z/2,.311,.27,z,grey)
        with local(s*9.945,0,angle=90*s):
            for x in (-5.143,5.143):
                box(x,-.122,z/2,3.665,.212,z,('cast','bf7750'))
    box(0,1.462,z+1.511,6.206,3.111,2.661,teal)
    box(0,1.462,z+2.92,6.601,3.524,.201,tin)


@city('Gallery access flats','novo_varosd','flats',27)
def walkway():
    z=slab(32.06,10.49,'awdawdaa'+'/awdawdaa'*3,'aa',sand,indigo,-6.011)
    section('Open galleries')
    for k in range(3):
        level=3.67+k*2.81
        box(0,-6.107,level,32.46,1.904,.156,grey)
        railing((-16.136,-6.993),(16.136,-6.993),level+.06,mat=indigo)
        for s in (-1,1):
            railing((s*16.136,-6.993),(s*16.136,-5.29),level+.06,mat=indigo,ends=False)
    for j in range(9):
        box(4*(j-4),-6.969,z/2,.159,.164,z,pearl)
    with local(1.48,-6.707):
        wing(3.697,3.655,'d/t/t/t',brick,ivory,form='flat',h=[3.35,2.81,2.81,3.27],
             back='-',side='h',style='plain',plinth=grey)


@city('Stepped workers’ flats','novo_varosd','flats',36)
def terrace_flats():
    for i in range(3):
        with local((i-1)*11.918,(i-1)*1.815):
            slab(11.866,10.674,'wDw'+'/BtB'*(3+i),'aa',(pearl,sand,moss)[i],(wine,teal,blue)[i],0)


@city('Boulevard tenement','capital','flats',28)
def tenement():
    z=wing(24,11.68,'fpDpf/ababa/aabaa/aaaaa',ochre,green,slate,side='aaa',
           style='classic',h=[4.45,3.73,3.684,3.365],form='hip',rise=4.253,stacks=2)
    dormers(24,11.68,z,4.253,4,slate,green)
    for i in range(6):
        box((i-2.5)*4.687,-5.972,9.954,.301,.245,10.731,cream)


@city('Courtyard apartments','capital','flats',39)
def courtyard():
    wing(23.25,9.539,'ppGpp/aaaba/abaaa',rose,wood,tile,side='aa',form='hip',
         h=[4.021,3.196,3.183],style='classic',stacks=2)
    for s in (-1,1):
        with local(s*7.681,12.222,angle=90):
            wing(15.22,7.819,'adaaa/aabaa/aaaaa',cream,wood,tile,side='aa',
                 h=3.203,rise=2.632,stacks=1)
    awnings([-9.3,-4.65,4.65,9.3],-4.785,3.692,4.192)


@city('Student residence','novo_varosd','flats',30)
def dormitory():
    z=slab(37.452,12.82,'wwwwDwwww'+'/wwwwTwwww'*5,'ht',grey,ivory,0)
    for j in range(10):
        u=(j-4.5)*4.113
        box(u,-6.679,z/2,.321,.573,z,brick)
    for i in range(5):
        box(0,-6.538,3.56+2.81*i,37.39,.226,.44,teal)
    with local(-14.173,-9.569):
        wing(9.016,6.824,'ppD',brick,ivory,form='flat',side='pp',h=3.581,back='-',style='modern')


@city('District hospital','nv_hospital',angle=29)
def hospital():
    z=slab(46.19,13.042,'wwwwwDwwwww'+'/wwwwwtwwwww'*5,'www',pearl,bottle,0)
    with local(0,-9.961):
        wing(17.334,7.759,'ppDpp/wwwww',moss,ivory,form='flat',h=3.528,
             side='ww',style='modern',back='-')
    canopy(0,-13.881,3.341,10.387,4.681,teal,4,.039)
    with local(0,-6.76,z-2.348):
        box(0,0,0,4.136,.383,4.143,chalk)
        box(0,-.242,0,1.059,.161,3.091,red)
        box(0,-.257,0,3.091,.177,1.059,red)


@city('District council','nv_district_hall',angle=29)
def district_office():
    z=wing(32.871,13.632,'TTTDDTTT/wwwwwwww/wwwwwwww/wwwwwwww',pearl,iron,form='flat',
           side='www',style='modern',h=[4.921,3.498,3.498,3.498],plinth=grey)
    for i in range(9):
        x=(i-4)*4.037
        box(x,-7.068,z*.5,.349,.541,z,rock)
        box(x,-7.131,.43,.566,.613,.86,grey)
    canopy(0,-7.261,4.393,13.26,4.073,grey,4,.012)
    attic(5.03,0,z+.23,11.04,6)
    for x in (-3.,0,3.):
        drum(x,-5.982,z+.21,.052,5.29,iron)


@city('Main railway concourse','nv_station',angle=27)
def terminus():
    z=wing(19.716,24.64,'fDDDf',brick,teal,form='flat',side='fffff',h=8.21,style='classic')
    vault(19.84,24.725,z+.39,6.023,verdigris)
    for s in (-1,1):
        with local(s*15.868,-4.869):
            wing(12.191,15.259,'fDf/aaa',sand,teal,slate,side='ffff/aaaa',style='classic',
                 h=[4.875,3.676],rise=3.633)
    canopy(0,-12.347,4.191,20.283,4.479,iron,6,.103)
    dial(0,-12.526,z+2.981,1.637)
    sign('NOVO',0,-16.832,3.988,.81,indigo)


@city('City playhouse','capital',angle=33)
def playhouse():
    z=wing(26.948,20.731,'ffDDDff/fffffff',sand,wine,slate,h=[5.243,5.11],side='fffff',
           form='hip',style='classic',rise=4.238)
    colonnade(0,-10.429,10.439,21.163,4.438,6)
    with local(0,11.851):
        wing(19.327,10.213,'----/----/vvvv',brick,iron,form='flat',
             h=[6.636,6.193,4.544],back='GdG/aaa/vvv',side='hh',style='works')
    with local(y=-10.376):
        for x in (-10.52,10.52):
            lamp(x,4.51)


@city('Municipal bathhouse','capital',angle=36)
def thermal_baths():
    wing(28.428,12.873,'fffDfff',butter,teal,tile,h=6.072,side='fff',back='fffffff',
         form='hip',style='classic',rise=3.634)
    with local(0,-6.961):
        z=wing(8.762,8.92,'fDf',cream,teal,form='flat',h=7.473,style='classic',
               side='ff',back='-')
        for i in range(10):
            a,b=math.pi*i/20,math.pi*(i+1)/20
            drum(0,0,z+.498+3.893*math.sin(a),4.419*math.cos(a),
                 3.893*(math.sin(b)-math.sin(a)),verdigris,28,max(.066,4.419*math.cos(b)))
        cupola(0,0,z+4.246,1.723,False)
        sign('FURDO',0,-4.484,4.041,.635,bottle)


@city('Indoor swimming hall','novo_varosd',angle=38)
def pool():
    z=wing(24.712,36.034,'TTDDTT',pearl,blue,form='flat',side='TTTTTTTTT',h=5.894,style='modern')
    vault(24.879,36.147,z+.38,4.982,zinc,fog,blue)
    with local(0,-20.327):
        wing(20.034,5.173,'ppDpp',sky,blue,form='flat',h=3.167,side='p',back='-',style='modern')
    sign('USZODA',0,-22.946,3.702,.697,blue)


@city('Metropolitan hotel','capital',angle=36,elevation=15)
def grand_hotel():
    z=slab(29.35,14.087,'wwwDwww'+'/wBwBwBw'*7,'wwa',pearl,blue,0)
    with local(0,-9.173):
        wing(35.967,7.321,'pppDDppp',rock,iron,form='flat',h=4.01,side='pp',back='-',style='modern')
    canopy(0,-12.844,4.213,12.824,5.28,blue,4,.013)
    box(0,-6.774,z+1.707,14.5,.172,3.227,iron)
    sign('HOTEL',0,-6.886,z+1.667,1.982,iron,brass)


@city('Central bus terminal','novo_varosd',angle=37)
def bus_station():
    z=wing(25.125,9.69,'pDpDpDp',sand,teal,form='flat',h=4.184,side='pp',back='ppDpDpp',style='modern')
    canopy(0,-4.857,4.267,39.721,8.784,pearl,8,.124)
    with local(angle=180):
        canopy(0,-4.857,4.239,34.141,4.176,blue,7,.164)
    with local(-6.818,0,z+.208):
        wing(8.59,5.018,'ppp',sky,teal,form='flat',h=2.937,base=0,back='ppp',side='p',style='modern')
    dial(0,-13.68,4.089,.817)
    for j in range(3):
        sign(str(j+1),-13.03+9.935*j,-13.653,3.831,.638,indigo)


@city('Central food market','capital',angle=29)
def central_market():
    z=wing(15.926,32.891,'fDDf',brick,green,form='flat',h=7.346,side='ffffffff',back='fGGf',style='works')
    vault(16.089,33.079,z+.447,5.422,verdigris)
    for s in (-1,1):
        with local(s*11.891,0,angle=90):
            wing(32.727,8.048,'ppDppDpp',cream,green,tile,h=4.391,side='pD',rise=2.651,back='hhhhh')
    sign('PIAC',0,-16.472,5.549,1.003,bottle)
    canopy(0,-16.452,4.046,16.531,3.49,verdigris,4)


@city('Editorial offices','capital',angle=32)
def newspaper():
    z=wing(23.782,15.289,'ppDpp/wwwww/wwwww/wwwww/wwwww',pearl,iron,form='flat',
           side='www',style='modern',h=3.687,plinth=grey)
    for j in range(5):
        for x,y,a,b in sides(23.782,15.289):
            with local(x,y,angle=a):
                box(0,-.132,3.789+j*3.687,b+.428,.26,.594,teal)
    with local(-10.624,-6.83):
        wing(4.726,6.843,'t/t/t/t/t',brick,iron,form='flat',side='-',back='-',h=4.216,style='plain')
    attic(3.991,1.862,z+.239,10.17,6.246)
    canopy(0,-7.651,3.281,5.333,2.759,teal)


@city('Corner bookshop','novo_varosd',angle=43)
def bookshop():
    z=wing(14.167,12.034,'ppDp/abaa/aaab/aaaa',moss,wood,tile,h=[4.264,3.361,3.361,3.36],
           side='pDp/aba/aaa/aaa',form='hip',rise=4.16,stacks=1,style='classic')
    with local(6.036,-5.15):
        drum(0,0,0,2.375,z+.256,sand,8)
        drum(0,0,z+.26,2.693,4.946,verdigris,8,.168)
        for j in range(8):
            with local(angle=22.5+45*j):
                for k in range(4):
                    with local(0,-2.202,1.318+k*3.395):
                        sash(0,0,1.037,1.946,2,3,wood,False)
                        casing(0,0,1.037,1.946)
    sign('KONYV',-1.929,-6.041,4.004,.728,teal)


@city('Technical college','novo_varosd',angle=32)
def college():
    z=wing(43.29,11.584,'wwwwDwwww/wwwwtwwww/wwwwtwwww',brick,ivory,form='flat',
           side='www',style='modern',h=3.947)
    with local(0,-6.361):
        wing(6.729,5.382,'D/T/T',rock,teal,form='flat',h=4.261,side='h',back='-',style='modern')
    for i in (-1,1):
        with local(i*16.422,11.221,angle=90):
            wing(18.318,10.67,'wwww/wwww',ochre,iron,form='flat',side='ww',h=3.923,style='modern')
    canopy(0,-9.061,3.647,8.328,3.323,grey,2)


@city('Tram depot','capital',angle=37)
def tram_depot():
    for j in (-1,0,1):
        with local(j*11.381,0):
            z=wing(11.294,33.041,'GG',brick,green,form='flat',h=6.027,base=.046,
                   side='iiiiiii',back='GG',style='works')
            vault(11.324,33.162,z+.365,2.247,steel)
            sign(str(j+2),0,-16.549,z+.741,.678,bottle)
