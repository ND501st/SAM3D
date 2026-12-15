"""Shared construction details for the second group of Pannonia studies.

A wing has a front along -Y, a ridge along X and one explicit bay schedule
per floor. The four walls meet at butt joints. Elevations use local metres.
"""
import math
from mesh import box, beam, pipe, drum, prism, local, section, shade, TAU
from details import (sides, wall, sash, casing, shutter, arch, door, stair, lamp, gable,
                     stack, gutter, railing, ladder, letters, GLYPHS, brick, tile, grey,
                     tin, iron, chalk, coal, stone, sand, cream, lime, ochre, ivory,
                     blue, green, wood, red, teal, shadow, verdigris, glass)
from urban import awning

slate = ('slate', 'e6edff')
rock = ('ashlar', 'ede8de')
zinc = ('ribbed', 'b0b7b5')
steel = ('ribbed', '708b91')
umber = ('shiplap', '875539')
cedar = ('shiplap', 'ba7745')
oxblood = ('shiplap', '933f33')
moss = ('render', 'a9bc9f')
rose = ('render', 'df9480')
sky = ('render', '9dbaba')
butter = ('render', 'ffda86')
umber_tile = shade(tile, .61)
pearl = ('cast', 'e4decf')
rust = ('zinc', 'a95435')
indigo = ('enamel', '385574')
brass = ('enamel', 'eeb94e')
bottle = ('enamel', '236457')
wine = ('enamel', '883835')
fog = ('glass', '93aeb6')

GLYPHS.update({
    'D': ('0006','0636','3654','5452','5230','3000'),
    'F': ('0006','0656','0343'), 'G': ('5616','1605','0501','0110','1050','5053','5333'),
    'H': ('0006','5056','0353'), 'I': ('0646','2620','0040'),
    'J': ('0656','5651','5140','4010','1001'),
    'K': ('0006','0256','2350'), 'M': ('0006','0623','2356','5650'),
    'N': ('0006','0650','5056'), 'O': ('0110','1040','4051','5155','5546','4616','1605','0501'),
    'R': ('0006','0646','4655','5554','5443','4303','2350'),
    'T': ('0656','2620'), 'U': ('0601','0110','1040','4051','5156'),
    'V': ('0620','2056'), 'Z': ('0656','5600','0050'),
})

