"""Modular decal fields. Normalised plans use x right and y down from the centre."""
from core import *
from ribbons import marking
import sys
SHAPES={
 'straight':('Straight','NS'),'bend':('Quarter bend','ES'),
 'dogleg':('Offset S bend','N+S-'),'tee':('T junction','ESW'),
 'cross':('Crossroads','NESW'),'fork':('Y fork','N-N+S'),
 'level_crossing':('Rail crossing','NS'),'turn':('Turning head','S'),
 'bay':('Lay-by','NS'),'hairpin':('Hairpin','S-S+'),
 'merge':('Merging lane','N-S-S+'),'stagger':('Staggered junction','NE+SW-'),
 'path_straight':('Straight trail','NS'),'path_bend':('Trail bend','ES'),
 'path_meander':('Winding path','NS'),'path_fork':('Trail fork','N-N+S'),
 'path_cross':('Path crossing','NESW'),'path_tee':('Path junction','ESW'),
 'path_turn':('Woodland clearing','S'),'path_hairpin':('Switchback','S-S+'),
}
def ports(key):
    tokens=[]
    for ch in SHAPES[key][1]:
        if ch in 'NESW':tokens.append([ch,0])
        else:tokens[-1][1]=.46875 if ch=='+' else -.46875
    return tokens

def soft(a,b,k):
    return np.minimum(a,b)-sat(1-abs(a-b)/k)**2*(.25*k)

