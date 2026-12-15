"""Farmsteads, crop storage, animal housing and agricultural services."""
from architecture import *
from expansion import register

farm = register('farm')


@farm('Tanya farmhouse',part='house')
def tanya():
    wing(17.47,6.21,'asad--',lime,green,umber_tile,h=2.926,stacks=2,side='aa',rise=2.71)
    with local(5.816,-5.13,angle=90):
        wing(9.242,5.872,'hG',sand,wood,tile,side='G',back='hh',h=2.924,base=.073,rise=2.65)
    canopy(-2.93,-3.115,2.914,11.557,1.932,wood,5,.356)


@farm('Staddle granary',angle=39)
def raised_store():
    for j in range(5):
        for y in (-2.337,2.337):
            x=(j-2)*3.143
            drum(x,y,0,.429,1.267,rock,8,.249)
            drum(x,y,1.255,.498,.184,stone,12)
    with local(z=1.42):
        wing(13.492,5.707,'vdvv',cedar,wood,tile,h=3.107,base=.134,side='v',back='vvvv',
             style='plain',rise=2.516,plinth=wood,spouts=False)
    with local(-1.688,-2.836):
        stair(0,1.554,1.53,9)
        for s in (-1,1):
            beam((s*.74,-.12,2.5),(s*.74,-2.87,1.151),.079,wood)
            for i in range(4):
                box(s*.74,-.271-i*.783,1.942-i*.412,.071,.073,1.15,wood)


@farm('Slatted maize crib',angle=36)
def corn_crib():
    w,d=16.534,3.4
    for i in range(8):
        u=(i-3.5)*2.289
        box(u,0,.417,.377,d,.834,rock)
        for s in (-1,1):
            box(u,s*1.631,2.264,.167,.207,3.14,wood)
    section('Floor and grain bins')
    box(0,0,.861,w,d,.241,wood)
    for i in range(7):
        h=1.979+.657*math.sin(4*i)
        box((i-3)*2.287,0,.931+h/2,2.26,2.711,h,('cast','b6833b'))
    section('Ventilated timber screen')
    for x,y,a,l in sides(w,d):
        with local(x,y,angle=a):
            for j in range(round(l/.142)):
                box((j+.5)*.142-l/2,-.017,2.317,.095,.108,2.886,cedar)
            for h in (1.04,2.17,3.694):
                box(0,-.087,h,l+.113,.104,.156,wood)
            for i in range(round(l/2.31)):
                u=l*((i+.5)/round(l/2.31)-.5)
                beam((u-.975,-.145,1.039),(u+.975,-.145,3.701),.103,wood)
    gable(w,d,3.771,1.348,umber,tile,.47)


@farm('Tobacco curing barn',part='barn')
def tobacco():
    z=wing(21.82,8.267,'GvvvG/vvvvv',umber,green,zinc,side='Gv/vv',back='vvvvv',
           h=[4.142,4.443],base=.097,style='plain',rise=3.592)
    with local(0,0,z+2.998):
        wing(17.524,1.791,'vvvvvv',cedar,iron,steel,base=0,h=1.644,
             side='-',back='vvvvvv',rise=.384,spouts=False,style='plain',corner=False)


def shelter(w,d,z,n,mat,cover,backwall):
    section('Columns and trusses')
    box(0,0,.084,w+.304,d+.302,.168,grey)
    if backwall:
        box(0,d/2,(z+.11)/2,w,.181,z-.11,backwall)
    for i in range(n+1):
        x=(i/n-.5)*(w-.231)
        for s in (-1,1):
            y=s*(d/2-.107)
            box(x,y,z/2,.216,.218,z,mat)
            box(x,y,.294,.366,.367,.588,grey)
            for j in (-1,1):
                if 0<=i+j<=n:
                    beam((x,y,z-1.23),(x+j*1.422,y,z-.166),.154,mat)
            beam((x,y,z-.184),(x,0,z+d*.181),.162,mat)
            beam((x,y*.46,z-.136),(x,0,z+d*.18),.095,mat)
        box(x,0,z-.168,.216,d,.199,mat)
        box(x,0,z+d*.085,.139,.136,d*.196,mat)
    if cover is None:
        return
    section('Lightweight roof')
    gable(w,d,z,d*.196,mat,cover,.435,ribs=round(w/.625),trim=mat)


@farm('Open hay shed',angle=28)
def hay_shed():
    shelter(24,10,5.711,5,wood,zinc,umber)
    section('Baled straw')
    for j,count in enumerate((4,3,1,2,0)):
        for level in range(count):
            for k in range(3):
                for depth in range(3):
                    b=('render',('d1a558','d9b668','cd9f4a')[(k+j+level+depth)%3])
                    with local((j-2)*4.746+(k-1)*1.38,(depth-1)*2.512,.667+level*.995):
                        box(0,0,0,1.364,2.497,.991,b)
                        if depth==0:
                            for s in (-1,1):
                                box(.363*s,-1.249,0,.031,.028,.992,wood)


