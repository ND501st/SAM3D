"""Ten-metre longitudinal repeats sized to the Pannonia map's UV0."""
from core import *
import sys

RIBBONS={
 'main':('Main road',9,'asphalt','Two traffic lanes with faded centre dashes, continuous edge lines and rolled shoulders.'),
 'secondary':('Secondary road',6.5,'chipseal','Worn aggregate with rectangular repairs, cracked edges and a broken centre stripe.'),
 'lane':('Village lane',4,'chipseal','Unmarked tar and chip with patched seams, broken margins and fine grit.'),
 'slabs':('Industrial slab road',6,'concrete','Two rows of 3 × 5 m concrete panels, bituminous joints and tyre deposits.'),
 'square':('Market street',5,'setts','Granite with a crosswise drainage course and kerb stones.'),
 'screenings':('Gravel approach',4,'gravel','Packed limestone between loose shoulders.'),
 'tramline':('Farm double track',4,'earth','A pair of wheel paths 1.6 m apart with an uneven grassy crown.'),
 'rain':('Rutted wet lane',4,'loam','Pressed chevron treads, water in depressions and wet rims.'),
 'woodpath':('Woodland trail',1.6,'earth','A footworn path through a bank of fallen leaves.'),
 'towpath':('Meadow footpath',1.2,'earth','A narrow grass-edged path with worn patches of pale clay.'),
 'walk':('Town pavement',2,'flags','Concrete flags with a granite kerb and a jointed border.'),
 'ditch':('Verge and ditch',2,'grass','Loose shoulder gravel, a shallow drainage swale and a grassy bank.'),
 'cycle_lane':('Street cycle lane',9,'asphalt','Marked town street with a yellow cycle lane on the kerb side and a broken white centre.'),
 'shared_path':('Divided foot and cycle path',3.5,'chipseal','Two parts of a paved path divided by a continuous white line.'),
}

def marking(f,k,g,wear=.92):
    grain=g.noise(round(g.w*.22))*.46+g.dust*.39
    loss=ramp(.43,1.43,g.cloud(21,5)*.64+grain*.96)
    paint=k*(1-wear*loss)
    f.layer(paint,tone([223,217,193])+rgb([1,1,.98],grain*19),f.z+.951,.68+grain*.049,0)
    return paint

def repairs(f,g,key,fray):
    k=np.zeros(g.shape,dtype=F)
    for x,y,w,h in [(-2.53,-.619,1.481,.739),(-1.61,-.532,.563,.413),(2.35,.987,1.882,.55)]:
        a=x if key=='secondary' else -x
        b=y*1.53 if key=='secondary' else -y
        k=np.maximum(k,ramp(.019,-.012,np.maximum(abs(g.x-a+.03*(g.y-b))-w/2,abs(g.y-b)-h/2)+.012*fray))
    seal=ramp(.013,.531,blur(k,5))*(1-k)
    f.layer(seal,[41,39,37],f.z+1.7,.39)
    patch=sample(g,'asphalt',shift=(.36,.157))
    f.blend(patch,k)
    f.z+=k*2.7

