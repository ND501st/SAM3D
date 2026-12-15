"""Shared construction details. The ground is XY, Z is up, front is -Y."""
from mesh import *
from math import pi,cos,sin,radians,sqrt,atan2,hypot
import random
rng=random.Random()
R=rng.uniform
S=(-1,1)
wood=('oak','B57F50')
pine=('oak','DEAD70')
dark=('oak','795037')
white=('paint','FAF4D8')
red=('paint','C2442A')
ochre=('paint','F9B435')
blue=('paint','23638F')
teal=('paint','24756B')
green=('paint','546746')
black=('paint','262D31')
iron=('iron','6B7980')
steel=('iron','BEC8C9')
oxide=('iron','A36040')
brass=('iron','DCAD61')
tyre=('rubber','343237')
lens=('china','FFF0C6')
stone=('stone','BDBBB1')
rope=('sacking','D8BB86')
canvas=('sacking','AFA782')
hay=('straw','EAC16A')
peat=('earth','6A482F')
coal=('rock','3D3C43')
def vary(m,k=.16): return shade(m,R(1-k,1+k))
def steps(n,span):
    return [(i-(n-1)/2)*span/max(1,n-1) for i in range(n)]
def rect(x,y,w,d):
    return [(x+u*w/2,y+v*d/2) for u,v in ((-1,-1),(1,-1),(1,1),(-1,1))]
def legs(w,d,h,t,m,z=0):
    for x,y in rect(0,0,w,d): box(x,y,z+h/2,t,t,h,m)
def boards(x,y,z,w,d,h,n,m,axis='x',gap=.006):
    for i in range(n):
        f=(i+.5)/n-.5
        if axis=='x': box(x,y+f*d,z,w,d/n-gap,h,vary(m))
        else: box(x+f*w,y,z,w/n-gap,d,h,vary(m))
def path(pts,r,m,n=8):
    for a,b in zip(pts,pts[1:]): pipe(a,b,r,m,n)
def axis_basis(axis):
    a=unit(axis)
    u=unit(cross((0,0,1) if abs(a[2])<.98 else (0,1,0),a))
    return u,cross(a,u)
def circles(p,r,n=24,axis=(0,0,1),offset=0):
    u,v=axis_basis(axis)
    return [plus(p,plus(mul(u,r*cos(a)),mul(v,r*sin(a)))) for a in [TAU*j/n+offset for j in range(n)]]
def bridge(row,nextrow,m):
    for i in range(len(row)):
        j=(i+1)%len(row)
        face([row[i],row[j],nextrow[j],nextrow[i]],m)
def lathe(x,y,z,profile,m,n=24,axis=(0,0,1),closed=False):
    # Radius and axial height pairs, traversing the outside from bottom to top.
    rows=[circles(plus((x,y,z),mul(axis,h)),r,n,axis) for r,h in profile]
    height=0
    span=TAU*max(r for r,h in profile)/n
    for a,b in zip(rows,rows[1:]):
        next_height=height+length(diff(a[0],b[0]))
        for i in range(n):
            j=(i+1)%n
            face([a[i],a[j],b[j],b[i]],m,[(i*span,height),((i+1)*span,height),((i+1)*span,next_height),(i*span,next_height)])
        height=next_height
    if closed: bridge(rows[-1],rows[0],m)
    else:
        face(rows[0][::-1],m)
        face(rows[-1],m)
def tube(a,b,r,t,m,n=20):
    h=length(diff(b,a))
    lathe(*a,[(r,0),(r,h),(r-t,h),(r-t,0)],m,n,unit(diff(b,a)),True)
def hoop(p,r,t,m=iron,axis=(0,0,1),n=24,k=6):
    lathe(*p,[(r+t*cos(a*TAU/k),t*sin(a*TAU/k)) for a in range(k)],m,n,axis,True)
def blob(x,y,z,a,b,c,m,n=10,k=6,rough=.0):
    # Faceted ellipsoids with optional broken edges. Split non-planar quads.
    prev=None
    for j in range(1,k):
        row=[]
        for i in range(n):
            phi=pi*(j/k-.5)
            theta=TAU*(i+.32*(j%2)*bool(rough))/n
            v=R(1-rough,1+rough) if rough else 1
            row.append((x+a*v*cos(theta)*cos(phi),y+b*v*sin(theta)*cos(phi),z+c*v*sin(phi)))
        for i in range(n):
            l=(i+1)%n
            if prev:
                face([prev[i],prev[l],row[l]],m)
                face([row[l],row[i],prev[i]],m)
            else: face([(x,y,z-c),row[l],row[i]],m)
            if j==k-1: face([(x,y,z+c),row[i],row[l]],m)
        prev=row
