"""Twelve independently tileable paving, verge and formation materials."""
from core import *
import sys

SURFACES={
 'asphalt':('Dense asphalt',2,2,'Fine stone in dark bitumen with faded binder and scattered pinholes.'),
 'chipseal':('Aged chip seal',2,2,'Pale exposed aggregate and branching fatigue cracks.'),
 'concrete':('Broomed concrete',2,2,'Trowel clouds, fine drag lines and air pockets.'),
 'setts':('Granite setts',2,2,'Split rectangular blocks, staggered courses and recessed sandy joints.'),
 'cobbles':('River cobbles',2,2,'Worn rounded stones and mossy bedding.'),
 'keramit':('Yellow keramit',2,2,'Older urban paving in warm fired clay with polished faces and dark joints.'),
 'flags':('Footway flags',2,2,'Half-metre pavement slabs with sand-filled joints.'),
 'gravel':('Limestone gravel',2,2,'Fine screenings, loose pale stones and darker fragments.'),
 'earth':('Loess and clay',2,2,'Dry earth, silt crust, fine roots and scattered gravel.'),
 'loam':('Damp loam',2,2,'Clumped wet soil with small reflective depressions.'),
 'grass':('October verge',2,2,'Dry blades over olive turf and exposed roots.'),
 'litter':('Woodland floor',2,2,'Broken twigs, leaf veins and autumn litter over damp earth.'),
}

def cells(g,n,m,roundness=.45):
    # Periodic jittered Voronoi. Distance to the second cell drives the grout.
    x,y=g.u*n,g.v*m
    i,j=x.astype('int32'),y.astype('int32')
    a,b=g.r.uniform(.055,.945,(2,m,n)).astype(F)
    colors=g.r.standard_normal((m,n),dtype=F)
    d1=np.full(g.shape,6,dtype=F)
    d2=d1.copy()
    tint=d1*0
    for u in (-1,0,1):
        for v in (-1,0,1):
            idx=((j+v)%m,(i+u)%n)
            dx=(x-i.astype(F)-u)-a[idx]
            dy=(y-j.astype(F)-v)-b[idx]
            d=dx*dx+dy*dy
            front=d<d1
            d2=np.where(front,d1,np.minimum(d,d2))
            d1=np.minimum(d,d1)
            tint=np.where(front,colors[idx],tint)
    r=np.sqrt(d1)
    return (np.sqrt(d2)-r)*.5, r,tint

def leaves(g,count):
    # Original lobed silhouettes drawn across both tile boundaries, including midribs.
    im=Image.new('L',(g.w,g.h))
    veins=Image.new('L',im.size)
    d,v=ImageDraw.Draw(im),ImageDraw.Draw(veins)
    for _ in range(count):
        x=g.r.random()*g.w
        y=g.r.random()*g.h
        a=g.r.uniform(0,2*pi)
        r=g.r.uniform(.008,.033)*g.w
        w=r*g.r.uniform(.31,.71)
        c,s=math.cos(a),math.sin(a)
        def point(u,k):
            return (x+r*u*c-w*k*s,y+r*u*s+w*k*c)
        edge=[(-.92,0),(-.72,.51),(-.57,.45),(-.46,.82),(-.27,.78),(-.1,1.06),(.04,.75),(.36,.89),(.44,.56),(.78,.48),(1,0)]
        pts=edge+[(u,-b) for u,b in edge[-2:0:-1]]
        ink=int(g.r.integers(49,255))
        for dx in ((0,g.w,-g.w) if min(x,g.w-x)<r*1.6 else (0,)):
            for dy in ((0,g.h,-g.h) if min(y,g.h-y)<r*1.6 else (0,)):
                def p(u,k):
                    t=point(u,k)
                    return (t[0]+dx,t[1]+dy)
                d.polygon([p(u,k) for u,k in pts],ink)
                v.polygon([p(u,k) for u,k in pts],0)
                v.line([p(-1.4,0),p(.89,0)],230,1)
                for t in [-.63,-.32,.06,.39]:
                    for k in [-1,1]:v.line([p(t,0),p(t+.31,k*(.59-abs(t)*.34))],123,1)
    return np.asarray(im,dtype=F)/255,np.asarray(veins,dtype=F)/255

