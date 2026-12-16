"""Original scenic ground vehicles. Run with Blender 5.2 background --factory-startup."""
import bpy
import json
import struct
import sys
import random
from math import pi, sin, cos, tau
from mathutils import Vector, Matrix
from pathlib import Path
import numpy as np

ROOT = Path(__file__).resolve().parents[2]
data = ROOT / 'data/scenery/basic_models.json'
catalogue = json.loads(data.read_text(encoding='utf8'))
out = ROOT / 'out/Fleet'
runtime = ROOT / 'build/placement/runtime'
for directory in (out, runtime):
    directory.mkdir(exist_ok=True, parents=True)

def rgb(h):
    return tuple((v/255)**2.2 for v in bytes.fromhex(h.strip('#')))

rubber, tread, iron, edge, glass, lamp, red, sand, fabric, chalk = map(rgb,
    '252522 403c34 363a37 868378 263c47 f5dfac a02e19 968365 73694d c2bfad'.split())
sides = (-1, 1)
def tint(col, v):
    return tuple(c*v for c in col)

def use(name='Hull', pivot=(0,0,0), axis=None):
    global batch
    batch = parts.setdefault(name, [[], [], [], pivot, axis, []])

def solid(points, faces, col):
    verts, polys, colors = batch[:3]
    base = len(verts)
    verts.extend(points)
    polys.extend(tuple(base+i for i in face) for face in faces)
    surface=1 if col in (rubber,tread) else 2 if col in (glass,lamp,red) else 3 if col==fabric else 4 if col==edge else 0
    batch[5].extend([surface]*len(points))
    col = tint(col or paint, rng.uniform(.89,1.09))
    colors.extend([col]*len(points))

def loft(rings, col=None):
    n = len(rings[0])
    faces = [tuple(reversed(range(n)))]
    for i in range(len(rings)-1):
        for j in range(n):
            a, b = n*i+j, n*i+(j+1)%n
            faces.append((a,b,b+n,a+n))
    faces.append(tuple(range(n*(len(rings)-1), n*len(rings))))
    solid([p for ring in rings for p in ring],faces,col)

def box(x,y,z,l,w,h,col=None, bevel=0, slope=1, rot=0):
    rings = []
    for sign in sides:
        a,b = l*.5,w*.5
        if sign>0:
            a *= slope
            b *= slope
        q = min(bevel,a*.8,b*.8)
        path = [(a,-b),(a,b),(-a,b),(-a,-b)]
        if q and lod < 2:
            path = [(a,-b+q),(a,b-q),(a-q,b),(-a+q,b),(-a,b-q),(-a,-b+q),(-a+q,-b),(a-q,-b)]
        rings.append([(x+u*cos(rot)+sign*h*.5*sin(rot), y+v,
                       z-u*sin(rot)+sign*h*.5*cos(rot)) for u,v in path])
    if not lod and min(l,w,h)>.062:
        d=min(.013,h*.11,w*.063,l*.063)
        near,far=np.asarray(rings)
        v=np.array([sin(rot),0,cos(rot)])
        def inset(row):
            centre=row.mean(axis=0)
            off=row-centre
            return row-d*(np.sign(off[:,1,None])*np.array([0,1,0])+
                          np.sign(off[:,0,None])*np.array([cos(rot),0,-sin(rot)]))
        rings=[inset(near),near+d*v,far-d*v,inset(far)]
    loft(rings,col)