def bow(x,y,z,w,h,t,m,axis='x',n=14):
    # Arch from +X to -X, in a vertical plane.
    pts=[]
    for j in range(n+1):
        u=w*.5*cos(pi*j/n)
        pts.append((x+(u if axis=='x' else 0),y+(u if axis=='y' else 0),z+h*sin(pi*j/n)))
    path(pts,t,m)
def bolt(x,y,z,r=.014,m=steel):
    pipe((x,y+.007,z),(x,y-.009,z),r,m,6)
def wheel(x,y,z,r,w=.07,m=tyre,spokes=8):
    with local(x,y,z):
        axis=(0,1,0)
        lathe(0,0,0,[(r*.8,-w*.5),(r*.95,-w*.5),(r,-w*.3),(r,w*.3),(r*.95,w*.5),(r*.8,w*.5)],m,24,axis,True)
        tube((0,-w*.44,0),(0,w*.44,0),r*.815,r*.08,steel,24)
        pipe((0,-w*.76,0),(0,w*.76,0),r*.17,iron,14)
        for j in range(spokes):
            a=j*TAU/spokes
            pipe((0,0,0),(r*.79*cos(a),0,r*.79*sin(a)),r*.043,iron,6)
def shell(x,y,z,w,d,h,th,m):
    # Open rectangular vessel.
    box(x,y,z+th/2,w,d,th,m)
    for s in S:
        box(x,y+s*(d-th)/2,z+(h+th)/2,w,th,h-th,m)
        box(x+s*(w-th)/2,y,z+(h+th)/2,th,d-th*2,h-th,m)
def slatbox(w,d,h,m=wood,n=4,slats=5):
    boards(0,0,.018,w,d,.036,slats,m)
    legs(w-.115,d-.115,h-.02,.058,dark,.02)
    for j in range(n):
        for s in S:
            z=.036+(h-.036)*(j+.5)/n
            b=(h-.036)*.83/n
            box(0,s*(d/2-.013),z,w,.026,b,vary(m))
            box(s*(w/2-.013),0,z,.026,d-.054,b,vary(m))
            for side in S: bolt(side*(w/2-.058),s*d/2,z,.0085,iron)
def pallet(w=1.2,d=.8):
    for v in (-1,0,1):
        y=v*(d/2-.06)
        box(0,y,.012,w,.118,.024,wood)
        for i in (-1,0,1): box(i*(w-.13)/2,y,.061,.125,.11,.074,dark)
        box(v*(w-.13)/2,0,.109,.125,d,.022,wood)
    boards(0,0,.133,w,d,.026,7,pine,gap=.025)
def mound(x,y,rx,ry,h,m,grain=.09,n=120,z=0):
    # Broad uneven skirt and a slumped crest with individual loose fragments.
    def height(t,angle):
        return h*max(.0,(1-t**1.55))**1.18*(1+.075*sin(3*angle)*t+.07*cos(5*angle)*t)
    for j in range(9):
        ring=[]
        for i in range(26):
            a=i*TAU/26
            u=1-j/9
            t=u*(1+.044*sin(a*7)+R(-.044,.044))
            ring.append((x+rx*(cos(a)*t+.12*(1-u)),y+ry*(sin(a)*t-.08*(1-u)),z+height(u,a)*R(.94,1.05)))
        if j:
            for i in range(26):
                l=(i+1)%26
                face([prev[i],prev[l],ring[l]],vary(m,.09))
                face([prev[i],ring[l],ring[i]],vary(m,.09))
        else:
            for i in range(26): face([(x,y,z),ring[(i+1)%26],ring[i]],m)
        prev=ring
    for i in range(26): face([prev[i],prev[(i+1)%26],(x+rx*.12,y-ry*.08,z+h)],m)
    for i in range(n):
        a=R(0,TAU)
        t=sqrt(R(.001,1.24))
        r=grain*R(.32,1.07)
        zz=max(r,height(t,a))
        blob(x+rx*(cos(a)*t+.12*(1-t)),y+ry*(sin(a)*t-.08*(1-t)),z+zz,r,r*R(.65,1.12),r*.88,vary(m,.38),6,4,.17)