def surface(key):
    title,lx,ly,desc=SURFACES[key]
    g=Grid(key,lx=lx,ly=ly)
    cloud=g.cloud(3,7)
    grit=g.noise(314)*.61+g.dust*.57
    fleck=g.noise(57)*.52+g.noise(104)*.38+grit*.26
    grain=grit*10+fleck*6+cloud*7
    if key in ('asphalt','chipseal'):
        old=key=='chipseal'
        d,r,t=cells(g,119 if old else 226,132 if old else 242)
        pitch=ramp(.01,.154,d+grit*.043)
        chip=ramp(.56,.15,r+.063*grit)*pitch
        pits=ramp(1.83,2.69,grit+fleck*.53)
        stain=ramp(.24,1.42,g.cloud(5,5)+.31*fleck+.27*grit)
        worn=(1.3 if old else .82)
        mass=grain*(1.31 if old else .93)+(t*37+14)*chip*worn-42*pits-15*stain
        c=(tone([110,106,98]) if old else tone([69,70,71]))+rgb([1,.99,.97],mass)
        z=worn*(.65*chip+.24*t*chip+.31*grit+.29*fleck-.85*pits)+cloud*.49
        f=Field(g,c,z,.785+grit*.066+.078*fleck-.098*stain)
        if old:
            cracks=crackmap(g,6,.79)
            scar=blur(cracks,3)
            f.z-=cracks*3.74+scar*4
            f.layer(sat(cracks*1.2+scar*.94),tone([31,29,28])+rgb([1,.9,.78],grain*.67),r=.91)
    elif key=='concrete':
        rake=g.noise(22,641)*.56+g.noise(15,265)*.36
        pits=ramp(1.31,2.29,grit+.79*fleck)
        cream=g.cloud(4,6,.73)
        m=grain*.844+cream*10+rake*6-53*pits
        f=Field(g,tone([167,161,149])+rgb([1,.98,.91],m),.19*rake+.28*grit+cloud*.52-1.37*pits,.73+.052*grit+.065*cream)
    elif key in ('setts','cobbles','keramit','flags'):
        grout=tone([95,84,65])+rgb([1,.98,.92],grain*1.2)
        moss=ramp(.39,1.29,cloud+.53*fleck+.36*grit)
        grout=mix(grout,tone([70,77,39])+rgb([1,1,.8],grain),moss*.78)
        if key=='cobbles':
            d,r,t=cells(g,17,21)
            curve=d-.14*r+.027*fleck+.009*grit
            arris=ramp(-.021,.135,curve)
            crown=1-sat(r*1.255)
            mask=ramp(-.021,.027,curve)
            z=17*arris+crown*7+1.94*t-19
            stone=tone([128,121,107])+rgb([1,1,.95],t*21+grain*.95)+rgb([13,2,-12],np.sin(t*4))
        else:
            nx,ny={'keramit':(10,20),'setts':(10,16),'flags':(4,4)}[key]
            uneven={'keramit':.001,'setts':.0036,'flags':.00055}[key]
            x=g.u*nx+.284+(g.cloud(10)+.35*grit)*uneven*nx
            y=g.v*ny+.367+(g.cloud(13)+.35*grit)*uneven*ny
            if key in ('setts','keramit'): x=x+.5*(np.floor(y)%2)
            i,j=np.floor(x),np.floor(y)
            dx,dy=x-i,y-j
            du,dv=np.minimum(dx,1-dx),np.minimum(dy,1-dy)
            t=g.hash(i,j,nx,ny)
            t2=g.hash(i,j,nx,ny)
            b=np.minimum(du*2000/nx,dv*2000/ny)
            gap={'keramit':1.82,'setts':4.1,'flags':2.7}[key]
            b=b-gap-ramp(.99,2.14,fleck+grit*.58)*gap*2
            mask=ramp(-1.3,1.7,b)
            arris=ramp(-1,7.2 if key!='setts' else 13,b)
            depth={'keramit':6,'setts':12,'flags':8}[key]
            z=depth*(arris-1)+1.05*t2+.035*np.minimum(b,31)
            if key=='keramit':
                stone=tone([185,148,76])+rgb([1,.85,.57],grain*.79+t*14)+rgb([2,8,11],t2)
                grout*=.62
            elif key=='flags':
                stone=tone([169,165,153])+rgb([1,1,.96],grain+t*12)+rgb([4,1,-4],t2)
            else:
                stone=tone([125,123,118])+rgb([1,1,.99],grain*1.23+t*19)+rgb([9,3,-7],t2)
        stone*=.79+.21*sat(arris[...,None])
        f=Field(g,mix(grout,stone,mask),mix(-11+grit*1.16,z+.43*grit+.63*fleck,mask),
                mix(.94+.036*grit,(.435 if key=='keramit' else .686)+.063*grit+.051*fleck,mask))
    else:
        wet=key in ('loam','litter')
        hues={'earth':[159,124,84],'gravel':[161,149,129],'loam':[89,64,43],
              'grass':[110,108,55],'litter':[93,73,46]}
        clumps=g.cloud(23,5,.76)
        z=.91*grit+1.13*fleck+2.31*clumps+1.69*cloud
        f=Field(g,tone(hues[key])+rgb([1,.91,.69],grain*1.16+clumps*13+cloud*4),
                z,.86+.072*grit)
        if wet:
            slick=ramp(-.4,-1.54,clumps+.16*grit+cloud*.5)
            f.z+=1.6*cloud
            f.layer(slick,tone([57,43,35])+rgb([1,.9,.83],grain*.48),np.maximum(-3.5,f.z),.224+grit*.056)
        if key=='earth':
            d,r,t=cells(g,12,15)
            fissure=(1-ramp(.002,.019,d+fleck*.021))*ramp(.13,1.16,cloud)
            f.layer(fissure,tone([88,63,44])+rgb([1,1,.82],grain),f.z-4.1)
        for n,k in ([(96,1.2),(46,.54)] if key=='gravel' else [(75,.16)]):
            d,r,t=cells(g,n,int(n*1.16))
            v=(d-.145*r)+.044*fleck+.012*grit
            rim=ramp(-.037,.058,v)
            pebble=rim*sat((t+2.15)*k-.39+.11*cloud)
            if key!='gravel':pebble=rim*ramp(1.32,1.62,t+.38*cloud)
            rock=tone([167,156,136])+rgb([1,.96,.9],grain+np.sin(t*6)*38+13*fleck)
            f.layer(pebble,rock,f.z*.46+3.7+7.1*ramp(-.035,.22,v),.69+.078*grit)
        if key in ('grass','litter','earth'):
            blades=g.strokes(113000 if key=='grass' else 2700,26 if key=='grass' else 47,1.57)
            roots=g.strokes(29400 if key=='grass' else 820,37,2.4)
            if key=='grass':
                tufts=g.noise(31)*.41+cloud
                f.c+=rgb([16,16,7],tufts)
                f.layer(ramp(.03,.4,blades),tone([65,73,30])+rgb([117,106,57],blades)+rgb([19,17,6],tufts),f.z+blades*5.11)
            f.layer(ramp(.09,.7,roots),tone([105,77,41])+rgb([100,94,63],roots)+rgb([1,.84,.57],grain),f.z+roots*3.7)
            if key=='litter':
                leaf,vein=leaves(g,702)
                color=tone([92,50,27])+rgb([115,91,24],leaf)+rgb([5,19,6],np.sin(leaf*24))+rgb([1,.82,.68],grain*1.2+vein*44)
                f.layer(ramp(.02,.19,leaf),color,f.z*.77+leaf*8+vein*1.5,.755+.051*grit)
            if key=='earth':f.layer(blades*.42,tone([207,178,115]),f.z+blades*2)
    f.save('surfaces',title,notes=desc)

if __name__=='__main__':
    for name in sys.argv[1:] or SURFACES:surface(name)
