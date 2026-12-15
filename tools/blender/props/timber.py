from kit import *
titles=['Felled trunk','Sawlog pyramid','Split firewood stack','Round woodpile','Chopping block','Rooted stump','Branch bundle','Kindling basket','Sawhorse','Plank stack','Rail sleepers','Fence stake bundle','Timber offcuts','Covered log rack','Wood cable reel','Ladder','Folding stepladder','Hay wagon wheel','Garden poles','Sawmill cradle']
views={1:(47,23),2:(56,21),3:(19,17),4:(28,25),5:(35,38),6:(41,37),12:(47,24),15:(53,26),16:(32,16),18:(27,19)}
def wedges(r,h,n):
    for j in range(n):
        with local(angle=360*j/n):
            a=pi/n*.953
            prism([(0,0,h),(r*cos(a),-r*sin(a),h),(r,0,h),(r*cos(a),r*sin(a),h)],(0,0,-h),vary(pine,.27))
def draw(i):
    if i==1:
        log(0,0,.291,4.19,.291)
        for x in steps(5,3.118):
            s=rng.choice(S)
            pipe((x,0,.296),(x+.124,.34*s,.54),.097,('bark','845539'),9,.054)
    elif i==2:
        for j in range(5):
            section('Course %d'%j)
            for y in steps(6-j,.351*(5-j)): log(R(-.09,.09),y,.174+.301*j,R(3.43,3.88),.174)
    elif i in (3,14):
        if i==14:
            legs(2.399,.692,1.747,.121,dark)
            boards(0,0,1.781,2.739,.956,.079,7,wood)
            for s in S: box(0,.314*s,.074,2.633,.108,.145,dark)
        section('Firewood')
        with local(angle=90):
            for j in range(9 if i==14 else 7):
                for y in steps(12-j%2,1.991-.18*(j%2)):
                    if i==14:log(R(-.031,.031),y,.24+j*.155,R(.485,.568),.089)
                    else:
                        r=R(.081,.098)
                        z=.075+.14*j
                        pts=[(-.226,y-r,z-.071),(-.226,y+r,z-.071),(-.226,y,z+.069)]
                        if j%2: pts=[(-.226,y-r,z+.071),(-.226,y,z-.069),(-.226,y+r,z+.071)]
                        prism(pts[::-1],(R(.421,.511),0,0),vary(pine,.35))
                        log(.119,y+.084,z+.059,.403,.051)
    elif i==4:
        drum(0,0,0,.961,1.39,dark)
        for j in range(8):
            for a in range(31):
                with local(angle=360*(a+.45*(j%2))/31):
                    log(.91,0,.097+j*.181,R(.63,.751),.098)
        drum(0,0,1.422,1.19,.424,hay,28,.14)
    elif i in (5,6):
        r=.231 if i==5 else .431
        h=.445 if i==5 else .319
        drum(0,0,0,r*1.167,h,('bark','684231'),19,r)
        a=circles((0,0,h+.001),.931*r,19)
        face(a,('endgrain','D5A273'),[(.275+.26*x/r,.275+.26*y/r) for x,y,z in a])
        if i==6:
            section('Buttress roots')
            for j in range(8):
                with local(angle=j*45):
                    pipe((.277,0,.147),(R(.54,.84),0,.054),.135,('bark','654832'),9,.033)
        else:
            with local(0,0,.447):wedges(.163,.277,4)
    elif i in (7,12,19):
        if i==19:
            for j in range(7):
                with local(angle=j*360/7):
                    pipe((.657,0,.014),(-.124,0,2.371),.031,vary(wood),7,.013)
            hoop((0,0,1.86),.072,.024,rope)
        else:
            l=1.14 if i==7 else 1.88
            count=40 if i==7 else 19
            for k in range(count):
                a=k*2.4
                d=.168*sqrt((k+.4)/count)
                y,z=cos(a)*d,.184+sin(a)*d
                if i==7:
                    path([(-R(.537,.79),y,z),(0,y+R(-.028,.028),z),(.712,y+R(-.143,.143),z+R(-.1,.1))],.023,vary(dark),6)
                else:
                    log(0,y,z,l,.041)
                    pipe((l/2,y,z),(l/2+.166,y,z),.041,pine,8,.003)
            section('Lashings')
            for s in S:
                for j in range(3): hoop((s*l*.25+j*.02,0,.184),.191,.012,rope,(1,0,0))
    elif i==8:
        for j in range(12): hoop((0,0,.017+.022*j),.21+.009*j,.014,rope)
        drum(0,0,0,.214,.037,wood)
        for a in range(31):
            with local(angle=a*137): beam((R(.01,.16),0,.036),(R(.07,.251),0,R(.317,.597)),.045,vary(pine))
    elif i in (9,20):
        for x in S:
            for s in S:
                beam((x*.631,.381*s,0),(x*.631,s*(-.488 if i==20 else -.079),1.23 if i==20 else .872),.096,wood)
            bolt(.63*x,-.071,.643,.026)
        section('Spine')
        box(0,0,.631 if i==20 else .886,1.69,.163,.098,pine)
        for s in S:box(0,.239*s,.286,1.51,.08,.086,dark)
        if i==20:log(0,0,1.01,2.46,.249)
    elif i in (10,11):
        for j in range(9 if i==10 else 5):
            z=j*(.101 if i==10 else .214)
            for x in S: box(1.017*x,0,z+.025,.105,1.147,.05,wood)
            boards(0,0,z+(.076 if i==10 else .132),3.303 if i==10 else 2.48,1.111,.05 if i==10 else .164,9 if i==10 else 4,pine if i==10 else ('oak','694832'))
    elif i==13:
        for j in range(23):
            with local(R(-.252,.252),R(-.169,.169),.037+.016*j,R(-42,49)):
                box(0,0,0,R(.366,1.183),R(.075,.228),.061,vary(wood,.47))
    elif i in (15,18):
        if i==18:
            wheel(0,0,.661,.661,.103,dark,14)
            disc(0,0,.661,.117,.294,wood,12)
            hoop((0,0,.661),.663,.018,iron,(0,1,0),36)
        else:
            pipe((-.48,0,.697),(.48,0,.697),.316,dark,24)
            for s in S:
                pipe((s*.444,0,.697),(s*.521,0,.697),.697,pine,32)
                pipe((s*.515,0,.697),(s*.553,0,.697),.159,iron,18)
                for k in range(8):
                    a=k*pi/4
                    pipe((s*.513,.381*cos(a),.697+.381*sin(a)),(s*.545,.381*cos(a),.697+.381*sin(a)),.026,iron,6)
            section('Cable')
            for x in steps(17,.836):hoop((x,0,.697),.423,.027,tyre,(1,0,0))
    else:
        d=0 if i==16 else .59
        h=3.31 if i==16 else 1.879
        for x in S:
            beam((.287*x,-d,0),(.287*x,0,h),.073,wood)
            if d:beam((.287*x,d,0),(.287*x,0,h),.073,dark)
        for z in steps(11 if i==16 else 6,h-.38):
            v=z+h/2
            box(0,-d*(1-v/h),v,.592,.151 if d else .056,.041,pine)
        if d:
            box(0,0,h,.687,.395,.063,wood)
            box(0,.318,.89,.603,.069,.092,wood)
            for x in S:beam((.278*x,-.318,.89),(.278*x,.318,.89),.033,iron)