def roll(x,y,z,r,h,m,n=24):
    lathe(x,y,z,[(.91*r,0),(r,h*.07),(r,h*.93),(.91*r,h)],m,n)
def sack(x,y,z,m=rope):
    with local(x,y,z):
        lathe(0,0,0,[(.195,0),(.24,.06),(.238,.29),(.21,.46),(.085,.565),(.055,.59),(.12,.675),(.069,.675),(.036,.625)],m,13)
        for j in range(3): hoop((0,0,.583+.011*j),.068,.008,dark,n=12)
        for j in range(13):
            with local(angle=360*j/13):
                beam((0,-.207,.435),(0,-.076,.574),.016,vary(m))
def disc(x,y,z,r,d,m,n=24):
    pipe((x,y+d/2,z),(x,y-d/2,z),r,m,n)
def flute(x,y,z,r,h,m,n=12):
    for j in range(n):
        a=TAU*j/n
        drum(x+r*cos(a),y+r*sin(a),z,.012,h,m,6)
def log(x,y,z,l,r,m=('bark','795039')):
    pipe((x-l/2,y,z),(x+l/2,y,z),r,vary(m),14)
    for s in S:
        a=x+s*(l/2+.001)
        p=circles((a,y,z),r*.91,14,(s,0,0))
        face(p,('endgrain','E1B779'),[(.275+.26*(yy-y)/r,.275+.26*(zz-z)/r) for xx,yy,zz in p])
def rodgrid(x,y,z,w,h,stepsx,stepsz,t,m):
    for i in steps(stepsx,w): drum(x+i,y,z,t,h,m,6)
    for j in steps(stepsz,h): pipe((x-w/2,y+t,z+h/2+j),(x+w/2,y+t,z+h/2+j),t,m,6)

GLYPHS = {
    'A': ('0026', '2636', '3650', '1242'),
    'B': ('0006', '0646', '4655', '5554', '5443', '4303', '4352', '5251', '5140', '4000'),
    'C': ('5616', '1605', '0501', '0110', '1050'),
    'E': ('5606', '0600', '0050', '0343'),
    'L': ('0600', '0050'),
    'P': ('0006', '0646', '4655', '5554', '5443', '4303'),
    'S': ('5616', '1605', '0504', '0413', '1343', '4352', '5251', '5140', '4000'),
    'Y': ('0623', '4623', '2320'),
    '1': ('0516', '1610', '0020'),
    '2': ('0516', '1646', '4655', '5554', '5400', '0050'),
    '3': ('0646', '4655', '5554', '5443', '4323', '4352', '5251', '5140', '4000'),
}
GLYPHS.update({
    'D':'0006 0636 3654 5452 5230 3000','F':'0006 0656 0343','G':'5616 1605 0501 0110 1050 5053 5333',
    'H':'0006 0353 5056','I':'1646 3630 1040','J':'1656 5651 5140 4010 1001','K':'0006 0256 2350',
    'M':'0006 0623 2356 5650','N':'0006 0650 5056','O':'1646 4655 5551 5140 4010 1001 0105 0516',
    'R':'0006 0646 4655 5554 5443 4303 2350','T':'0656 3630','U':'0601 0110 1040 4051 5156',
    'V':'0620 2030 3056','W':'0610 1023 2340 4056','X':'0056 0650','Z':'0656 5600 0050',
    '4':'0643 4353 4640','5':'5606 0603 0343 4352 5251 5140 4000','6':'5616 1605 0501 0110 1040 4051 5153 5303',
    '7':'0656 5610','8':'1646 4655 5551 5140 4010 1001 0105 0516 0353','9':'5055 5546 4616 1605 0503 0353',
    ' ':'','-':'0353'})
GLYPHS['0']=GLYPHS['O']
def word(text,x,y,z,h,m):
    k=h/6
    for i,ch in enumerate(text):
        xx=x+(i-(len(text)-1)*.5)*k*7.35-k*2.5
        glyph=GLYPHS[ch]
        for j,code in enumerate(glyph.split() if isinstance(glyph,str) else glyph):
            a,b,c,d=[k*int(q) for q in code]
            if a==c and b==d:continue
            yy=y-j*.002*k
            t=(xx+a,yy,z+b-3*k)
            u=(xx+c,yy,z+d-3*k)
            pad=mul(unit(diff(u,t)),.388*k)
            beam(diff(t,pad),plus(u,pad),.971*k,m)
