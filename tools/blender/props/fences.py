from kit import *
titles=['Picket fence','Closeboard screen','Split rail fence','Woven willow hurdle','Stock wire fence','Chain link panel','Garden railing','Paddock gate','Double yard gate','Garden wicket','Sliding depot gate','Stone boundary wall','Brick garden wall','Precast panel fence','Roadside guardrail','Cross braced barrier','Pedestrian stile','Orchard trellis','Folding livestock pen','Estate entrance']
views={i:(25,16) for i in range(1,21)}
brick=('stone','B56042')
def piers(w,h,m=dark,t=.14):
    for s in S:
        box(s*w/2,0,h/2,t,t,h,m)
        box(s*w/2,0,h,t+.036,t+.036,.036,steel if m==iron else m)
def pickets(w,n,m):
    for x in steps(n,w-.18):
        h=1.15+.176*cos(x*TAU/w)
        u=w/n*.366
        prism([(x-u,-.093,.079),(x+u,-.093,.079),(x+u,-.093,h),(x,-.093,h+.117),(x-u,-.093,h)],(0,.043,0),vary(m,.08))
        for z in (.26,.875): bolt(x,-.093,z,.012,iron)
    for z in (.26,.875): box(0,0,z,w,.115,.1,dark)
def gate(w,h,m):
    for x in S: box(x*w/2,0,h/2+.1,.096,.101,h,m)
    for j in range(5): box(0,-.069,.16+(h-.13)*j/4,w+.097,.045,.116,vary(m))
    beam((-w/2,-.027,.133),(w/2,-.027,h+.053),.086,m)
    for z in (.161,h+.04):
        box(-w/2+.114,-.102,z,.413,.028,.056,iron)
        drum(-w/2-.099,-.103,z-.052,.027,.114,steel,10)
        for x in (.03,.18,.278): bolt(-w/2+x,-.119,z)
def blocks(w,h,n,count,m,depth):
    box(0,0,h/2,w-.038,depth-.056,h,stone)
    for j in range(n):
        b=w/count
        for t in range(count+j%2):
            x0=max(-w/2,-w/2+(t-j%2*.5)*b)
            x1=min(w/2,x0+b if not j%2 else -w/2+(t+.5)*b)
            box((x0+x1)/2,0,(j+.5)*h/n,x1-x0-.011,depth+R(-.009,.009),h/n-.011,vary(m,.29))