@farm('Machine shelter',part='barn',angle=40)
def implement():
    shelter(27.53,11.087,5.093,6,teal,steel,brick)
    for s in (-1,1):
        box(s*13.694,0,2.54,.176,11.123,4.768,brick)
    box(-9.113,-5.483,2.542,9.243,.121,4.742,steel)
    with local(-9.13,-5.565):
        door(0,.148,2.893,3.624,green,True,False)
        lamp(0,4.334)


@farm('Tractor repair shop',part='industrial')
def tractor_shop():
    z=wing(23.127,11.813,'GGGi',brick,blue,zinc,h=5.139,base=.064,style='works',side='ii',back='iiiii',rise=1.82)
    with local(14.478,-1.717):
        wing(6.128,8.38,'da',cream,blue,form='flat',side='aa',base=.25,style='modern')
    for i in range(3):
        sign(str(i+1),(i-1.5)*5.781,-5.919,4.87,.464,blue)
        vent((i-1)*6.86,.465,z+1.34)
    box(14.23,-5.939,2.861,6.251,.321,.202,blue)


@farm('Milk collection room',angle=37)
def creamery():
    wing(12.635,7.96,'adw',lime,blue,steel,h=3.86,base=.538,side='aa',rise=1.901)
    canopy(-1.335,-3.99,3.623,9.218,2.961,blue,3)
    box(8.986,0,.201,5.367,7.984,.402,grey)
    for y in (-1.967,1.967):
        drum(8.941,y,.39,1.784,5.962,tin,32)
        drum(8.941,y,6.344,1.78,.844,tin,32,.22)
        for j in range(6):
            drum(8.941,y,.643+j*1.065,1.815,.078,blue,32)
        pipe((8.941,y,6.951),(8.941,y,7.571),.148,iron)
        pipe((8.941,y,7.46),(5.721,y,7.46),.115,iron)
        drum(5.721,y,4.675,.127,2.812,iron)


@farm('Dairy cowshed',part='barn',angle=42)
def cowshed():
    z=wing(39.261,13.441,'hGhhdhhGh',lime,bottle,tile,h=3.941,base=.088,side='hGh',back='hhhhhhhhh',
           style='works',rise=3.379)
    for i in range(6):
        x=(i-2.5)*6.36
        box(x,0,z+3.514,.927,.917,1.326,umber)
        box(x,0,z+4.23,1.091,1.081,.19,iron)
        with local(x,0):
            gable(1.19,1.19,z+4.359,.481,wood,verdigris,.171,True)
    canopy(0,-6.729,3.739,10.721,2.69,steel,4,.25)


@farm('Horse stable',part='barn',angle=29)
def stable():
    wing(23.631,7.911,'dddddd',sand,wood,slate,side='G',back='hhhhhh',h=3.223,base=.104,rise=3.413)
    canopy(0,-3.983,3.084,24.16,2.119,umber,7,.241)
    for i in range(6):
        with local((i-2.5)*3.938,-4.063):
            box(0,0,1.339,1.187,.116,.115,wood)
            for j in range(6):
                box((j-2.5)*.155,0,1.843,.031,.029,.946,iron)
    cupola(0,0,6.181,1.97,False,cedar)


@farm('Poultry house',part='barn')
def poultry():
    z=wing(26.58,8.863,'hhdhhhh',cream,red,steel,h=2.881,side='vv',back='hhhhhh',
           base=.189,rise=1.691,style='works')
    for j in range(7):
        x=3.788*(j-3)
        if j!=2:
            box(x,-4.495,.523,1.144,.157,.687,wood)
            beam((x,-4.552,.327),(x,-5.883,.071),1.004,cedar,.116)
        vent(x,0,z+1.472,.276)


@farm('Market garden glasshouse',angle=42)
def glasshouse():
    section('Glazed spans')
    for i in (-1,0,1):
        with local(i*6.017,0):
            box(0,0,.27,5.985,22.282,.54,brick)
            for x,y,a,w in sides(5.973,22.229):
                with local(x,y,angle=a):
                    box(0,.07,1.627,w,.14,2.192,('glass','759a91'))
                    for j in range(1+round(w/.92)):
                        box((j/round(w/.92)-.5)*w,-.034,1.636,.065,.088,2.197,ivory)
                    box(0,-.046,1.8,w+.094,.097,.057,green)
                    if a==0:
                        door(0,.14,1.331,2.487,bottle,False,False)
                        stair(0,.139,1.478,1)
            with local(angle=90):
                gable(22.234,5.971,2.718,1.778,fog,('glass','99bebb'),.022,ribs=24,trim=ivory)
                for s in (-1,1):
                    for k in range(1,4):
                        box(0,s*k*.748,4.514-.445*k,22.362,.06,.081,ivory)