def rod(a,b,r,col=None,n=12,end=None):
    start,finish = Vector(a),Vector(b)
    axis = (finish-start).normalized()
    u = axis.orthogonal().normalized()
    v = axis.cross(u)
    n = max(5,n//(1+lod))
    circle = [cos(tau*i/n)*u+sin(tau*i/n)*v for i in range(n)]
    sections=[(start,r),(finish,end or r)]
    if key in carrier_bodies.FINISH and not lod:
        # A small highlight around cylindrical castings. Keep the original bounds.
        radius=end or r
        d=min(.008,r*.074,radius*.074,(finish-start).length*.162)
        sections=[(start,r-d),(start+axis*d*.29,r-d*.29),(start+axis*d,r),
                  (finish-axis*d,radius),(finish-axis*d*.29,radius-d*.29),(finish,radius-d)]
    loft([[tuple(p+e*radius) for e in circle] for p,radius in sections],col)

def disc(x,y,z,r,h,col=None,n=24):
    rod((x,y,z-h/2),(x,y,z+h/2),r,col,n)

def wheel(x,y,z,r,w,s,track,index):
    use('Wheel_%s_%02d'%('L' if s<0 else 'R',index),(x,y,z),'Y')
    def layer(offset,radius,depth,col,n=28):
        q = y+s*offset
        rod((x,q-depth/2,z),(x,q+depth/2,z),radius,col,n)
    if track or lod:
        layer(0,r,w,rubber if not track else iron,36)
    else:
        # Rounded sidewall and a sunk pressed rim. Rings advance along the axle.
        path=[(-.464,.635),(-.514,.738),(-.509,.83),(-.45,.925),(-.357,.971),
              (.357,.971),(.45,.925),(.509,.83),(.514,.738),(.464,.635)]
        loft([[(x+r*rad*cos(a),y+d*w,z-r*rad*sin(a)) for a in
              (tau*i/40 for i in range(40))] for d,rad in path],rubber)
    layer(w*.44,r*(.85 if track else .566),w*.16,paint)
    if lod<2:
        layer(w*.53,r*.53,w*.04,shade)
        layer(w*.56,r*.34,w*.08,paint)
        layer(w*.62,r*.187,w*.09,shade,12)
    if not lod:
        ferrule(x,y+s*w*.533,z,r*(.81 if track else .556),.014,shade)
        ferrule(x,y+s*w*.528,z,r*(.752 if track else .821),.012,iron if track else rubber)
        if not track:
            ferrule(x,y+s*w*.467,z,r*.63,.018,rubber)
            ferrule(x,y+s*w*.506,z,r*.72,.009,tread)
            for i in range(8):
                a=tau*(i+.5)/8
                u,v=x+r*.43*cos(a),z+r*.43*sin(a)
                rod((u,y+s*w*.548,v),(u,y+s*w*.56,v),r*.063,rubber,12)
            ferrule(x,y+s*w*.5,z,r*.884,.009,tread)
        for i in range(8):
            a=tau*i/8
            u,v=x+r*.43*cos(a),z+r*.43*sin(a)
            rod((u,y+s*w*.55,v),(u,y+s*w*.60,v),r*.045,edge,6)
        if not track:
            for i in range(32):
                a=tau*i/32
                for j in sides:
                    theta=a+j*.048
                    box(x+r*.977*sin(theta),y+j*w*.254,z+r*.977*cos(theta),
                        r*.136,w*.49,r*.091,rubber,.016,rot=theta)
    use()

def chassis():
    if tracked:
        n = 5 if key in ('t55','t55_rebels','m110','sk105') else 7 if key in ('m1','leopard1','leopard2','p40') else 6
        run = L*.72
        r = min(.45,run/(2*n)*.95)
        for s in sides:
            y = s*W*.405
            for i in range(n):
                wheel(run*((i+.5)/n-.5),y,r+.066,r,W*.143,s,True,i)
            for j in sides:
                wheel(j*L*.411,y,.64,.29,W*.14,s,True,n+(j+1)//2)
            box(0,y,.49,L*.81,W*.12,.78,rubber,.13)
            path = [(-L*.36,.036),(L*.36,.036),(L*.447,.5),(L*.448,.79),
                    (L*.414,.968),(-L*.414,.968),(-L*.448,.79),(-L*.447,.5)]
            for (x,z),(u,v) in zip(path,path[1:]+path[:1]):
                length = ((u-x)**2+(v-z)**2)**.5
                from math import atan2
                angle = -atan2(v-z,u-x)
                count = max(1,round(length/.16)) if not lod else 1
                for i in range(count):
                    f=(i+.5)/count
                    a,b=x+(u-x)*f,z+(v-z)*f
                    box(a,y,b,length/count*.99,W*.18,.071,tread,rot=angle)
                    if not lod:
                        box(a+.019*sin(angle),y,b-.019*cos(angle),.048,W*.173,.071,iron,rot=angle)
                        rod((a,y+s*W*.09,b),(a,y+s*W*.095,b),.023,edge,6)
            box(0,y,1.04,L*.965,W*.2,.094,paint,.075)
            if key in ('m1','leopard2','t72','t64','m2','m3','marder'):
                for i in range(7):
                    box((i-3)*L*.13,s*W*.494,.9,L*.128,.07,.49,paint,.015)
    else:
        n = m.get('axles',3)
        r = min(W*.204,L/(n*2.9))
        for s in sides:
            for i in range(n):
                x = L*([-.36,-.18,.33][i] if n==3 and truck else .7*(i/(n-1)-.5))
                wheel(x,s*W*.41,r*1.025,r,W*.155,s,False,i)
                if key!='uaz469':
                    box(x,s*W*.412,2.05*r,r*2.42,W*.192,.082,paint,.066)
    box(0,0,.68,L*.86,W*.62,.47,shade,.14,.93)

def vents(x,y,z,l,w):
    box(x,y,z,l,w,.044,iron,.04)
    if lod<2:
        for i in range(12):
            box(x+l*((i+.5)/12-.5),y,z+.029,l*.047,w*.96,.035,shade,rot=.3)

def hatch(x,y,z,r):
    disc(x,y,z+.033,r,.066,shade)
    disc(x,y,z+.077,r*.93,.043,paint)
    if not lod:
        for s in sides:
            disc(x,y+s*.08,z+.126,.014,.064,iron,6)
        rod((x,y-.09,z+.157),(x,y+.09,z+.157),.014,iron,6)

def details():
    for s in sides:
        y = s*W*.31
        for j in sides:
            a = j*L*.476
            z = min(H*.48,1.19)+.16 if truck else 1.16
            if truck:
                y=s*W*.38
                a=j*L*.49
            box(a-j*.134,y,z,.31,.265,.249,shade,.038)
            if not lod:
                for k in sides:
                    rod((a+j*.072,y+k*.111,z-.089),(a+j*.072,y+k*.111,z+.119),.012,iron,6)
                rod((a+j*.072,y-.115,z+.119),(a+j*.072,y+.115,z+.119),.012,iron,6)
            rod((a-j*.09,y,z),(a+j*.053,y,z),.107,iron)
            rod((a+j*.052,y,z),(a+j*.059,y,z),.078,lamp if j==1 else red)
        if not truck and not lod:
            box(0,s*W*.422,1.04,L*.96,.157*W,.09,shade,.03)
            for i in range(18):
                x=(i-8.5)*L*.051
                disc(x,s*W*.478,1.1,.017,.026,edge,6)
    box(-L*.449,0,.78,.164,W*.74,.13,iron)
    if lod<2:
        for s in sides:
            y=s*W*.281
            box(L*.437,y,.76,.24,.14,.18,shade)
            for k in sides:
                rod((L*.46,y+k*.056,.79),(L*.505,y+k*.056,.713),.027,iron)
            rod((L*.505,y-.078,.713),(L*.505,y+.078,.713),.027,edge)
        if not truck:
            for i in range(15):
                a,b=i/15,(i+1)/15
                def link(t):
                    return (L*(.503-.052*sin(pi*t)),W*(t-.5)*.56,.718-.201*sin(pi*t))
                rod(link(a),link(b),.019,iron,8)


def cabin(x,l,w,b,h,windows):
    box(x,0,b+h*.5,l,w,h,paint,.09)
    box(x,0,b+h,l+.06,w+.07,.071,shade,.09)
    for s in sides:
        if windows:
            box(x+l*.5,s*w*.236,b+h*.7,.05,w*.434,h*.38,glass,.01)
            box(x,s*w*.5,b+h*.7,l*.76,.045,h*.36,glass)
            if not lod:
                rod((x+l*.53,s*.08,b+h*.53),(x+l*.53,s*w*.31,b+h*.8),.014,iron)
                rod((x+l*.3,s*w*.5,b+h*.69),(x+l*.37,s*w*.615,b+h*.78),.021,iron)
                box(x+l*.37,s*w*.615,b+h*.78,.079,.16,.27,iron,.03)
        else:
            for i in range(3):
                a=x+l*(i-1)*.312
                box(a,s*w*.501,b+h*.52,l*.302,.04,h*.82,shade)
                box(a,s*(w*.5+.027),b+h*.52,l*.29,.028,h*.78)
                box(a,s*(w*.5+.048),b+h*.7,l*.19,.026,h*.19,glass)
        if lod<2:
            box(x-l*.24,s*(w*.5+.04),b+h*.406,.19,.053,.044,iron)
            box(x,s*w*.5,b-.07,l*.76,.27,.066,iron)

def lorry():
    b = min(1.19,H*.48)
    box(0,0,b-.11,L*.97,W*.85,.22,shade,.07)
    cabin(L*.18,L*.202,W*.9,b,min(1.58,H-b-.06),True)
    box(L*.38,0,b+.33,L*.21,W*.64,.68,paint,.096,.92)
    box(L*.49,0,b+.27,.09,W*.53,.53,rubber,.034)
    if not lod:
        for k in sides:
            box(L*.49+.054,k*W*.263,b+.27,.065,.043,.573,shade,.016)
            box(L*.49+.054,0,b+.27+k*.267,.065,W*.535,.038,shade,.014)
            box(L*.384,k*.216*W,b+.66,.185*L,.021,.027,shade)
            # Rounded fender, fall panel, short rubber apron.
            box(.379*L,k*W*.4,b+.113,L*.201,W*.19,.078,paint,.046)
            box(.28*L,k*W*.401,b-.146,.068,W*.186,.561,shade,.021,rot=.195)
            box(.265*L,k*W*.401,b-.529,.04,W*.18,.281,rubber,.009)
            for j in sides:
                rod((.495*L,k*.369*W+j*.122,b+.087),(.495*L,k*.369*W+j*.122,b+.248),.012,edge,6)
        for j in range(7):
            box(L*.49+.04,0,b+.27+(j-3)*.067,.014,W*.506,.012,iron)
        box(.495*L+.091,-W*.266,b-.25,.02,.432,.119,iron)
        for j in range(6):
            box(.495*L+.105,-W*.266+(j-2.5)*.057,b-.25,.008,.024,.063,chalk)
    if lod<2:
        for i in range(15):
            box(L*.49+.054,W*.033*(i-7),b+.27,.04,.027,.5)
    box(L*.495,0,b-.25,.16,W,.18,shade,.07)
    if not lod:
        for s in sides:
            stencil(L*.18,s*(W*.45+.009),b+.294,s)
            for i in range(9):
                box(L*(.31+i*.011),s*W*.313,b+.36,.022,.026,.264,iron)
            rod((L*.078,s*W*.433,b),(L*.078,s*W*.433,b+1.61),.041,iron)
            box(L*.18,s*W*.43,b-.31,L*.16,.36,.084,iron)
    x = -L*.207
    if m.get('body')=='tank':
        r = W*.4
        rod((-L*.482,0,b+r),(.06*L,0,b+r),r,paint,40)
        for i in (-.42,-.2,.01):
            rod((L*i,0,b+r),(L*i+.075,0,b+r),r+.03,shade,40)
        hatch(x,0,b+2*r,.29)
    elif key in ('bm21','mlrs') or m.get('missiles'):
        cargo(x,b,L*.53)
    elif m.get('body')=='box':
        cabin(x,L*.534,W*.93,b,min(2.02,H-b-.05),False)
    else:
        h = .84
        box(x,0,b,L*.55,W*.95,.13)
        for s in sides:
            for i in range(4):
                box(x,s*W*.46,b+(i+.5)*h/4,L*.55,.07,h*.225)
            for i in range(5):
                box(x+(i-2)*L*.13,s*W*.477,b+h*.48,.074,.049,h,shade)
            box(x+s*L*.27,0,b+h*.5,.07,W*.91,h)
        cover(x,b+h-.064,L*.54,W*.9,.82) if not lod else box(x,0,b+h+.32,L*.54,W*.893,.77,fabric,.15,.86)

def cargo(x,b,l):
    use('Rack',(x,0,b),'Z')
    disc(x,0,b+.16,W*.27,.32,shade)
    box(x,0,b+.38,l,W*.8,.17,shade,.09)
    n=m.get('missiles',m.get('rails',3))
    rows=2 if n>4 else 1
    n//=rows
    for row in range(rows):
        w=W*.84/n
        for i in range(n):
            y=w*(i-(n-1)*.5)
            if key in ('bm21','mlrs','strela10','osa_9a33','dummy_osa','strela1_9p31'):
                z=b+.47+(.5+row)*min(w*.88,.51)
                box(x,y,z,l,w*.95,min(w*.86,.5),paint,.048)
                if not lod:
                    for f in (-.412,-.223,.225,.412):
                        box(x+f*l,y,z,.06,w*.969,min(w*.88,.516),shade,.012)
                for j in sides:
                    box(x+j*l*.5,y,z,.04,w*.83,min(w*.74,.44),shade,.04)
            elif key in ('s75_transloader','s125_transloader','kub_transloader'):
                import types,enamel
                style=key.split('_')[0]
                model=field_service.Skin(types.SimpleNamespace(**globals()))
                centre=b+.47+l*{'s75':.068,'s125':.074,'kub':.062}[style]
                for k in (-.281,.178):
                    box(x+k*l,y,b+.47+l*.022,l*.039,l*.135,l*.049,shade,.026)
                    box(x+k*l,y,b+.47+l*.018,l*.046,l*.146,l*.016,paint,.018)
                enamel.enamel_prop(model,x,y,centre,l,0,style)
            else:
                r=min(.285,w*.398)
                z=b+.47+r
                rod((x-l*.48,y,z),(x+l*.36,y,z),r,chalk,24)
                rod((x+l*.36,y,z),(x+l*.52,y,z),r,edge,24,.018)
                for j in (-.34,.19):
                    rod((x+j*l,y,z),(x+j*l+.091,y,z),r*1.05,iron,20)
    use()

def stencil(x,y,z,s):
    # Fictional fleet numbers. Individual strokes sit on a bolted plate.
    box(x,y,z,.605,.045,.287,shade,.018)
    number=str(100+sum((i+1)*ord(c) for i,c in enumerate(key))%900)
    for i,digit in enumerate(number):
        u=x-s*(i-1)*.171
        for idx in ('012345','12','01643','01623','5612','05623','056234','012','0123456','012356')[int(digit)]:
            a,b=((0,1),(1,.5),(1,-.5),(0,-1),(-1,-.5),(-1,.5),(0,0))[int(idx)]
            box(u-s*.056*a,y+s*.025,z+.099*b,.019 if a else .107,.008,.092 if a else .019,chalk)

def armour():
    b = 1.48 if tank else min(1.94,H*.704)
    if m.get('radar'):
        b=1.58
    box(0,0,(b+.74)/2,L*.977,W*.865,b-.74,paint,.29,.82)
    box(0,0,b,L*.813,W*.72,.097,shade,.12)
    vents(-L*.304,0,b+.06,L*.173,W*.53)
    for s in sides:
        for i in range(4):
            a=L*(i-1.6)*.193
            y=s*W*.411
            box(a,y,1.229,L*.186,W*.149,.273,paint,.038)
            box(a,y,1.371,L*.186,W*.151,.044,shade,.034)
            if not lod:
                for j in sides:
                    box(a+j*.29*L*.18,y+s*W*.075,1.303,.052,.028,.113,edge)
        if tank and key.startswith('t'):
            y=s*W*.212
            box(-L*.457,y,1.094,.71,.81,.139,shade,.048)
            rod((-L*.512,y-.497,1.32),(-L*.512,y+.497,1.32),.254,paint,24)
            for j in sides:
                rod((-L*.512,y+j*.32,1.32),(-L*.512,y+j*.32+.062,1.32),.269,shade,24)
    if not tracked:
        cabin(L*.329,L*.172,W*.716,b,.524,True)
    return carried(b)

def carried(b):
    if m.get('missiles'):
        cargo(0,b,L*.43)
        b+=1.49 if m.get('missiles')==6 else 0
    elif m.get('gun') or m.get('turret'):
        use('Upper',(0,0,b),'Z')
        wide = .72 if tank or key in ('m109','m110','2s1','2s3','zsu_23_4') else .443
        w=W*wide
        h=min(1.08,max(.43,H-b-.22))
        if key=='zsu_23_4':
            h=.87
        disc(0,0,b+.1,w*.461,.235,shade,36)
        if key in ('t55','t55_rebels','t64','t72','m60a3','leopard1','sk105','bmp1','bmp1_warsaw_pact'):
            n=[64,24,10][lod]
            loft([[(cos(tau*i/n)*w*r*1.17,sin(tau*i/n)*w*r,b+z*h+.071) for i in range(n)]
                  for r,z in ((.43,0),(.495,.12),(.52,.27),(.514,.41),(.48,.61),(.437,.796),(.38,.94),(.29,1))])
        else:
            box(-w*.089,0,b+h*.5+.081,w*1.31,w,h,paint,.24,.79 if tank else .92)
        hatch(-w*.087,w*.159,b+h+.089,w*.132)
        box(.06,-w*.2,b+h+.149,w*.217,.206,.142,shade,.035)
        box(.06+w*.11,-w*.2,b+h+.158,.021,.16,.065,glass)
        for s in sides:
            box(-w*.399,s*w*.435,b+h*.46,max(.65,w*.408),w*.218,.35,shade,.045)
            if lod<2:
                for i in range(3):
                    a=-w*.53+i*w*.13
                    rod((a,s*w*.54,b+h*.24),(a,s*w*.54,b+h*.76),.018,edge)
        if not lod:
            for s in sides:
                stencil(-w*.399,s*(w*.54+.006),b+h*.46,s)
        rod((-w*.36,-w*.25,b+h*.69),(-w*.45,-w*.25,b+h+1.11),.019,iron,8,.007)
        z=b+h*.53
        end=L*.5+max(.25,M-L) if m.get('gun') else w*.95
        r=.105 if tank else .074
        box(.51*w,0,z,.46,w*.32,h*.69,paint,.09,.85)
        for i in range(m.get('barrels',1)):
            y=(i-(m.get('barrels',1)-1)*.5)*.19
            rod((.51*w,y,z),(end,y,z),r,paint,24)
            rod((.51*w,y,z),(.73*w,y,z),r*1.52,shade,20)
            rod((end-.18,y,z),(end+.01,y,z),r*1.19,iron,20)
            rod((end,y,z),(end+.022,y,z),r*.76,rubber,20)
        use()
        b+=h+.24
    elif not radar:
        hatch(.13*L,0,b+.073,.326)
        if m.get('mast'):
            disc(0,0,b+.83,.04,1.65,iron)
    return b


def aerial(base):
    width=m.get('span_m',m.get('diameter_m',min(W*1.35,H*.71)))
    height=min(m.get('antenna_h_m',width*.79), max(.89,H-base-.16))
    z=max(H-height*.5,base+.16+height*.5)
    r=min(.29,W*.067)
    disc(0,0,(base+z)*.5-.084,r,z-base+.168,shade)
    disc(0,0,base+.06,r*1.75,.17,paint)
    if z-base>1.7:
        for s in sides:
            for j in sides:
                rod((j*W*.184,s*W*.27,base-.047),(0,0,z-height*.5-.05),.044,iron)
    disc(0,0,z-height*.5-.06,r*1.62,.15,paint)
    use('Crown',(0,0,z),'Z')
    box(0,0,z,r*1.38,width*.86,r*.95,iron)
    nx = [20,10,6][lod]
    ny = [10,6,4][lod]
    def point(i,j):
        u,v=i/nx*2-1,j/ny*2-1
        curved=m.get('radar')!='bar'
        return (width*.097*(u*u+v*v) if curved else 0,
                u*width*.5,z+height*.5*v*(1-.34*u*u if curved else 1))
    gauge=max(.013,width*.006)
    for i in range(nx+1):
        for j in range(ny+1):
            p=point(i,j)
            if i<nx:
                rod(p,point(i+1,j),gauge,paint,6)
            if j<ny:
                rod(p,point(i,j+1),gauge,shade,6)
            if not lod and i<nx and j<ny and (i+j)%2==0:
                rod(p,point(i+1,j+1),gauge*.46,edge,5)
    for s in sides:
        for t in sides:
            rod((0,0,z),point(nx*(s+1)//2,ny*(t+1)//2),gauge*1.77,paint,8)
    use()

sys.path.insert(0,str(Path(__file__).parent))
import field_service, road_bodies, site_bodies, carrier_bodies, pavilion
BESPOKE=set(carrier_bodies.PROFILES)|set(site_bodies.BODIES)|set(road_bodies.BODIES)|set(field_service.BODIES)|{'uaz469','ural_truck','motorcycle','atz_38'}

def model():
    use()
    if key=='pu12m':
        import types,post_exterior
        post_exterior.build(types.SimpleNamespace(**globals()))
        return
    if key in pavilion.SITES:
        import types
        pavilion.build(types.SimpleNamespace(**globals()))
        return
    if key in ('m1','m60a3','leopard1','leopard2','t55','t55_rebels','t72','t64','sk105'):
        import types,line_bodies
        line_bodies.build(types.SimpleNamespace(**globals()))
        use()
        return
    if key in ('bmp1','bmp1_warsaw_pact','bmp2','marder'):
        import types, profile_bodies
        profile_bodies.build(types.SimpleNamespace(**globals()))
        use()
        return
    if key in ('m113','saurer_4k4f','btr70','m3'):
        import types, study_bodies
        study_bodies.build(types.SimpleNamespace(**globals()))
        use()
        return
    if key in ('btr60','btr60_rebels','m2'):
        import types, portrait_bodies
        portrait_bodies.build(types.SimpleNamespace(**globals()))
        use()
        return
    import types, exhibit_bodies
    if key in exhibit_bodies.VEHICLES or key in carrier_bodies.FINISH:
        exhibit_bodies.build(types.SimpleNamespace(**globals()))
        return
    if key in carrier_bodies.PROFILES:
        import types
        deck=carrier_bodies.build(types.SimpleNamespace(**globals()))
        if truck:
            cargo(-L*.207,min(1.19,H*.48),L*.53)
        else:
            use('Legacy')
            level=carried(deck)
            if radar:
                use('Legacy')
                aerial(level)
            if not parts['Legacy'][0]:
                del parts['Legacy']
        use()
        return
    if key in BESPOKE:
        import types
        sys.path.insert(0,str(Path(__file__).parent))
        import uaz469_model, service_bodies
        factory={**site_bodies.BODIES,**road_bodies.BODIES,**field_service.BODIES,'uaz469':uaz469_model.build, 'motorcycle':service_bodies.motorcycle, 'ural_truck':service_bodies.cargo,
                 'atz_38':service_bodies.tanker}
        factory[key](types.SimpleNamespace(**globals()))
        if key in road_bodies.BODIES:
            use('Legacy')
            x,b=-L*.207,min(1.19,H*.48)
            if key=='technical':
                disc(x,0,b+.43,.06,.86)
                rod((x-.39,0,b+.86),(x+.8,0,b+.86),.053,iron)
            elif radar:
                aerial(3.22)
            elif key=='tzm_9t217':
                cargo(x,b+.28,L*.52)
            elif m.get('missiles'):
                cargo(x,b,L*.53)
            if not parts['Legacy'][0]:
                del parts['Legacy']
            use()
        return
    if kind=='mast':
        disc(0,0,.18,.81,.36,iron)
        for s in sides:
            for j in sides:
                a,b=.366*s,.366*j
                rod((a,b,0),(a,b,H*.886),.057,paint)
                for i in range(14):
                    rod((a,b,i),(-a,b,i+1),.027,shade)
                    rod((a,b,i),(a,-b,i+1),.027,shade)
                rod((a,b,10),(s*2,j*2,.01),.019,iron)
        use('Crown',(0,0,14),'Z')
        disc(0,0,15,.067,2,iron)
        for z in (14.3,15.2,15.91):
            box(0,0,z,.18,2,.102)
    elif key=='cp_tent':
        box(0,0,1.085,L,W,2.17,fabric,.12,.976)
        box(0,0,2.81,L,W,1.38,fabric,.16,.21)
        for s in sides:
            for i in range(7):
                a=(i-3)*1.92
                rod((a,s*W*.488,2.15),(a,s*W*.71,.024),.018,sand)
                disc(a,s*W*.71,.109,.032,.218,iron)
                box(a,s*W*.499,1.33,.907,.05,.581,shade)
                box(a,s*W*.505,1.33,.762,.041,.465,glass)
            box(s*L*.498,0,.988,.11,1.79,1.976,shade)
        use('Flap',(L*.506,-.81,1),'Z')
        box(L*.506,0,1,.057,1.62,1.98,fabric)
    elif kind=='radar':
        box(0,0,.24,L,W,.48,shade,.14)
        cabin(0,L*.83,W*.87,.48,2.4,False)
        aerial(2.9)
    elif kind in ('launcher','gun'):
        for s in sides:
            for j in sides:
                y=s*W*.41
                rod((0,0,H*.204),(j*L*.245,y,.104),min(W*.068,.165),paint)
                disc(j*L*.245,y,.074,min(.193,W*.12),.148,iron)
        disc(0,0,H*.202,W*.227,H*.245,shade)
        if kind=='launcher':
            cargo(0,H*.3,L*.925)
        else:
            use('Upper',(0,0,H*.3),'Z')
            box(0,0,H*.49,L*.21,W*.47,H*.44,paint,.09,.67)
            for i in range(m['barrels']):
                y=i*.27
                rod((-L*.23,y,H*.57),(L*.64,y,H*.823),W*.043,iron,20)
            use()
    else:
        chassis()
        if truck:
            lorry()
            b=3.22
        elif key.endswith('_radar') and not tracked or key=='diesel_generator':
            b=min(2.62,H-.09)
            cabin(0,L*.9,W*.908,1.02,b-1.02,False)
        else:
            b=armour()
        if radar:
            aerial(b)
        details()


def ferrule(x,y,z,r,tube,col,n=28):
    # Circular beads, gaskets and pressed edges in the wheel plane.
    rings=[]
    for i in range(n):
        a=tau*i/n
        rings.append([(x+(r+tube*cos(b))*cos(a),y+tube*sin(b),z+(r+tube*cos(b))*sin(a))
                      for b in [j*tau/6 for j in range(6)]])
    pts=[p for row in rings for p in row]
    solid(pts,[(i*6+j,i*6+(j+1)%6,(i*6+6+(j+1)%6)%len(pts),(i*6+6+j)%len(pts))
               for i in range(n) for j in range(6)],col)

def roll(x,y,z,l,r):
    # Slightly irregular tied canvas bundle with inset ends.
    rings=[]
    for j in range(25):
        f=j/24
        rr=r*(.96+.043*sin(j*2)-(.14 if j in (5,19) else 0)-(.09 if j in (0,24) else 0))
        rings.append([(x+l*(f-.5),y+rr*cos(a),z+rr*sin(a)*(.89+.06*cos(5*a+j*.6)))
                      for a in (i*tau/20 for i in range(20))])
    loft(rings,fabric)
    for sign in sides:
        a=x+sign*l*.292
        rod((a-.027,y,z),(a+.027,y,z),r*.97,shade,24)
        box(a,y,z+.965*r,.073,.074,.02,edge,.009)

def panel(x,y,z,s,l,h):
    # Stamped lip, recessed gasket and raised hinge barrels.
    box(x,y,z,l,.026,h,iron,.011)
    box(x,y+s*.018,z,l-.032,.028,h-.032,paint,.012)
    for t in sides:
        a=x+t*l*.329
        box(a,y+s*.038,z-h*.315,.074,.025,h*.239,shade,.011)
        rod((a-.05,y+s*.056,z-h*.397),(a+.05,y+s*.056,z-h*.397),.016,iron,10)
        for u in sides:
            v=z+u*(h*.5-.042)
            rod((x+t*(l*.5-.044),y+s*.03,v),(x+t*(l*.5-.044),y+s*.043,v),.011,edge,6)
    for t in sides:
        rod((x+t*.073,y,z+.04),(x+t*.073,y+s*.077,z+.04),.012,iron,8)
    rod((x-.08,y+s*.077,z+.04),(x+.08,y+s*.077,z+.04),.012,edge,8)

def cover(x,b,l,w,h):
    # A draped hoop cover. Profiles narrow towards the crown.
    rings=[]
    for i in range(65):
        t=i/64
        sag=sin(t*4*pi)**2
        a=x+l*(t-.5)
        row=[]
        for j in range(35):
            theta=pi*j/34
            y=-cos(theta)*w*.5*(1-.049*sag+.006*sin(9*theta+i*.68))
            z=b+h*(sin(theta)**.49)-sag*.067+.009*sin(22*theta+1.3*i)
            row.append((a,y,z))
        rings.append(row[::-1])
    loft(rings,fabric)
    for i in range(0,65,16):
        row=rings[i]
        for p,q in zip(row,row[1:]):
            rod(p,q,.015,shade,6)
        for s in sides:
            rod((row[0][0],s*w*.5,b),(row[0][0],s*w*.531,b-.284),.011,sand,6)

def finish():
    use()
    if lod or key in BESPOKE or key in carrier_bodies.FINISH:
        return
    if kind=='mast':
        for i in range(42):
            rod((.366,-.36,i*.33+.28),(.366,.36,i*.33+.28),.021,shade,8)
        for i in range(5):
            disc(0,0,.4+i*.051,.389,.036,iron)
        return
    if key=='cp_tent':
        for s in sides:
            for i in range(6):
                x=(i-2.5)*1.92
                rod((x,s*W*.5,.02),(x,s*W*.49,2.16),.027,shade)
                rod((x,s*W*.49,2.16),(x*.214,s*W*.106,H),.025,shade)
            roll(-4,s*2.96,.175,1.41,.196)
        return
    if kind in ('launcher','gun'):
        for i in range(16):
            a=tau*i/16
            disc(W*.19*cos(a),W*.19*sin(a),H*.326,.013*W,.016*W,edge,6)
        for s in sides:
            for j in sides:
                disc(j*L*.245,s*W*.41,.166,min(.112,W*.074),.054,shade,12)
        return
    if kind=='radar':
        for s in sides:
            for i in range(3):
                panel(L*.26*(i-1),s*W*.446,1.41,s,L*.226,.76)
            for j in range(8):
                rod((-L*.426,s*.61, .32+j*.31),(-L*.426,s*1.13,.32+j*.31),.023,edge)
            for t in (.61,1.13):
                rod((-L*.426,s*t,.16),(-L*.426,s*t,2.91),.031,shade)
        return
    for s in sides:
        if truck:
            b=min(1.19,H*.48)
            # Rain rails, windscreen seals, indicator lenses and recessed doors.
            x=L*.18
            h=min(1.58,H-b-.06)
            y=s*W*.45
            for j in sides:
                box(x+j*.093*L,y+s*.004,b+h*.48,.022,.018,h*.93,iron)
                box(x+j*.077*L,y+s*.025,b+h*.7,.043,.024,h*.39,iron)
                box(x,y+s*.025,b+h*(.7+j*.18),L*.155,.027,.033,iron)
                box(.281*L+.03,s*W*.213,b+h*(.7+j*.19),.019,W*.41,.03,rubber)
                box(.281*L+.03,s*W*(.212+j*.196),b+.7*h,.019,.031,.38*h,rubber)
            for dz in (.19,.43):
                disc(x+.092*L,y+s*.024,b+h*dz,.022,.107,edge,9)
            box(x,y+s*.032,b+h*.941,.197*L,.052,.038,shade,.014)
            box(.482*L,s*.378*W,b+.33,.093,.139,.069,rgb('c6843b'),.031)
            if m.get('body')=='box' and key not in ('mlrs','bm21'):
                for i in range(3):
                    panel(L*(-.373+.166*i),s*(W*.465+.043),b+.592,s,L*.141,.509)
        elif key.endswith('_radar') and not tracked or key=='diesel_generator':
            for i in range(3):
                panel(L*.28*(i-1),s*(W*.454+.042),1.47,s,L*.24,.45)
        else:
            for i in range(4):
                a=L*(i-1.6)*.193
                for t in sides:
                    u=a+L*.065*t
                    box(u,s*W*.486,1.265,.072,.034,.159,shade,.012)
                    rod((u-.039,s*W*.494,1.277),(u+.039,s*W*.494,1.277),.017,edge,8)
                    disc(u,s*W*.458,1.402,.017,.024,iron,6)
            if tracked:
                for i in range(5):
                    x=L*(i-2)*.169
                    for j in sides:
                        disc(x+j*.098,s*W*.473,1.105,.018,.041,iron,6)
                # Segmented mud flaps, short stays and tread wear.
                box(-.466*L,s*W*.403,.734,.061,W*.185,.584,rubber,.024,rot=-.147)
                for j in range(5):
                    box(-.498*L+.032*L,s*W*.403+W*(j-2)*.032,.721,.086,.023,.447,tread,rot=-.147)
            if seed%3!=1 or tank:
                roll(-.289*L,s*W*.409,1.553,L*(.162+.037*(seed%3)),.173)
    if truck and key not in ('uaz469','technical'):
        for s in sides:
            box(-.047*L,s*.377*W,.837,.166*L,.192*W,.462,shade,.056)
            panel(-.047*L,s*.474*W,.838,s,.146*L,.398)

def material():
    mat=bpy.data.materials.new('Weathered field enamel')
    mat.use_nodes=True
    nodes=mat.node_tree.nodes
    link=mat.node_tree.links.new
    shader=nodes.get('Principled BSDF')
    vertex=nodes.new('ShaderNodeVertexColor')
    vertex.layer_name='Paint'
    vertex.location=(-730,300)
    def texture(name,y):
        tex=nodes.new('ShaderNodeTexImage')
        tex.location=(-760,y)
        tex.image=bpy.data.images.load(str(ROOT/'build/placement/finish'/('T_Fleet'+name+'.png')))
        tex.image.colorspace_settings.name='sRGB' if name=='Coat' else 'Non-Color'
        tex.image.pack()
        return tex
    coat=texture('Coat',120)
    masks=texture('Masks',-210)
    normal=texture('Grain',-534)
    mult=nodes.new('ShaderNodeMixRGB')
    mult.blend_type='MULTIPLY'
    mult.inputs[0].default_value=1
    mult.location=(-352,262)
    link(vertex.outputs[0],mult.inputs[1])
    link(coat.outputs[0],mult.inputs[2])
    link(mult.outputs[0],shader.inputs['Base Color'])
    split=nodes.new('ShaderNodeSeparateColor')
    split.location=(-354,-183)
    link(masks.outputs[0],split.inputs[0])
    link(split.outputs[1],shader.inputs['Roughness'])
    link(split.outputs[2],shader.inputs['Metallic'])
    bump=nodes.new('ShaderNodeNormalMap')
    bump.location=(-343,-520)
    bump.inputs['Strength'].default_value=.87
    link(normal.outputs[0],bump.inputs['Color'])
    link(bump.outputs[0],shader.inputs['Normal'])
    return mat

def occluders():
    # Static contact darkening in object space, measured at the neutral pose.
    from mathutils.bvhtree import BVHTree
    vertices=[]
    faces=[]
    for verts,polys,*_ in parts.values():
        offset=len(vertices)
        vertices.extend(verts)
        faces.extend(tuple(offset+i for i in poly) for poly in polys)
    return BVHTree.FromPolygons(vertices,faces)

def ambient(xyz,normals):
    # A deterministic cosine-weighted hemisphere. Keep a small bias for flush panels.
    rays=12
    amount=np.zeros(len(xyz),'f')
    distance=.31
    points=xyz+normals*.0042
    a=np.cross(normals,np.where(abs(normals[:,2:3])>.86,[0.,1.,0.],[0.,0.,1.]))
    a/=np.maximum(1.e-5,np.linalg.norm(a,axis=1,keepdims=True))
    b=np.cross(normals,a)
    cast=tree.ray_cast
    p=points.tolist()
    for i in range(rays):
        r=((i+.5)/rays)**.5
        angle=i*2.399963
        direction=normals*(1-r*r)**.5+a*(r*cos(angle))+b*(r*sin(angle))
        hits=(cast(u,v,distance)[3] for u,v in zip(p,direction.tolist()))
        amount+=np.fromiter((0 if d is None else 1-d/distance for d in hits),'f',len(p))
    return np.clip(1.035-.74*amount/rays,.34,1)[:,None]

def mesh_part(name,part):
    verts,faces,colors,pivot,axis,classes=part
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(verts,[],faces)
    mesh.update()
    if key in BESPOKE or key in carrier_bodies.FINISH:
        mesh.polygons.foreach_set('use_smooth',np.ones(len(mesh.polygons),dtype=bool))
        mesh.set_sharp_from_angle(angle=.65)
    mesh.calc_loop_triangles()
    p=np.asarray(verts,dtype='f')
    c=np.asarray(colors,dtype='f')
    # Road grime near the ground and sun fading above.
    dust=np.clip(.82-p[:,2],0,.8)[:,None]
    c=c*(1-dust*.41)+np.asarray(sand)*dust*.19
    # Low frequency variation follows the whole vehicle through each LOD.
    patina=np.sin(p[:,0]*4+p[:,2]*7+np.sin(p[:,1]*8))*np.cos(p[:,1]*3-p[:,2]*5)
    c*=1+.19*patina[:,None]
    corners=np.empty(len(mesh.loops),dtype='i')
    mesh.loops.foreach_get('vertex_index',corners)
    normals=np.empty((len(mesh.loops),3),'f')
    mesh.corner_normals.foreach_get('vector',normals.ravel())
    tri=np.empty((len(mesh.loop_triangles),3),'i')
    mesh.loop_triangles.foreach_get('loops',tri.ravel())
    # Dominant-axis metric projection preserves resolution on vertical faces.
    xyz=p[corners]
    dominant=np.abs(normals).argmax(axis=1)
    u=np.where(dominant==0,xyz[:,1],xyz[:,0])
    v=np.where(dominant==2,xyz[:,1],xyz[:,2])
    # Offset individual panels by their centroid, preserving continuous faces.
    centres=np.empty((len(mesh.polygons),3),'f')
    mesh.polygons.foreach_get('center',centres.ravel())
    sizes=np.empty(len(mesh.polygons),'i')
    mesh.polygons.foreach_get('loop_total',sizes)
    q=np.repeat(centres,sizes,axis=0)
    phase=q[:,0]*1.78+q[:,1]*4.21+q[:,2]*.13+seed*.18
    scale=1.08+.157*np.sin(phase)+.092*np.cos(phase*3.1)
    uv=np.column_stack((u*scale+.31*np.sin(phase),v*scale+.43*np.cos(phase)))
    if key in BESPOKE or key in carrier_bodies.FINISH:
        uv=np.column_stack((u,v))*1.13
    surface=np.asarray(classes)[corners]
    f=c[corners].copy()
    age=.76+.065*(seed%7)
    dirt=np.clip((1.08-xyz[:,2])*.74*age+.19*patina[corners],0,.72)[:,None]
    f=f*(1-dirt*.58)+dirt*np.array([.089,.067,.045])
    f*=np.clip(.86+.21*normals[:,2:3]+.18*patina[corners,None],.48,1.24)
    if not lod:
        # Tyre shoulders carry dried dirt, but the recesses stay dark.
        f[surface==1]*=.62
        mask=(np.sort(abs(normals),axis=1)[:,1]>.52)&(surface==0)
        if key in BESPOKE or key in carrier_bodies.FINISH:
            mask[:]=False
        surface[mask]=5
        f[mask]=f[mask]*1.16+.016
    if key in ('mlrs','m109','m113','m110','m2','m3','marder','leopard1','leopard2'):
        # Broad muted ochre and charcoal areas under the weathering, with soft edges.
        a,b,h=xyz.T
        field=np.sin(a*2.31+b*3.17+seed)+.76*np.sin(h*5.12+b*1.12+a*.9)+.41*np.cos(h*6-a*5)
        skin=((surface==0)&(h>.85)&(f[:,1]>.045))[:,None]
        f+=skin*np.clip((field[:,None]-.16)*1.7,0,1)*(np.array([.169,.121,.069])-f)*.83
        f*=1-skin*np.clip((-field[:,None]-.59)*1.54,0,1)*.52
    if key in carrier_bodies.FINISH:
        pat,light=carrier_bodies.FINISH[key]
        spill=np.sin(xyz[:,0]*15+xyz[:,1]*9.7+xyz[:,2]*1.95+seed)
        tarnish=np.clip(.33*spill+.54*patina[corners]+.35,0,1)*pat
        f=f*(1-tarnish[:,None])+np.array([.116,.071,.031])*tarnish[:,None]
        f*=1+light*np.clip(normals[:,2:3],0,1)
    if key in pavilion.STUDIES:
        # Flatter reflections on dirty glass, rain traces under the eaves,
        # and dry highlights on small chamfers. Retain the palette across LODs.
        x,y,z=xyz.T
        streak=.45*np.sin(x*27+y*31+seed)+.42*np.sin(46*y-51*x+z*.12)
        run=np.clip(streak+.18*patina[corners]-.21,0,1)*(1-abs(normals[:,2]))
        rim=np.sort(np.abs(normals),axis=1)[:,1]
        top=np.clip(normals[:,2],0,1)
        pigment=np.logical_or(surface==0,surface==3)
        f*=1-(pigment*run*.31)[:,None]
        f+=(pigment*(.012*top+.021*np.clip((rim-.28)*2.7,0,1)))[:,None]*[1,.915,.731]
        f[surface==2]*=[.88,.83,.72]
    if key=='osa_9a33':
        # Vertex-tinted sky reflection survives the static mesh and glTF exports.
        mask=(surface==2)&(xyz[:,2]>1.63)&(xyz[:,0]>3.02)&(xyz[:,0]<4.104)
        sky=np.clip((xyz[mask,2:3]-1.655)/.419,0,1)
        f[mask]=np.array([.007,.015,.021])+sky**1.48*np.array([.021,.035,.041])
    f=np.clip(f*1.39,0,1)
    if tree:
        f*=ambient(xyz,normals)
    values=np.column_stack((xyz,normals,f,uv,xyz[:,2]+32*surface)).astype('<f4')
    if not lod:
        attr=mesh.color_attributes.new(name='Paint',type='FLOAT_COLOR',domain='CORNER')
        attr.data.foreach_set('color',np.column_stack((f,np.ones(len(f)))).astype('f').ravel())
        coords=mesh.uv_layers.new(name='FieldUV')
        coords.data.foreach_set('uv',uv.astype('f').ravel())
        mesh.materials.append(mat)
        clear=surface==2
        if clear.any():
            if not bpy.data.materials.get('Reflective glass'):
                pane=bpy.data.materials.new('Reflective glass')
                pane.use_nodes=True
                bs=pane.node_tree.nodes.get('Principled BSDF')
                vc=pane.node_tree.nodes.new('ShaderNodeVertexColor')
                vc.layer_name='Paint'
                pane.node_tree.links.new(vc.outputs[0],bs.inputs['Base Color'])
                bs.inputs['Metallic'].default_value=.26 if key in pavilion.STUDIES else .41
                bs.inputs['Roughness'].default_value=.346 if key in ('osa_9a33','dummy_osa','strela1_9p31') else .18
                bs.inputs['Coat Weight'].default_value=.22 if key in ('osa_9a33','dummy_osa','strela1_9p31') else .8
                if key in ('osa_9a33','strela1_9p31','strela10'):
                    bs.inputs['Metallic'].default_value=.09
                    bs.inputs['Roughness'].default_value=.416
                    bs.inputs['Coat Weight'].default_value=.045
                    bs.inputs['Specular IOR Level'].default_value=.24
                    if key=='osa_9a33':
                        bs.inputs['Specular IOR Level'].default_value=.1
                        bs.inputs['Metallic'].default_value=.025
                        bs.inputs['Coat Weight'].default_value=.018
            mesh.materials.append(bpy.data.materials['Reflective glass'])
            first=np.empty(len(mesh.polygons),'i')
            mesh.polygons.foreach_get('loop_start',first)
            mesh.polygons.foreach_set('material_index',clear[first].astype('i'))
        ob=bpy.data.objects.new(name,mesh)
        scene.collection.objects.link(ob)
        mesh.transform(Matrix.Translation(-Vector(pivot)))
        ob.parent=root
        ob.location=pivot
        if axis=='Lift':
            import pu12m_trace as T
            j=int(name[-2:])
            for step,amount in [(1,0),(11,0),(56,1),(66,1),(111,0),(121,0)]:
                ob.location.z=T.mast_section_tops(amount)[j]
                ob.keyframe_insert(data_path='location',frame=step)
        elif axis:
            idx='XYZ'.index(axis)
            for frame,angle in ((1,0),(121,tau)) if name.startswith('Wheel') or name=='Crown' else ((1,0),(31,.29),(91,-.29),(121,0)):
                ob.rotation_euler[idx]=angle
                ob.keyframe_insert(data_path='rotation_euler',index=idx,frame=frame)
            for layer in ob.animation_data.action.layers:
                for strip in layer.strips:
                    for bag in strip.channelbags:
                        for curve in bag.fcurves:
                            for k in curve.keyframe_points:
                                k.interpolation='LINEAR' if name.startswith('Wheel') or name=='Crown' else 'BEZIER'
        bevel=ob.modifiers.new('Soft edges','BEVEL')
        bevel.width=.005
        bevel.segments=2
        bevel.limit_method='ANGLE'
        bevel.angle_limit=.63
        bevel.use_clamp_overlap=True

    else:
        bpy.data.meshes.remove(mesh)
    return values,tri

def setup():
    global scene,mat,root
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene=bpy.context.scene
    scene.frame_end=120
    bpy.context.preferences.filepaths.save_version=0
    scene.render.fps=24
    mat=material()
    root=bpy.data.objects.new(key,None)
    scene.collection.objects.link(root)

def render():
    scene.frame_set(1)
    bpy.context.view_layer.update()
    points=[o.matrix_world@Vector(p) for o in root.children for p in o.bound_box]
    cam=bpy.data.cameras.new('Review')
    ob=bpy.data.objects.new('Review',cam)
    scene.collection.objects.link(ob)
    scene.camera=ob
    # Broad cool key for reflections on cab glass and enamel.
    bpy.ops.object.light_add(type='AREA',location=(-1,-4,6))
    soft=bpy.context.object
    soft.data.energy=330
    soft.data.shape='RECTANGLE'
    soft.data.size=5
    soft.data.size_y=2
    soft.rotation_euler=(-soft.location).to_track_quat('-Z','Y').to_euler()
    cam.type='ORTHO'
    ob.location=(27,-33,16)
    ob.rotation_euler=(-ob.location).to_track_quat('-Z','Y').to_euler()
    inv=ob.rotation_euler.to_matrix().transposed()
    arr=np.array([tuple(inv@p) for p in points])
    lo,hi=arr.min(0),arr.max(0)
    ob.location+=inv.transposed()@Vector(((lo[0]+hi[0])/2,(lo[1]+hi[1])/2,0))
    cam.ortho_scale=max(hi[0]-lo[0],(hi[1]-lo[1])*1.5)*1.12
    world=bpy.data.worlds.new('Day')
    scene.world=world
    world.color=(.76,.85,1.0)
    bpy.ops.object.light_add(type='SUN',location=(2,-5,9))
    sun=bpy.context.object
    sun.rotation_euler=(.62,.45,-.38)
    sun.data.energy=3.9
    sun.data.angle=.27
    if key in BESPOKE or key in carrier_bodies.FINISH:
        bpy.ops.object.light_add(type='AREA',location=(5,-2,3))
        fill=bpy.context.object
        fill.data.energy=390
        fill.data.size=4
        fill.rotation_euler=(-fill.location).to_track_quat('-Z','Y').to_euler()
    bpy.ops.mesh.primitive_plane_add(size=200,location=(0,0,-.005))
    ground=bpy.context.object
    ground.name='Studio floor'
    floor=bpy.data.materials.new('Warm grey')
    floor.diffuse_color=(.29,.265,.218,1)
    ground.data.materials.append(floor)
    scene.render.engine='CYCLES'
    scene.cycles.samples=6
    scene.cycles.max_bounces=2
    scene.cycles.use_denoising=True
    scene.render.resolution_x=1200
    scene.render.resolution_y=800
    scene.render.resolution_percentage=100
    scene.render.filepath='//'+key+'.png'
    scene.view_settings.view_transform='AgX'
    scene.view_settings.look='AgX - Medium High Contrast'
    bpy.ops.wm.save_as_mainfile(filepath=str(out/(key+'.blend')),compress=True,relative_remap=False)
    if '--defer' not in sys.argv:
        bpy.ops.render.render(write_still=True)

selected=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
motion='--motion-index' in selected
import fleet_motion,fleet_stage,os
archive=Path(os.environ.get('FLEET_MESH_PATH',runtime))
selected=[s for s in selected if s not in ('--defer','--motion-index')]
summary=out/'motion-index.json'
manifest=json.loads(summary.read_text(encoding='utf8')) if selected and summary.exists() else {}
for m in catalogue['models']:
    kind,key=m['archetype'],m['id']
    if (kind not in ('tracked','truck','wheeled','radar','launcher','gun','motorcycle','mast') and key!='cp_tent') or key in ('locomotive','rail_wagon'):
        continue
    if selected and key not in selected:
        continue
    seed=sum((i+7)*ord(c) for i,c in enumerate(key))
    if not motion:setup()
    ranges=[]
    M,W,H=m.get('length_m',4),m.get('width_m',4),m['height_m']
    tank=key in 't55 t55_rebels t72 t64 m1 m60a3 leopard1 leopard2 sk105 m109 m110 2s1 2s3'.split()
    tracked=kind=='tracked'
    truck=kind=='truck' or key in ('uaz469','technical','mlrs','at_t_tractor')
    radar=m.get('radar')
    L=M*(.704 if tank else 1)
    paint=rgb(catalogue['colours'][m['colour']])
    if key in pavilion.STUDIES:
        import types
        paint=pavilion.tones(types.SimpleNamespace(**globals()))
        glass=rgb('172c31')
    else:
        glass=rgb('263c47')
    shade=tint(paint,.68)
    files={'':bytearray(struct.pack('<4sII',b'PNM2',0,3))}
    if m.get('antenna_rpm'):
        files['_turn']=files[''].copy()
    for lod in range(3):
        parts={}
        rng=random.Random(key)
        fleet_stage.reset(lod)
        model()
        if key in pavilion.STUDIES:
            pavilion.pose(types.SimpleNamespace(**globals()))
        finish()
        fleet_stage.capture(parts)
        ranges.append(fleet_motion.index(parts,'_turn' in files))
        if motion:continue
        tree=occluders() if lod==0 else None
        buffers={k:[] for k in files}
        for name,part in parts.items():
            suffix='_turn' if name=='Crown' and '_turn' in files else ''
            piece=mesh_part(name,part)
            if not name.startswith('Lift_'):buffers[suffix].append(piece)
        for suffix,items in buffers.items():
            v=np.concatenate([a for a,b in items])
            start=0
            for a,b in items:
                b+=start
                start+=len(a)
            f=np.concatenate([b for a,b in items])
            assert len(f) and np.isfinite(v).all() and f.max()<len(v) and f.min()>=0
            # Blender's +Y is left when facing forward, Unreal's +Y is right.
            # Reflect both vertex data and winding so the two sides read correctly.
            v[:,[1,4]]*=-1
            f[:,[1,2]]=f[:,[2,1]]
            files[suffix]+=struct.pack('<II',len(v),len(f))+v.tobytes()+f.tobytes()
    if motion:
        manifest[key]=fleet_motion.write(archive,runtime,key,ranges)
        fleet_stage.write(runtime,key,ranges)
        continue
    for suffix,content in files.items():
        (runtime/('fleet_'+key+suffix+'.mesh')).write_bytes(content)
    manifest[key]=fleet_motion.write(runtime,runtime,key,ranges)
    fleet_stage.write(runtime,key,ranges)
    print('BUILT',key,flush=True)
    render()

summary.write_text(json.dumps(manifest,indent=1),encoding='utf8')