# Codes specify physical openings. D and d are entrances, G is a sliding gate.
# p is a shop light, i a factory light, f a round-headed window, v a vent,
# b and B have balconies, s has timber shutters, t is a stairwell and - is solid.
def elevation(length, z, h, pattern, finish, join, style, short=False, shutters=False):
    pitch = length / len(pattern)
    cuts = []
    for i, code in enumerate(pattern):
        if code == '-':
            continue
        x = pitch * (i + .5) - length / 2
        w = min(1.45, pitch - .77)
        base, extent = .83, min(h - 1.35, 1.95)
        if code in 'dD':
            w = min(pitch - .86, 1.12 if code == 'd' else 1.94)
            base, extent = 0, min(h - .54, 2.56)
        elif code == 'G':
            w, base, extent = pitch - .9, 0, h - .54
        elif code == 's':
            w = min(1.09, pitch - 1.24)
        elif code in 'pibtTB':
            w = pitch - (.86 if code in 'pTi' else 1.08)
            base = dict(p=.39, i=h*.26, b=.16, B=.12, t=.21, T=.16)[code]
            extent = h - base - .52
        elif code == 'f':
            w = min(1.78, pitch - .91, h * .425)
            extent = h - base - w/2 - .58
        elif code in 'vhn':
            base = h*.54
            extent = h*.264
            w = pitch - 1 if code != 'v' else min(1.7, pitch - 1)
        elif code == 'w':
            w = pitch - .98
        elif code != 'a':
            raise ValueError(code)
        assert min(w, extent) > .35, (code, pattern, length)
        cuts.append((x, z+base, w, extent, code))
    section('Walls and reveals')
    wall(length - (.5 if short else 0), z, z+h, finish, [cut[:4] for cut in cuts])
    section('Doors and windows')
    for x, base, w, extent, code in cuts:
        if code in 'dDG':
            door(x, base, w, extent, join, code != 'd')
            if base < 1 and base > .08:
                stair(x, base, w+.38, max(1, round(base/.16)))
            if code == 'G':
                box(x,-.08,base+extent+.13,w+.63,.16,.123,iron)
                for side in (-1,1):
                    box(x+w*side*.389,-.096,base+extent-.054,.069,.11,.434,iron)
            else:
                lamp(x+w/2+.23,base+extent-.31)
                for side in (-1,1):
                    box(x+side*(w/2+.057),-.064,base+extent/2,.103,.159,extent,chalk)
                box(x,-.078,base+extent+.052,w+.32,.223,.144,chalk)
            continue
        if code == 'v':
            box(x,.058,base+extent/2,w,.104,extent,shadow)
            for j in range(8):
                box(x,-.042,base+extent*(j+.5)/8,w,.122,extent*.069,join)
            casing(x,base,w,extent,grey)
            continue
        nx = max(2,round(w/(.63 if code=='i' else .858)))
        ny = max(2,round(extent/.72)) if code in 'iftT' else (1 if style=='modern' else 2)
        sash(x,base,w,extent,nx,ny,join,frame=.065 if code!='i' else .052,
             blinds=code=='n' or (shutters and code in 'wa'))
        if code=='f':
            arch(x,base+extent,w/2,.146,lime)
            for s in (-1,1):
                box(x+s*(w+.145)/2,-.041,base+extent/2,.145,.107,extent,lime)
        elif style in ('classic','country') or code=='s':
            casing(x,base,w,extent,lime,.118)
            if code=='s':
                for s in (-1,1):
                    shutter(x+s*(w/2+.36),base,extent,.39)
            if style=='classic':
                box(x,-.1,base+extent+.216,w+.56,.269,.093,chalk)
                for s in (-1,1):
                    box(x+s*w*.42,-.08,base-.16,.14,.2,.24,chalk)
        else:
            box(x,-.067,base-.043,w+.16,.208,.087,grey)
            if style=='works':
                box(x,-.051,base+extent+.104,w+.35,.18,.163,grey)
        if code in 'bB':
            section('Balconies')
            depth = 1.33 if code=='B' else .88
            width = pitch-.33
            box(x,-depth/2-.03,z+.047,width,depth+.14,.161,pearl)
            for s in (-1,1):
                box(x+s*(width/2-.051),-depth/2,z+.548,.088,depth,1,grey)
            railing((x-width/2,-depth),(x+width/2,-depth),z+.12,1.018,.95,iron)
            if code=='B':
                box(x,-depth-.029,z+.562,width-.11,.084,.778,join)
                for k in range(1,5):
                    box(x+width*(k/5-.5),-depth-.081,z+.56,.038,.028,.765,ivory)
            else:
                for k in range(1,13):
                    box(x+width*(k/13-.5),-depth,z+.61,.026,.031,.963,iron)
            section('Doors and windows')


def roof_flat(w,d,z,cap=grey):
    box(0,0,z+.09,w+.363,d+.363,.197,cap)
    box(0,0,z+.198,w-.146,d-.146,.082,coal)
    for x,y,a,b in sides(w,d):
        with local(x,y,angle=a):
            box(0,0,z+.335,b+.093,.136,.33,cap)
            box(0,0,z+.522,b+.197,.218,.054,tin)