@farm('Feed mixing tower',angle=36,elevation=15)
def feed_mill():
    wing(9.812,8.643,'aGa/hhh/hhh/iii',pearl,blue,steel,h=[4.28,3.259,3.29,3.812],base=.08,style='works',
         side='hh',back='vv',rise=1.693)
    with local(-10.691,0):
        wing(11.84,8.284,'GG',steel,indigo,zinc,h=4.168,base=.022,side='ii',style='works',rise=1.976)
    for y in (-2.271,2.271):
        x=7.141
        for i in (-1,1):
            for j in (-1,1):
                box(x+1.353*i,y+1.353*j,2.657,.191,.192,5.313,iron)
        drum(x,y,1.392,.143,3.106,steel,24,1.997)
        drum(x,y,4.479,1.999,6.481,tin,24)
        drum(x,y,10.931,2.016,1.11,blue,24,.29)
        pipe((4.673,y,13.547),(x,y,11.93),.199,iron)
        for i in range(6):
            drum(x,y,4.53+i*1.254,2.057,.131,blue,24)


@farm('Fruit packing house')
def packing():
    z=wing(21.677,13.838,'GiiG',brick,bottle,form='flat',side='hhh',back='iiii',
           h=4.151,base=.833,style='works')
    box(0,-8.88,.412,21.953,4.02,.824,grey)
    canopy(0,-6.938,z-.317,22.991,4.431,steel,5)
    attic(-5.624,0,z+.25,6.06,4.79)
    for j in range(3):
        vent(3.671+2.43*j,0,z+.216,.667)
        for k in range(4-j):
            box(-1.19+j*1.227,-9.391,1.165+k*.69,1.157,1.081,.668,cedar)


@farm('Cooperative winery',angle=37)
def winery():
    z=wing(20.84,10.411,'ffGff/aaaaa',rock,green,tile,side='ff/aa',h=[4.342,3.343],
           style='classic',rise=3.727,stacks=2)
    dormers(20.84,10.411,z,3.727,3,tile,green)
    with local(13.151,0):
        drum(0,0,0,3.857,10.209,cream,12)
        drum(0,0,10.193,4.144,4.056,slate,12,.236)
        for j in range(12):
            with local(angle=15+30*j):
                with local(y=-3.741):
                    sash(0,7.279,1.081,2.137,2,3,wood,False)
                    casing(0,7.279,1.081,2.137)
        drum(0,0,9.876,3.998,.251,rock,12)


@farm('Farm accounts office')
def accounts():
    wing(17.611,8.624,'wwDww/wwtww',butter,teal,form='flat',style='modern',side='aa',h=3.097)
    canopy(0,-4.341,3.063,5.202,2.43,teal,2)
    sign('TSZ',0,-4.393,6.448,.673,bottle)
    for i in (-1,1):
        box(i*5.323,-4.44,3.462,6.944,.247,.469,bottle)


@farm('Tower windmill',angle=24,elevation=13)
def windmill():
    section('Tapered mill')
    drum(0,0,0,4.156,1.08,rock,24,4.072)
    drum(0,0,1.076,4.06,10.489,lime,24,2.826)
    drum(0,0,11.51,3.322,3.645,slate,24,.412)
    for i in range(4):
        with local(angle=i*90):
            with local(y=-4.119):
                door(0,.07,1.83,2.586,wood,True,False)
            for j in range(2):
                with local(y=-3.728+j*.415):
                    sash(0,4.117+3.611*j,.963,1.71,2,3,green,False)
                    casing(0,4.117+3.611*j,.963,1.71)
    section('Sails')
    pipe((0,-1.4,10.322),(0,-5.47,10.322),.407,iron)
    for j in range(4):
        a=TAU*(j/4+.079)
        def pt(r,u,y=-5.217):
            return r*math.cos(a)-u*math.sin(a),y,10.322+r*math.sin(a)+u*math.cos(a)
        beam(pt(0,0),pt(9.266,0),.237,wood)
        for t in (.61,1.22,1.83):
            beam(pt(1.696,t),pt(9.222,t),.063,wood)
        for k in range(16):
            beam(pt(1.764+k*.492,-.23),pt(1.764+k*.492,2.021),.081,wood)
        prism([pt(4.347,.229,-5.148),pt(9.149,.229,-5.148),
               pt(9.149,1.778,-5.148),pt(4.347,1.778,-5.148)],(0,.044,0),cream)


@farm('Irrigation pump house')
def pumps():
    z=wing(11.742,6.982,'iGi',brick,green,slate,side='ff',h=4.622,base=.112,
           back='vvv',style='works',rise=2.431)
    for i in range(2):
        v=-1.787+i*3.551
        pipe((5.737,v,1.218),(9.877,v,1.218),.413,verdigris,16)
        drum(9.462,v,0,.418,1.232,verdigris,16)
        for j in range(3):
            x=6.427+j*1.188
            pipe((x,v,1.218),(x+.141,v,1.218),.521,iron,16)
        vent((i-.5)*5.231,0,z+2.149)