def draw(i):
    if i in (1,2):
        piers(2.52,1.39 if i==1 else 1.96)
        section('Boards and fixings')
        if i==1:pickets(2.4,15,white)
        else:
            for z in (.27,.93,1.68): box(0,0,z,2.55,.1,.116,dark)
            for x in steps(18,2.39):
                h=R(1.79,1.87)
                box(x,-.071,h/2+.059,.137,.045,h,vary(wood,.32))
                for z in (.27,1.68): bolt(x,-.094,z)
            box(0,-.049,1.953,2.66,.217,.06,dark)
    elif i==3:
        for x in (-1.76,0,1.76):
            drum(x,0,0,.107,1.45,vary(dark),8,.087)
        section('Rails')
        for z in (.31,.756,1.199): log(0,-.133,z,3.93,.071)
    elif i==4:
        for x in steps(11,2.61): drum(x,0,0,.037,R(1.16,1.33),dark,8,.026)
        section('Wicker')
        for k in range(24):
            path([(x,.052*(-1)**(j+k),.072+k*.045) for j,x in enumerate(steps(13,3.132))],.024,vary(wood,.29),6)
    elif i in (5,6):
        if i==5:
            piers(3.5,1.27)
            section('Tensioned stock wire')
            rodgrid(0,-.076,.085,3.5,1.015,21,8,.006,steel)
            for s in S: beam((1.72*s,0,.98),(1.12*s,0,.023),.085,dark)
        else:
            for s in S:
                drum(1.51*s,0,0,.047,2.203,iron)
                blob(1.51*s,0,2.2,.061,.061,.044,steel)
            section('Diamond mesh')
            for s in S:
                for k in range(-11,18):
                    x=k/6
                    a,b=max(0,-x),min(2,3-x)
                    pipe((s*(x+a-1.5),.005*s,a+.095),(s*(x+b-1.5),.005*s,b+.095),.006,iron,5)
            for z in (.095,2.095): pipe((-1.51,0,z),(1.51,0,z),.029,steel)
    elif i in (7,20):
        w=2.51 if i==7 else 3.7
        piers(w,1.25 if i==7 else 2.27,iron if i==7 else stone,.084 if i==7 else .35)
        section('Scrollwork')
        for x in steps(17 if i==7 else 25,w-.295):
            h=1.21 if i==7 else 1.638+.424*cos(pi*x/w)
            drum(x,0,.11,.021,h-.11,black,8)
            drum(x,0,h,.055,.138,brass,6,.006)
            if i==20: hoop((x,0,h-.282),.072,.011,brass,(0,1,0),14)
        for z in (.21,.37,1.062 if i==7 else 1.42): box(0,0,z,w,.063,.063,black)
        if i==20:
            for s in S:
                box(s*.046,0,1.056,.052,.081,1.92,black)
                blob(s*w/2,0,2.419,.157,.157,.167,stone)
    elif i in (8,9,10):
        w=[3.23,4.32,1.24][i-8]
        piers(w,1.54,wood,.176)
        section('Gate leaf')
        if i==8: gate(2.9,1.23,wood)
        if i==9:
            for s in S:
                with local(1.017*s,0,0,180 if s==1 else 0):
                    gate(1.92,1.35,teal)
                    boards(0,0,.079,1.88,.13,.044,2,dark)
        if i==10:
            pickets(1.023,7,teal)
            beam((-.46,.069,.24),(.46,.069,.887),.073,dark)
        box(w/2-.215 if i!=9 else 0,-.115,.855,.331,.037,.049,iron)
    elif i==11:
        piers(4.42,2.24,iron)
        for h in (.295,1.957): box(0,-.155,h,4.87,.124,.118,teal)
        section('Sliding leaf')
        rodgrid(0,-.155,.28,4.75,1.69,28,3,.022,teal)
        for s in S:
            beam((2.39*s,-.155,.295),(0,-.155,1.95),.066,teal)
            wheel(1.84*s,-.155,.151,.151,.081,iron)
    elif i in (12,13):
        if i==12: blocks(3.02,1.18,6,7,('rock','B8A893'),.411)
        else: blocks(2.89,1.16,14,11,brick,.25)
        section('Coping')
        for x in steps(8,2.61): box(x,0,1.218,.369,.48 if i==12 else .327,.116,vary(stone))
    elif i==14:
        piers(3,2.23,stone,.19)
        section('Inset panels')
        for j in range(5):
            z=.236+.414*j
            box(0,0,z,2.93,.101,.4,vary(stone))
            for x in steps(4,2.104):
                for s in S: box(x,.053*s,z,.618,.059,.265,stone)
    elif i==15:
        for x in steps(3,3.47): box(x,0,.421,.117,.135,.842,iron)
        section('Pressed beam')
        for z in (.575,.766):
            for s in S: beam((-2,-.12,z+s*.046),(2,-.12,z+s*.046),.158,steel,.083)
        for x in steps(3,3.47): bolt(x,-.204,.666,.032)
    elif i==16:
        for x in S:
            for s in S: beam((1.28*x,.39*s,0),(1.28*x,-.095*s,1.08),.09,dark)
        section('Striped plank')
        box(0,-.1,.956,3.21,.059,.341,white)
        for x in steps(8,2.73):
            prism([(x-.172,-.132,.786),(x+.003,-.132,.786),(x+.172,-.132,1.126),(x-.003,-.132,1.126)],(0,.004,0),red)
    elif i==17:
        piers(1.32,1.44)
        box(0,0,.847,.085,.094,1.694,dark)
        section('Steps')
        for s in S:
            h=.536+.15*s
            box(.255*s,0,h,.32,1.15,.082,wood)
            for t in S: box(.255*s,.443*t,h/2,.09,.089,h,dark)
        for h in (.27,1.18): box(0,0,h,1.51,.099,.119,dark)
    elif i==18:
        for x in steps(4,4.5):
            box(x,0,1,.111,.112,2,wood)
            box(x,0,1.88,.104,.88,.091,wood)
        section('Trellis cables')
        for y,z in [(0,.56),(0,1.03),(0,1.49),(.38,1.95),(-.38,1.95)]:
            pipe((-2.36,y,z),(2.36,y,z),.011,steel,7)
    else:
        for j,(x,y,ang) in enumerate([(0,.91,0),(-.91,0,90),(.91,0,90)]):
            section('Pen side %d'%j)
            with local(x,y,0,ang):
                piers(1.819,1.19,teal,.065)
                for z in steps(6,.929): pipe((-.91,0,z+.638),(.91,0,z+.638),.029,teal)