def wing(w,d,front,finish=cream,join=green,roof=tile,*,side=None,back=None,
         h=3.33,base=.32,rise=None,form='gable',style='country',plinth=rock,
         stacks=0,spouts=True,corner=True):
    """Rectangular wing with explicit floor rhythm and optional hipped or flat roof."""
    fronts = front.split('/')
    hs = [h]*len(fronts) if isinstance(h,(float,int)) else h
    assert len(hs)==len(fronts)
    side = side or 'a'*max(1,int(d/3.65))
    back = back or 'a'*max(1,int(w/3.68))
    eave = base+sum(hs)
    section('Foundation')
    if base:
        box(0,0,base/2,w+.074,d+.074,base,plinth)
    for i,(x,y,a,b) in enumerate(sides(w,d)):
        with local(x,y,angle=a):
            order = (front,side,back,side)[i].split('/')
            assert len(order) in (1,len(hs))
            z = base
            for k,height in enumerate(hs):
                elevation(b,z,height,order[k%len(order)],finish,join,style,i%2,
                          style=='modern' and (k+i)%4==2)
                if k and style!='plain':
                    section('String courses')
                    box(0,-.042,z-.045,b+.093,.124,.144 if style=='classic' else .081,
                        chalk if style=='classic' else grey)
                z += height
            section('Corner trim')
            if corner:
                for s in (-1,1):
                    u = s*(b/2-.12)
                    if style=='classic':
                        for k in range(int((eave-base)/.43)):
                            box(u,-.061,base+.21+.43*k,.36+.09*(k%2),.166,.40,lime)
                    else:
                        box(u,-.049,(base+eave)/2,.225,.109,eave-base,
                            brick if style=='works' else chalk)
            if style=='classic':
                box(0,-.06,z-.241,b+.171,.168,.133,lime)
                box(0,-.092,z-.092,b+.228,.207,.104,cream)
    section('Roof and rainwater')
    if form=='flat':
        roof_flat(w,d,eave,pearl)
        return eave
    rise = rise if rise is not None else min(4.21,d*.32)
    assert form!='hip' or w>=d
    metal = roof[0] in ('zinc','ribbed')
    gable(w,d,eave,rise,finish,roof,.304,form=='hip',
          ribs=round(w/.66) if metal and form!='hip' else 0,trim=iron if metal else wood)
    if spouts:
        for s in (-1,1):
            with local(0,-s*d/2,angle=0 if s>0 else 180):
                gutter(-w/2-.214,w/2+.214,-.342,eave-rise*.608/d-.127)
    for j in range(stacks):
        x = (j-(stacks-1)/2)*min(w/(stacks+.4),w-d if form=='hip' else w)
        stack(x,.413,eave+rise-1.024,eave+rise+.651)
    return eave


def canopy(x,y,z,w,d,mat,posts=0,pitch=.17):
    section('Shelter and brackets')
    with local(x,y,z):
        prism([(-w/2,-d,-pitch),(w/2,-d,-pitch),(w/2,0,0),(-w/2,0,0)],(0,0,-.115),mat)
        box(0,-d,-pitch-.132,w+.06,.098,.165,mat)
        if posts:
            for i in range(posts):
                u = (w-.413)*(i/(posts-1)-.5)
                box(u,-d+.146,-(z+pitch)/2,.139,.139,z-pitch,iron)
                box(u,-d+.146,-z+.19,.312,.317,.38,grey)
                for s in (-1,1):
                    if 0<=i+s<posts:
                        beam((u,-d+.146,-pitch-.732),(u+s*.762,-d+.146,-pitch-.097),.093,iron)
        else:
            for s in (-1,1):
                u = s*(w/2-.234)
                beam((u,-d+.031,-pitch-.126),(u,.036,-pitch-.742),.071,iron)


def sign(word,x,y,z,height,paint=teal,ink=ivory):
    section('Raised lettering')
    with local(x,y,z):
        width = height*(len(word)*1.319+.616)
        box(0,-.206,0,width,.266,height*1.696,paint)
        for t in (-1,1):
            box(0,-.348,t*height*.764,width-.074,.039,.046,ink)
        letters(word,-.5*height,height,ink,-.349-height*.055)


def dial(x,y,z,r):
    section('Clock')
    with local(x,y,z):
        for d,rad,mat in ((.153,r,iron),(.182,r*.901,ivory)):
            pipe((0,.04,0),(0,-d,0),rad,mat,32)
        for j in range(12):
            c,s=math.cos(TAU*j/12),math.sin(TAU*j/12)
            beam((.68*r*c,-.212,.68*r*s),(.837*r*c,-.212,.837*r*s),.046*r,iron)
        beam((0,-.227,0),(-.581*r,-.227,.297*r),.053*r,iron)
        beam((0,-.234,0),(.37*r,-.234,.21*r),.067*r,iron)


def dormers(w,d,z,rise,count,roof,join):
    section('Dormers')
    for j in range(count):
        u = (j-(count-1)/2)*min(w/(count+.534),3.842)
        with local(u,-d*.389,z+rise*.222-.077):
            depth = d*.224
            box(0,depth/2,.602,1.494,depth,1.204,cream)
            sash(0,.168,.983,.861,2,2,join,False)
            casing(0,.168,.983,.861)
            with local(0,depth/2,angle=90):
                gable(depth,1.494,1.194,.47,cream,roof,.157)


def vent(x,y,z,r=.391):
    section('Ventilation')
    drum(x,y,z,r,1.043,tin,16)
    drum(x,y,z+1.037,r*1.123,.248,iron,16)
    drum(x,y,z+1.277,r*1.431,.321,tin,16,r*.45)


