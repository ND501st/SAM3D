from kit import *
titles=['Park bench','Backless platform seat','Picnic table','Cafe chair','Cafe table','Bicycle rack','Road bollard','Chain posts','Street litter bin','Galvanised dustbin','Post box','Public telephone','Drinking fountain','Concrete flower box','Geranium pot','Market awning stall','Striped parasol','Clothesline','Tree guard','Village well']
views={1:(29,19),6:(38,27),8:(29,16),11:(28,17),12:(31,17),14:(29,25),16:(36,19),17:(29,19),18:(33,17),20:(32,21)}
def flowers(w,n,h):
    for j in range(n):
        x=R(-w*.48,w*.48)
        y=R(-.108,.108)
        z=h+R(.159,.425)
        pipe((x,y,h),(x+.014,y,z),.006,green,5)
        for b in range(6):
            a=b*2.4
            blob(x+.054*cos(a),y+.054*sin(a),h+(z-h)*(.19+b*.099),.077,.069,.026,vary(green,.46),8,4)
        m=rng.choice([red,('paint','D64460'),ochre,white])
        for a in range(5):
            blob(x+.039*cos(TAU*a/5),y+.039*sin(TAU*a/5),z,.032,.032,.037,vary(m),6,4)
        blob(x,y,z+.021,.027,.027,.032,ochre,7,4)
def post(x,h):
    lathe(x,0,0,[(.147,0),(.146,.062),(.094,.116),(.073,h-.117),(.109,h-.088),(.108,h-.058),(.087,h)],black,16)
    blob(x,0,h+.023,.094,.094,.091,black)
    hoop((x,0,h-.124),.087,.009,brass)
