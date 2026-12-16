"""Bake original leaf sprays and trunk grain for the native branch meshes.
No photographs, scanned assets, external textures or authoring files required.
"""
import math
import random
from pathlib import Path

from PIL import Image, ImageDraw

N = 512
rng = random.Random(45891)
rand = rng.uniform
canvas = Image.new('RGBA', (4*N, 2*N), (173, 169, 149, 0))
draw = ImageDraw.Draw(canvas)


def xy(p):
    x = max(.025, min(.975, .5 + p.real*.92))
    y = max(.025, min(.975, .96 - p.imag*.92))
    return int(N * (tile % 4 + x)), int(N * (tile // 4 + y))


def angle(a):
    return complex(math.cos(a),math.sin(a))


def tone(v, red=1., blue=1.):
    return tuple(min(255,max(0,int(v*c))) for c in (red,1.,blue)) + (255,)


def stem(a,b,w):
    draw.line([xy(a),xy(b)],tone(rand(69,119),1.31,.81),max(1,int(w*N)))


def leaf(base,direction,size,light):
    u = direction * size
    v = u*1j * rand(.14,.42)
    if tile == 2:
        v *= .42
    tint = rand(.75,1.25)
    left = tone(light, tint, .92)
    right = tone(light*.74, tint, .91)
    for side,c in [(1,left),(-1,right)]:
        edge = [base+u*x+v*y*side for x,y in ((0,0),(.19,.65),(.42,1),(.59,.83),(.68,.87),(.8,.55),(1,0))]
        draw.polygon([xy(p) for p in edge],c)
    if size > .045:
        draw.line([xy(base),xy(base+u*.86)],tone(light*1.07,1.04,.82),1)


def spray(a,b,scale,brightness):
    axis = (b-a)/abs(b-a)
    stem(a,b,.007*scale)
    for j in range(8):
        t=(j+1)/9
        p=a+(b-a)*t
        side=1-2*(j%2)
        v=axis*angle(side*rand(.46,1.14))
        q=p+v*rand(.095,.169)*scale*(1.18-.52*t)
        stem(p,q, .0035*scale)
        pairs=11 if tile==3 else 7 if tile in (1,2) else 5
        for k in range(1, pairs+1):
            r=p+(q-p)*(k/pairs)
            light=brightness*rand(.66,1.17)*(.81+.23*t)
            for sign in (-1,1):
                d=v*angle(sign*rand(.4,1.31))
                if tile==3:
                    draw.line([xy(r),xy(r+d*rand(.026,.061)*scale)],tone(light),max(1,int(4*scale)))
                else:
                    leaf(r,d,rand(.038,.081)*scale*(.73 if tile==1 else 1),light)


def cloud(center,rx,ry,size):
    # The middle and distant sprays resolve as connected, backlit lobes.
    # Keep branching gaps at the perimeter, with a darker interior behind.
    crotch=center-ry*.73j
    stem(.0j,crotch,.016)
    for layer in range(2):
        for j in range(23 if layer else 15):
            a=angle(j*2.39996+rand(-.33,.33))
            radius=rand(.51,.98) if layer else rand(.09,.54)
            tip=center+complex(rx*a.real,ry*a.imag)*radius
            fork=crotch+(tip-crotch)*rand(.36,.69)+a*.034j
            stem(crotch,fork,.009)
            stem(fork,tip,.005)
            light=rand(120,193)*(.82+.20*layer)*(.83+.24*tip.imag)
            for sign in (-1,1):
                d=a*angle(sign*rand(.38,1.02))
                pos=tip+d*rand(.014,.054)
                stem(tip,pos,.003)
                for k in range(44):
                    r=angle(rand(-3.14,3.14))*rand(0.,.081)
                    p=pos+r
                    if abs(p.real)>.454 or p.imag>.928 or p.imag<.043:
                        continue
                    leaf(p,d*angle(rand(-1.73,1.73)),size*rand(.48,1.09),rand(.71,1.23)*light)


for tile in range(8):
    if tile<4:
        stem(.0j,.81j,.011)
        for k in range(8):
            y=.07+k*.083
            x=(1-2*(k%2))*rand(.178,.33)*(1.-.5*y)
            spray(y*1j,x+1j*(y+rand(.14,.25)),.89,rand(142,215))
        spray(.53j,.06+.87j,.83,209)
    elif tile==4:
        cloud(.49j,.37,.355,.049)
    elif tile==5:
        for i in range(16):
            y=.085+i*.049
            x=(1-2*(i%2))*(1-y)*rand(.32,.44)
            spray(1j*(y+.09),x*.88+1j*(y+.035),.61,rand(129,197))
    elif tile==6:
        cloud(.51j,.36,.349,.065)
        for i in range(64):
            p=angle(rand(-3.1,3.1))*rand(.16,.389)+.51j
            x,y=xy(p)
            draw.ellipse([x-3,y-4,x+3,y+4],(255,56,39,255))
    else:
        draw.rectangle([3*N,N,4*N-1,2*N-1],tone(187))
        for i in range(19700):
            x=rng.randrange(3*N+9,4*N-10)
            y=rng.randrange(N,2*N)
            depth=rand(2,32)
            shade=tone(rand(89,227),1.05,.93)
            draw.line([(x,y),(x+rand(-4,4),y+depth*.53),(x+rand(-7,7),y+depth)],shade,rng.randrange(1,5))
root = Path(__file__).resolve().parents[2]/'build/foliage'
root.mkdir(exist_ok=True,parents=True)
canvas.save(root/'T_PannoniaSprays.png')