def build(key):
    trail=key.startswith('path_')
    kind=key.removeprefix('path_')
    half=4 if trail else 12
    full=2*half
    road=1.26 if trail else 6.5
    g=Grid(key,1024,1024,full,full)
    x,y=np.broadcast_arrays(g.x/half,g.y/half)
    ax,ay=abs(x),abs(y)
    radius=np.hypot(x,y)
    fade=ramp(.038,.202,1-np.maximum(ax,ay))
    w=road/full
    grain=g.dust*.58+g.noise(267)*.51
    broad=g.cloud(6,6,.743)
    chips=g.noise(89)*.59+grain*.48
    edge_noise=(.33*broad+.65*chips)*fade
    def dash(t):return ramp(.226,.209,abs(t%1-.5))
    def line(d):return ramp(.088,.044,abs(d)*half)
    def centre(d,t):return line(d)*dash(t)
    def segment(x,y,x1,y1,x2,y2):
        a,b=x2-x1,y2-y1
        t=sat(((x-x1)*a+(y-y1)*b)/(a*a+b*b))
        return np.hypot(x-x1-a*t,y-y1-b*t)
    def curve(center,deriv):return abs(x-center)/np.sqrt(1+deriv*deriv)
    def path(a,b):
        t=sat((y-a)/(b-a))
        return smooth(t),6*t*(1-t)/(b-a)
    extra=0
    mid=0
    if kind in ('straight','bay'):
        d=ax
        mid=centre(x,2*y)
        if kind=='bay':
            d=np.minimum(d,ax-.231*ramp(.78,.36,ay)*(x>0))
            extra=line(x-w+.024)*dash(y*5)*ramp(.683,.614,ay)
    elif kind=='bend':
        d=abs(np.hypot(x-1,y-1)-1)
        mid=centre(d,np.arctan2(1-y,1-x)*6/pi)
    elif kind=='dogleg':
        t,dt=path(.808,-.808)
        d=curve(.9375*t-.46875,.9375*dt)
        mid=centre(d,4*g.v)
    elif kind=='meander':
        midx=.267*np.sin(1.54*pi*y)*ramp(.89,.305,ay)
        d=curve(midx,np.gradient(midx,axis=0)*512)
    elif kind in ('tee','cross'):
        stem=segment(x,y,0,0,0,1) if kind=='tee' else ax
        d=soft(ay,stem,.34)
        if kind=='tee':d=np.where(y<0,ay,d)
        mid=np.maximum(centre(ay,x*2)*ramp(.355,.395,ax),centre(stem,y*2)*ramp(.355,.395,ay))
        extra=ramp(.013,.006,abs(ay-.316))*(ax<w-.053)*(x*y>0)
        if kind=='tee':extra*=y>0
    elif kind=='stagger':
        e=segment(x,y,0,.46875,1,.46875)
        west=segment(x,y,0,-.46875,-1,-.46875)
        d=soft(ax,np.where(x>0,e,west),.246)
        mid=np.maximum(centre(x,y*2),centre(np.minimum(e,west),x*2)*ramp(.33,.391,ax))
    elif kind in ('fork','merge'):
        t,dt=path(.549,-.746) if kind=='fork' else path(-.611,.752)
        shift=.46875*t if kind=='fork' else .9375*t-.46875
        a=curve(shift,dt*(.46875 if kind=='fork' else .9375))
        b=curve(-shift,dt*.46875) if kind=='fork' else abs(x+.46875)
        d=soft(a,b,.091*ramp(.001,.22,t)+.00001)
        mid=centre(np.minimum(a,b),y*2)*ramp(.394,.472,ay)
    elif kind=='hairpin':
        d=np.where(y>0,abs(ax-.46875),abs(radius-.46875))
        mid=line(d)*ramp(.938,.897,y)
    elif kind=='turn':
        d=soft(np.hypot(x,y+.246)-(.383 if trail else .265),segment(x,y,0,-.21,0,1),.311)
        mid=centre(x,y*2)*ramp(.433,.54,y)
    elif kind=='level_crossing':
        d=ax
        mid=line(x)*ramp(.24,.277,ay)*ramp(.941,.884,ay)
    else:raise KeyError(kind)
    # Straight approach collars share a boundary condition after any quarter turn.
    distance=np.ones_like(d)*4
    for side,offset in ports(key):
        across=x if side in 'NS' else y
        along={'N':-y,'S':y,'W':-x,'E':x}[side]
        distance=np.minimum(distance,abs(across-offset)+np.maximum(.81-along,0)*12)
    outer=ramp(.897,.982,np.maximum(ax,ay))
    d=mix(d,distance,outer)
    rel=(w-d)*half
    delta=rel+edge_noise*(.145 if trail else .049)
    mask=ramp(-.051,.042,delta)
    verge=.201 if trail else .47
    alpha=ramp(-verge,-verge*.24,delta+edge_noise*.069)
    if trail:
        f=sample(g,'earth')
        grass=sample(g,'grass')
        f.c+=rgb([1,.947,.82],broad*12+grain*9)
        f.z+=broad*3.7+grain*.66
        f.blend(grass,1-mask)
        f.z-=sat(1-d/w)*17
        paint=np.zeros_like(d)
        wear=ramp(w,0,d)
        collar=tone([164,129,85])
        border=tone([114,109,57])
    else:
        f=sample(g,'asphalt')
        f.c+=rgb([1,.96,.91],grain*11+broad*5.2)
        f.z+=grain*.59
        wear=np.exp(-((abs(d-.134)-.066)/.032)**2)
        f.c-=rgb([1,.99,.98],wear*(7.3+chips*3))
        f.r-=wear*.115
        f.blend(sample(g,'gravel'),1-mask)
        f.z-=(1-mask)*10
        paint=np.maximum(np.maximum(mid,extra),ramp(.095,.043,abs(rel-.292)))
        if kind=='level_crossing':
            q=abs(g.y)
            deck=ramp(1.95,1.909,q)
            f.blend(sample(g,'setts',shift=(.626,.113)),deck)
            slot=ramp(.097,.068,abs(q-.683))
            guide=ramp(.036,.019,abs(q-.594))
            head=ramp(.044,.024,abs(q-.75))
            f.layer(slot,[32,28,24],-18,.864)
            f.layer(guide,[97,82,65],1.2,.51,.612)
            f.layer(head,tone([167,161,153])+rgb([1,1,1],grain*9),1.46,.316,.854)
            paint*=1-deck
        paint*=mask
        marking(f,paint,g,.768)
        collar=tone([69,70,71])
        border=tone([154,142,119])
    # A short fade to matching edge values avoids a visible join when rotating tiles.
    region=ramp(.953,.994,np.maximum(ax,ay))
    datum=mix(border,collar,mask[...,None])
    datum=mix(datum,tone([223,217,193]),paint)
    f.layer(region,datum,(-17*wear if trail else .951*paint-10*(1-mask)),.81-.126*paint)
    f.z*=alpha
    f.r=mix(.84,f.r,alpha)
    f.save('shapes',SHAPES[key][0],opacity=alpha,masks=(mask,paint,wear*mask),ports=ports(key),
           notes=f'{road:g} m '+('earth path' if trail else 'asphalt road')+' with a feathered verge. Rotate in 90° steps.')
if __name__=='__main__':
    for key in sys.argv[1:] or SHAPES:build(key)