def crest(x,y,z,r,mat):
    with local(x,y,z):
        for t,depth,m in ((1,-.122,mat),(.72,-.151,cream),(.43,-.178,mat)):
            prism([(0,depth,-r*t),(r*t,depth,0),(0,depth,r*t),(-r*t,depth,0)],(0,.21,0),m)


def colonnade(x,y,z,w,d,n,tri=True):
    section('Portico')
    with local(x,y):
        box(0,-d/2,.171,w+.43,d+.624,.342,rock)
        with local(y=-d-.264):
            stair(0,.34,w+.113,2)
        for i in range(n):
            u=(i/(n-1)-.5)*(w-.74)
            drum(u,-d+.2,.36,.226,z-.518,lime,12,.188)
            for a in (.381,z-.362):
                box(u,-d+.2,a,.653,.674,.193,chalk)
                drum(u,-d+.2,a+.078,.29,.131,cream,12)
        box(0,-d/2,z-.089,w+.202,d+.18,.329,cream)
        box(0,-d/2,z+.123,w+.469,d+.38,.124,chalk)
        if tri:
            top = min(w*.233,2.581)
            prism([(-w/2,-d,z+.181),(w/2,-d,z+.181),(0,-d,z+top)],(0,d,0),sand)
            for s in (-1,1):
                beam((s*(w/2+.21),-d-.092,z+.127),(0,-d-.092,z+top+.094),.238,lime,.161)
            crest(0,-d,z+top*.44,top*.244,ochre)


def cupola(x,y,z,width=3.46,clock=True,paint=cream):
    section('Cupola')
    with local(x,y,z):
        box(0,0,width*.415,width,width,width*.861,paint)
        for a,b,t,l in sides(width,width):
            with local(a,b,angle=t):
                if clock:
                    dial(0,0,.453*width,.305*width)
                else:
                    sash(0,.178*width,.732*width,.521*width,4,2,iron,False)
        box(0,0,.882*width,width+.36,width+.36,.178,cream)
        with local(angle=45):
            drum(0,0,.897*width,width*.81,width*.457,verdigris,4,width*.311)
            drum(0,0,1.335*width,width*.308,width*.613,verdigris,4,.057)
        drum(0,0,1.94*width,.055,.576,iron)
        drum(0,0,1.94*width+.402,.122,.121,brass)


def attic(x,y,z,w,d,form='flat',colour=grey):
    with local(x,y,z):
        section('Roof access')
        box(0,0,1.121,w,d,2.254,colour)
        with local(y=-d/2):
            door(0,0,1.04,2.09,teal,False,False)
        for s in (-1,1):
            with local(s*w/2,0,angle=s*90):
                sash(0,1.12,.637*d,.798,3,1,iron,False)
        if form=='flat':
            box(0,0,2.313,w+.411,d+.386,.186,iron)
        else:
            gable(w,d,2.241,1.043,colour,zinc,.174,ribs=9)


def awnings(xs,y,z,w):
    section('Striped canvas')
    with local(y=y):
        for x in xs:
            awning(x,z,w)


def vault(w,d,z,rise,cover=zinc,endwall=fog,frames=iron):
    """Segmented elliptic barrel roof. Radial end frames and cross ribs."""
    section('Barrel vault')
    n=22
    r=w/2+.19
    end=d/2+.191
    arc=[(r*math.cos(i*math.pi/n),rise*math.sin(i*math.pi/n)) for i in range(n+1)]
    for a,b in zip(arc,arc[1:]):
        prism([(b[0],-end,z+b[1]),(a[0],-end,z+a[1]),(a[0],end,z+a[1]),
               (b[0],end,z+b[1])],(0,0,-.154),cover)
    for s in (-1,1):
        with local(0,-s*d/2,z,0 if s>0 else 180):
            prism([(x,0,y-.068) for x,y in arc],(0,.138,0),endwall)
            box(0,-.036,.004,w+.316,.206,.234,frames)
            for i in range(2,n,2):
                x,y=arc[i]
                beam((x,-.068,.008),(x,-.068,y-.066),.093,frames)
    count=max(2,round(d/4))
    for k in range(count+1):
        y=(k/count-.5)*(d+.347)
        for a,b in zip(arc,arc[1:]):
            beam((a[0],y,z+a[1]),(b[0],y,z+b[1]),.117,frames,.144)