def draw(i):
    if i in (1,2):
        for s in S:
            x=.768*s
            if i==1:
                for v in S:beam((x,v*.281,0),(x,v*.172,.443),.076,teal)
                box(x,0,.406,.103,.586,.07,teal)
                beam((x,.191,.411),(x,.399,1.031),.076,teal)
                bow(x,-.018,.452,.471,.241,.029,teal,'y')
            else:
                box(x,0,.211,.253,.625,.422,stone)
                box(x,0,.427,.337,.696,.061,stone)
        section('Seat')
        boards(0,0,.483,2.071,.524,.061,5,wood)
        if i==1:
            for j in range(4):
                box(0,.19+.041*j,.613+.122*j,2.063,.049,.109,vary(wood))
                for x in S:bolt(x*.775,.161+.041*j,.614+.122*j)
    elif i==3:
        for x in S:
            for s in S:beam((x*.686,s*.69,0),(x*.686,-s*.284,.768),.104,dark)
            box(x*.686,0,.398,.124,1.92,.113,dark)
        section('Slatted surfaces')
        boards(0,0,.794,2.227,1.018,.063,7,pine)
        for s in S:boards(0,.801*s,.469,2.211,.359,.056,3,wood)
    elif i==4:
        for s in S:
            pipe((s*.201,-.214,0),(s*.164,-.178,.457),.022,iron)
            pipe((s*.194,.193,0),(s*.186,.219,.906),.023,iron)
            pipe((s*.175,-.188,.413),(s*.188,.199,.413),.02,iron)
        section('Painted slats')
        boards(0,0,.449,.459,.421,.038,5,red)
        for z in (.696,.833): box(0,.18,z,.461,.035,.114,red)
    elif i==5:
        lathe(0,0,0,[(.312,0),(.301,.037),(.11,.083),(.054,.177),(.048,.657),(.219,.721)],black,20)
        drum(0,0,.716,.457,.053,lens,36)
        hoop((0,0,.744),.458,.016,steel,n=36)
        drum(0,0,.767,.038,.009,black,12)
    elif i==6:
        for s in S: box(0,.294*s,.041,2.837,.068,.082,iron)
        section('Wheel loops')
        for x in steps(7,2.547):
            for s in S: bow(x+.052*s,0,.079,.589,.537,.015,steel,'y')
    elif i==7:
        box(0,0,.54,.154,.151,1.08,white)
        box(0,0,.871,.159,.158,.213,black)
        for s in S: box(0,.082*s,.872,.108,.017,.077,red if s<0 else white)
        box(0,0,1.073,.173,.164,.026,iron)
    elif i==8:
        for x in S:post(x*1.162,.861)
        section('Chain')
        for j in range(35):
            x=(j-17)*.0631
            hoop((x,0,.367+.282*x*x),.043,.009,iron,(0,1,0) if j%2 else (0,0,1),10,5)
    elif i==9:
        drum(0,0,0,.146,.321,iron)
        tube((0,0,.218),(0,0,.837),.239,.026,black)
        drum(0,0,.211,.244,.026,black)
        section('Timber staves')
        for j in range(18):
            with local(angle=j*20):box(0,.249,.526,.073,.034,.591,vary(wood))
        for z in (.278,.782): hoop((0,0,z),.268,.014,teal)
    elif i==10:
        lathe(0,0,0,[(.209,0),(.257,.701),(.284,.733),(.279,.763),(.155,.842),(.059,.849)],steel)
        for j in range(20):
            with local(angle=18*j):pipe((.211,0,.068),(.251,0,.633),.011,iron,6)
        bow(0,0,.833,.149,.079,.014,iron)
        for s in S:bow(s*.27,0,.576,.118,.108,.021,iron)
    elif i in (11,12):
        drum(0,0,0,.199,.111,stone)
        drum(0,0,.047,.081,1.141,iron)
        if i==11:
            box(0,0,1.274,.627,.427,.799,red)
            box(0,0,1.679,.699,.483,.079,red)
            section('Mail slot')
            box(0,-.224,1.412,.441,.043,.081,black)
            box(0,-.266,1.477,.472,.109,.034,iron)
            word('POSTA',0,-.223,1.209,.083,white)
            box(0,-.221,1.035,.217,.027,.113,white)
        else:
            box(0,.082,1.49,.47,.319,.711,blue)
            box(0,0,1.895,.824,.721,.096,ochre)
            for s in S:box(.365*s,0,1.55,.061,.696,.688,ochre)
            section('Receiver and dial')
            disc(0,-.102,1.49,.136,.068,black)
            for p in circles((0,-.143,1.49),.091,10,(0,-1,0)):disc(*p,.017,.018,white,9)
            box(0,-.123,1.715,.264,.087,.066,tyre)
            for s in S:disc(.142*s,-.152,1.69,.057,.136,tyre)
            path([(-.161,-.197,1.685),(-.228,-.235,1.171),(-.124,-.243,1.046),(0,-.132,1.213)],.012,tyre)
    elif i==13:
        lathe(0,0,0,[(.328,0),(.328,.077),(.184,.128),(.139,.604),(.361,.77),(.363,.841),(.307,.844),(.13,.733)],stone)
        section('Tap')
        path([(0,.243,.809),(0,.243,1.117),(0,.013,1.117),(0,.013,1.043)],.032,brass)
        drum(0,0,.732,.071,.017,iron)
    elif i in (14,15):
        if i==14:
            shell(0,0,.101,1.557,.657,.518,.069,stone)
            for s in S:box(.577*s,0,.055,.219,.583,.11,stone)
            box(0,0,.528,1.439,.54,.092,peat)
        else:
            lathe(0,0,0,[(.144,0),(.224,.308),(.249,.322),(.249,.39),(.192,.39),(.183,.321)],('stone','CE6843'))
            drum(0,0,.327,.19,.051,peat)
        section('Flowers')
        flowers(1.281 if i==14 else .235,28 if i==14 else 9,.565 if i==14 else .373)
    elif i in (16,17):
        if i==16:
            legs(2.192,1.204,2.118,.081,wood)
            boards(0,0,.897,2.39,1.29,.081,8,pine)
            for j in range(6):box(0,-.611,.091+j*.137,2.114,.053,.127,vary(wood))
            section('Canvas roof')
            for j,x in enumerate(steps(14,2.6)):
                for s in S:
                    m=('sacking',white[1] if j%2 else red[1])
                    beam((x,0,2.573),(x,s*.916,2.072),.199,m,.026)
                    box(x,s*.914,1.982,.199,.026,.201,m)
            box(0,0,2.548,2.817,.089,.071,wood)
        else:
            drum(0,0,0,.31,.107,stone)
            drum(0,0,.093,.034,2.483,wood)
            section('Striped canopy')
            row=circles((0,0,2.049),1.241,16)
            for j in range(16):
                p,q=row[j],row[(j+1)%16]
                m=('sacking',white[1] if j%2 else teal[1])
                prism([p,q,(0,0,2.553)],(0,0,-.022),m)
                beam(p,q,.037,m,.163)
                pipe((0,0,1.754),p,.013,iron)
    else:
        if i==18:
            for x in S:
                drum(1.781*x,0,0,.046,2.211,teal)
                box(1.781*x,0,2.112,.061,1.347,.056,teal)
            for y in steps(5,1.156):pipe((-1.781,y,2.14),(1.781,y,2.14),.009,rope)
            section('Laundry')
            for x,m in zip(steps(4,2.351),[white,blue,white,red]):
                box(x,-.578,1.692,.6,.012,.914,('sacking',m[1]))
                for s in S:box(x+s*.207,-.589,2.124,.027,.041,.117,pine)
        if i==19:
            for j in range(16):
                with local(angle=22.5*j):
                    drum(.424,0,0,.018,1.891,teal,8)
                    blob(.424,0,1.884,.038,.038,.05,brass)
            for z in (.114,.877,1.769):hoop((0,0,z),.418,.029,teal)
            tube((0,0,0),(0,0,.091),.621,.255,iron,32)
        if i==20:
            for j in range(6):
                for t in range(16):
                    with local(angle=t*22.5+j*11.25):
                        box(0,.646,.079+j*.161,.239,.181,.154,vary(stone,.25))
            tube((0,0,.954),(0,0,1.044),.786,.254,stone,32)
            section('Winding drum')
            for s in S:box(.767*s,0,.924,.123,.128,1.848,dark)
            log(0,0,1.683,1.891,.143)
            for x in steps(14,.384):hoop((x,0,1.683),.153,.016,rope,(1,0,0))
            drum(0,-.148,.216,.016,1.456,rope)
            box(1.016,0,1.819,.054,.059,.404,iron)
            pipe((.906,0,1.683),(1.044,0,1.683),.052,iron)
            pipe((1,0,2.006),(1.279,0,2.006),.036,dark)