def build(key):
    title,width,base,desc=RIBBONS[key]
    height=2048 if width>5 else 512 if width<=2 else 1024
    g=Grid(key,2048,height,10,width)
    f=sample(g,base)
    macro=g.cloud(4,6,.715)
    scratch=g.noise(45)*.718+g.noise(153)*.517+g.dust*.38
    long=g.noise(13,round(width*37))*.57+g.noise(39,round(width*87))*.33
    f.c+=rgb([1,.942,.873],macro*7.6+long*5+scratch*5)
    f.z+=macro*1.76+long*.42+scratch*.23
    y=g.y
    side=abs(y)
    edge=width/2-side
    irregular=macro*.036+scratch*.013+g.noise(17)*.016
    marked=np.zeros(g.shape,dtype=F)
    wet=np.zeros_like(marked)
    cover=np.ones_like(marked)
    if key=='cycle_lane':
        # A single cycle lane on the bottom edge. Its road-facing boundary is yellow.
        dist=width/2-y
        f.c+=rgb([23,21,18],ramp(1.67,1.41,dist)*(.68+.18*scratch))
        wheel=abs(abs(y+.74)-1.84)
        f.c-=rgb([1,.97,.94],np.exp(-((wheel-.801)/.312)**2)*(11+long*4))
        f.blend(sample(g,'concrete'),ramp(.218,.185,edge))
        cover=ramp(.198,.229,edge)+np.zeros_like(marked)
        f.z+=22*(1-cover)
        joint=ramp(.014,.003,abs(((g.x+.116) % 1)-.5))*(1-cover)
        f.z-=joint*7
        f.c*=1-.63*joint[...,None]
        line=ramp(.071,.052,abs(y+.74)+scratch*.003)*ramp(1.604,1.575,abs(g.x))
        marked=marking(f,line,g)
        cycle=ramp(.075,.054,abs(dist-1.69)+scratch*.003)
        yellow=cycle*(1-.84*ramp(.51,1.56,macro*.7+scratch*.894))
        f.layer(yellow,tone([228,174,42])+rgb([1,.94,.81],scratch*11),f.z+.92,.66)
        marked=np.maximum(marked,yellow)
    elif key=='shared_path':
        # White segregation line on a path used by both walkers and cyclists.
        joint=ramp(.029,.004,abs(y-.144)+.004*scratch)
        f.blend(sample(g,'flags'),ramp(.156,.131,y))
        f.z-=joint*4
        f.c*=1-.27*joint[...,None]
        cover=ramp(.073,.197,edge+.53*irregular)
        f.blend(sample(g,'grass'),1-cover)
        marked=marking(f,ramp(.072,.051,abs(y-.144)+scratch*.003),g,.73)
    elif key in ('main','secondary','lane','slabs','screenings'):
        if key=='screenings':
            # Two compacted bands where the top layer of limestone is displaced.
            target=.811
            wear=np.exp(-((side-target+.039*macro)/.41)**2)
            f.blend(sample(g,'earth'),sat(wear*(.73+.142*scratch)))
            f.z-=wear*13
            f.c-=rgb([21,19,15],wear)
            cover=ramp(.119,.538,edge+irregular*2)
            f.blend(sample(g,'grass'),1-cover)
        else:
            centre=(width*.218 if width>=6 else 0)
            wheels=abs(side-centre) if centre else side
            wear=np.exp(-((wheels-.81+macro*.024)/.284)**2)
            f.z-=wear*(3.42 if key!='slabs' else .38)
            f.c-=rgb([1,.92,.84],wear*(10+long*4.5+macro*3.8))
            f.r-=wear*.108
            if key in ('secondary','lane'):repairs(f,g,key,scratch)
            if key=='slabs':
                s=(g.u+.087)*2
                seam=np.minimum(abs((s+.5)%1-.5)*5,side)+scratch*.002
                bitumen=ramp(.014,.006,seam)
                joint=ramp(.033,.009,seam)
                f.c+=rgb([1,1,.96],g.hash(np.floor(s),y>0,2,2)*8)
                f.z-=joint*6
                f.c*=1-joint[...,None]*.25
                f.layer(bitumen,tone([50,47,42])+rgb([1,1,1],scratch*9),-4.7+scratch*.56,.491)
            else:
                fr=crackmap(g,12 if key=='main' else 22,.49)
                f.layer(sat(fr*1.29),tone([36,34,31])+rgb([1,1,.91],scratch*8),f.z-2.9,.843)
            rough=.052 if key=='main' else .164
            cover=ramp(.066,.097,edge+irregular*(rough*11)-rough)
            f.blend(sample(g,'gravel'),(1-cover)*.83)
            f.z-=(1-cover)*11.42
            f.c+=rgb([34,28,21],ramp(.782,.077,edge+.68*irregular)*cover)
            if key in ('main','secondary'):
                line=ramp(.069,.052,side+scratch*.003)
                dash=ramp(1.637,1.606,abs(g.x)+scratch*.004)
                if key=='main':line=np.maximum(line*dash,ramp(.072,.056,abs(edge-.572)+scratch*.003))
                else:line*=dash
                marked=marking(f,line,g,.72 if key=='main' else 1.)
    elif key in ('tramline','rain','woodpath','towpath'):
        two=key in ('tramline','rain')
        drift=g.noise(6,2)*.051+g.noise(17,2)*.015
        if two:
            distance=abs(abs(y+drift)-.8)
            cover=ramp(.534,.219,distance+.062*macro+.071*scratch)
            rut=np.exp(-(distance/.265)**2)
        else:
            distance=abs(y+drift)
            reach=.583 if key=='woodpath' else .424
            cover=ramp(reach,reach-.186,distance+macro*.068+scratch*.053)
            rut=np.exp(-(distance/(reach*.85))**2)
        f.z-=rut*(49 if two else 16)
        f.z+=np.exp(-((distance-.371)/.082)**2)*7
        f.c+=rgb([1,.89,.63],(rut-.31)*(15 if key!='rain' else -14)+long*8)
        f.r-=rut*.061
        if key=='rain':
            groove=abs(((g.x+distance*.471)/.217+.5)%1-.5)
            rung=ramp(.194,.111,groove+.031*scratch)*ramp(.207,.143,distance)*ramp(.001,.033,distance)
            f.z-=rung*6.2
            f.c-=rgb([25,19,15],rung)
            depth=g.cloud(9,4,.68)+g.noise(5,3)*.74
            f.z+=depth*3.2
            wet=ramp(-50.24,-52.48,f.z+scratch*.32)*ramp(.019,-1.13,depth)*ramp(.249,.137,distance)
            f.layer(wet,tone([65,55,41])+rgb([4,3,2],macro),-49+long*.052,.087+scratch*.015)
            cover=np.maximum(cover,wet)
        shoulder=sample(g,'litter' if key=='woodpath' else 'grass')
        shoulder.z+=macro*3.3+(6 if two else 2)
        f.blend(shoulder,1-cover)
        # Wind-blown fragments cross the margin, thinning out in the wheel ruts.
        dot=ramp(1.87,2.36,scratch+.18*macro)*(1-wet)*cover
        f.layer(dot,tone([182,159,119])+rgb([1,1,.95],macro*20),f.z+dot*4)
    elif key=='ditch':
        hollow=np.exp(-((y-.033+macro*.028)/.342)**2)
        cover=ramp(-.462,-.748,y+irregular*1.33)
        f.blend(sample(g,'gravel'),cover)
        f.z-=hollow*96
        f.c*=1-.33*hollow[...,None]
        wet=ramp(1.31,.12,macro+.43*scratch)*ramp(.831,.979,hollow)
        f.layer(wet,tone([57,54,31])+rgb([9,8,6],long),-94+long*.075,.136)
    elif key in ('square','walk'):
        dist=edge if key=='square' else width/2-y
        gutter=ramp(.43,.405,dist)
        if key=='square':
            f.blend(sample(g,'setts',x=y,y=g.x,shift=(.317,.45)),gutter)
            f.c*=1-gutter[...,None]*.25
            f.z-=gutter*7
        kerb=ramp(.21,.196,dist)
        joints=abs(((g.u*10+.162)%1)-.5)
        gap=ramp(.013,.004,joints+scratch*.001)
        slab=sample(g,'concrete',shift=(.146,.345))
        slab.c+=rgb([11,11,11],g.hash(np.floor(g.u*10+.662),y>0,10,2))
        slab.c*=1-gap[...,None]*.63
        slab.z+=8.4-gap*7.32
        f.blend(slab,kerb)
        cover=(1-kerb)+np.zeros_like(marked)
    f.save('ribbons',title,masks=[cover,marked,wet],notes=desc)

if __name__=='__main__':
    for k in sys.argv[1:] or RIBBONS:build(k)
