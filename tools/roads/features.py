"""Weathered road paint, repairs, ironwork and track decals. Metre dimensions include bleed."""
from core import *
from surfaces import leaves
import sys
FEATURES={
 'stripe':('Single line',4,.25),'double':('Solid and broken',4,.5),
 'stop':('Stop bar',3.5,.5),'crossing':('Pedestrian crossing',7,3.5),
 'ahead':('Straight arrow',1.5,3),'left':('Left arrow',2,3),
 'right':('Right arrow',2,3),'split':('Ahead or right',2.5,3),
 'yield_mark':('Yield triangle',2.5,3),'busz':('BUSZ lane legend',3,1.8),
 'hatch':('Painted island',3,5),'parking':('Parking bay',2.6,5),
 'no_stop':('No stopping',4,.25),'no_wait':('No waiting',4,.25),
 'manhole':('Inspection cover',.92,.92),'drain':('Storm grate',.76,.54),
 'kerb':('Gutter and kerb',4,.64),'patch':('Tar repair',2.4,1.5),
 'pothole':('Broken asphalt',1.44,1.13),'cracks':('Branching fractures',3,2),
 'tread':('Tractor tread',3,.65),'skid':('Braking marks',5,2.7),
 'puddle':('Standing water',2.5,1.8),'oil':('Oil stain',1.4,1.2),
 'silt':('Gravel wash',2.8,1.25),'leaf_drift':('Autumn drift',2.5,1.25)
}
def build(key):
    title,w,h=FEATURES[key]
    n=1024 if max(w,h)>1 else 512
    wu,hv=[max(128,2**int(round(math.log2(n*t/max(w,h))))) for t in (w,h)]
    g=Grid(key,wu,hv,w,h)
    x,y=np.broadcast_arrays(g.x,g.y)
    u,v=x/w,y/h
    ax,ay=abs(x),abs(y)
    rad=np.hypot(x,y)
    d=np.hypot(u*2,v*2)
    cloud=g.cloud(6,6)
    fine=g.dust*.63+g.noise(wu//3)*.49
    grain=g.noise(max(wu//14,6))*.53+fine*.61
    fb=cloud*.57+grain*.4+fine*.39
    px=w/wu
    def box(x,y,a,b):return np.maximum(abs(x)-a/2,abs(y)-b/2)
    def inside(dist):return ramp(px,-px,dist)
    def polygon(points):
        im=Image.new('L',(wu*2,hv*2),0)
        ImageDraw.Draw(im).polygon([((.5+a/w)*wu*2,(.5+b/h)*hv*2) for a,b in points],255)
        return np.asarray(im.resize((wu,hv),Image.Resampling.BOX),dtype=F)/255
    def line(points,width):
        im=Image.new('L',(wu*2,hv*2),0)
        ImageDraw.Draw(im).line([((.5+a/w)*wu*2,(.5+b/h)*hv*2) for a,b in points],255,int(width/px*2),joint='curve')
        return np.asarray(im.resize((wu,hv),Image.Resampling.BOX),dtype=F)/255
    desc='Chipped ivory paint, straight alpha.'
    if key in list(FEATURES)[:14]:
        if key in ('stripe','double','stop','no_wait','no_stop'):
            band={'stripe':.12,'double':.119,'stop':.354,'no_wait':.124,'no_stop':.124}[key]
            base=ay if key!='double' else abs(ay-.117)
            a=inside(base-band/2+grain*.0025)
            if key=='no_wait':a*=inside(ax-1.)
            if key=='double':a*=np.where(y>0,1.,inside(ax-1.18))
            if key=='stop': a*=inside(ax-1.615)
        elif key=='crossing':
            a=inside(np.maximum(abs((x+.456)% .912-.456)-.244,ay-1.55)+.005*grain)*inside(ax-3.186)
        elif key in ('ahead','left','right','split'):
            a=np.zeros_like(x)
            if key in ('ahead','split'):
                p=0 if key=='ahead' else -.525
                a=polygon([(p-.115,1.329),(p+.115,1.329),(p+.115,-.439),(p+.556,-.317),
                           (p,-1.391),(p-.556,-.317),(p-.115,-.439)])
            if key in ('left','right'):
                s=-1 if key=='left' else 1
                a=polygon([(s*i,j) for i,j in [(-.557,1.316),(-.31,1.316),(-.31,-.336),(.197,-.336),
                  (.125,.041),(.909,-.496),(.125,-1.031),(.197,-.62),(-.557,-.62)]])
            if key=='split':
                a=np.maximum(a,polygon([(-.533,.806),(.217,.237),(.408,.237),(.335,.599),(1.081,.083),(.335,-.427),(.408,-.047),(.171,-.047),(-.526,.477)]))
        elif key=='yield_mark':
            a=polygon([(-1.124,-1.342),(1.124,-1.342),(0,1.379)])*(1-polygon([(-.863,-1.167),(.863,-1.167),(0,.937)]))
        elif key=='busz':
            chars=[
               [(-.223,.75),(-.223,-.701),(.114,-.701),(.222,-.533),(.222,-.147),(.114,0),(-.216,0),(.114,0),(.222,.137),(.222,.536),(.114,.704),(-.235,.704)],
               [(-.23,-.761),(-.23,.536),(-.112,.711),(.112,.711),(.23,.536),(.23,-.761)],
               [(.226,-.486),(.116,-.713),(-.116,-.713),(-.22,-.546),(-.22,-.144),(.22,.163),(.22,.549),(.114,.708),(-.12,.708),(-.225,.469)],
               [(-.253,-.695),(.238,-.695),(-.238,.695),(.253,.695)]]
            a=np.maximum.reduce([line([(p+(i-1.5)*.702,q) for p,q in glyph],.113) for i,glyph in enumerate(chars)])
        elif key=='parking':
            a=inside(abs(box(x,y,2.349,4.713))-.057)
        elif key=='hatch':
            side=1.345*(y+2.365)/4.73
            a=inside(np.maximum(ax-side,ay-2.365))*np.maximum(inside(side-ax-.136),inside(abs((y+.873*ax)%.693-.345)-.137))
            a=np.maximum(a,inside(box(x,y-2.336,2.722,.092)))
        wear=ramp(.49,1.42,cloud*.65+fine*.731+grain*.48)
        opacity=a*(1-.978*wear)
        tint=[222,169,46] if key in ('no_wait','no_stop') else [229,225,212]
        if key in ('no_wait','no_stop'):desc='Weathered yellow edge restriction.'
        f=Field(g,tone(tint)+rgb([1,.966,.846],grain*13+cloud*9-17*wear),
                opacity*.99+grain*.14,.649+fine*.078)
    elif key in ('manhole','drain'):
        desc='Recessed ironwork with worn high points and an outer mortar bed.'
        a=rad-.419 if key=='manhole' else box(x,y,.68,.46)
        opacity=inside(a+fb*.003)
        metal=inside(a+.052)
        f=Field(g,tone([139,130,113])+rgb([1,.97,.93],grain*17+cloud*13),grain*.71,.86)
        rust=ramp(.41,1.96,cloud+.714*grain)
        c=tone([81,84,82])+rgb([1,1,.98],fine*9+grain*9)+rgb([48,-7,-25],rust)
        f.layer(metal,c,.32*grain+1.3,.555+.215*rust,.815-.47*rust)
        ring=inside(abs(a+.08)-.008)
        if key=='manhole':
            ring=np.maximum(ring,inside(abs(rad-.074)-.005))
            rib=inside(abs((x+y+.041)%.067-.0335)-.006)
            rib=np.maximum(rib,inside(abs((x-y+.041)%.067-.0335)-.006))
            rib*=inside(rad-.31)*inside(.089-rad)
            hole=inside(np.hypot(ax-.269,y)-.018)
        else:
            slot=abs((x+.039)%.078-.039)
            hole=inside(np.maximum(slot-.021,abs(ay-.073)-.056))*inside(ax-.227)
            rib=inside(abs(ay-.126)-.009)*inside(ax-.244)
        f.layer(rib,c+24,3.3+fine*.23,.39,.87)
        f.layer(np.maximum(ring,hole),[29,27,23],-5-ring*2,.844,0)
    elif key=='kerb':
        desc='Jointed concrete kerb and dark gutter channel. Repeat along U.'
        opacity=inside(ay-.294)
        f=sample(g,'concrete')
        joint=inside(abs((x+.394)%1-.5)-.009+grain*.001)
        edge=ramp(.069,.03,y)
        f.z+=75*edge-6*joint-9*np.exp(-((y-.166)/.072)**2)
        f.c*=((.684+edge*.322)*(1-.597*joint))[...,None]
    elif key in ('patch','pothole','cracks'):
        desc='Broken binder, dark margins and rough exposed aggregate.'
        if key=='cracks':
            jag=crackmap(g,9,.94)
            opacity=sat(jag*1.53+blur(jag,2)*.791)*ramp(.49,.329,np.maximum(abs(u),abs(v)))
            f=Field(g,tone([32,29,27])+rgb([1,.98,.95],grain*8),-opacity*3.56,.79)
        elif key=='patch':
            dist=box(x+.076*y,y-.014*x,w*.801,h*.791)+.015*fb
            opacity=ramp(.046,.009,dist)
            f=sample(g,'asphalt')
            f.c*=.814
            f.layer(ramp(-.065,-.018,dist),tone([35,31,30])+rgb([1,1,.97],grain*6),.9+grain*.26,.345)
            f.z+=2.46
        else:
            dist=d+.124*fb+.036*grain
            opacity=ramp(.861,.584,dist)*ramp(.964,.774,d)
            f=sample(g,'gravel')
            bed=ramp(.556,.421,dist)
            f.c*=.544
            f.z+=-37*ramp(.762,.323,dist)
            f.layer(1-bed,tone([48,44,41])+rgb([1,.92,.83],grain*17),-7*bed+grain*3.1,.891)
    elif key in ('tread','skid'):
        desc='Paired rubber deposits.' if key=='skid' else 'Loose soil pressed into a chevron tread.'
        if key=='skid':
            pos=abs(y+.456*(u**2)+.17*u)
            delta=pos-.829
            a=ramp(.141,.091,abs(delta)+.015*fb)*(.27+.48*ramp(.012,.009,abs(delta% .042-.021)))
            opacity=a*ramp(.493,.247,abs(u))*ramp(-1.53,.75,fb+g.noise(24,264)*.49+.83)
            f=Field(g,[34,32,31],.114*fb,.447+grain*.076)
        else:
            tooth=abs((x-.712*ay+.023*(y>0))%.236-.118)
            a=inside(tooth-.038+.006*fb)*ramp(.241,.155,ay+.021*grain)*ramp(.0,.03,ay)
            opacity=sat(a*.762+ramp(.267,.217,ay)*.17)*ramp(.489,.357,abs(u))
            f=Field(g,tone([87,62,41])+rgb([1,.89,.68],grain*13),-7.13*a+grain*.59,.682)
    elif key in ('puddle','oil'):
        oil=key=='oil'
        desc='Thin iridescent film on asphalt.' if oil else 'Shallow puddle with a damp earthen rim.'
        dist=d+cloud*.117+grain*.029+.11*np.sin(7*v+10*u)
        wet=ramp(.674,.621,dist)
        opacity=ramp(.931,.701,dist)*ramp(.983,.768,d)*(.78 if oil else .935)
        z=-5*wet+grain*.118*(1-wet)
        base=tone([52,47,39] if oil else [82,71,57])+rgb([1,.88,.73],grain*12)
        if oil:base+=np.sin(cloud[:,:,None]*7+tone([2,3,5]))*9
        f=Field(g,base,z,.482-.403*wet,wet*.137 if oil else 0)
    else:
        desc='Scattered gravel and screenings.' if key=='silt' else 'Leaf scatter with midribs and small fragments.'
        edge=ramp(.927,.52,d+fb*.116)*ramp(.978,.81,d)
        if key=='silt':
            f=sample(g,'gravel')
            opacity=edge*sat(.379+f.z*.104+grain*.476)
        else:
            leaf,vein=leaves(g,309)
            opacity=sat(leaf*6+vein)*edge
            f=Field(g,tone([93,48,23])+rgb([111,93,24],leaf)+rgb([1,.92,.73],grain*13+29*vein),leaf*6+vein,.72)
    f.z*=opacity
    f.save('features',title,opacity=opacity,notes=desc)
if __name__=='__main__':
    for key in sys.argv[1:] or FEATURES:build(key)
