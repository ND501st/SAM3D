"""Tileable surfaces for close-range scenery. Distances in metres, relief in mm."""
import numpy as np
from PIL import Image, ImageDraw
from pathlib import Path

# UV tile width and height, map size, metallic factor
SURFACES = {
    'oak':(1.15,.56,512,0), 'bark':(.83,.52,384,0), 'endgrain':(.55,.55,384,0),
    'straw':(.65,.65,512,0), 'earth':(.75,.75,384,0), 'rock':(.8,.8,384,0),
    'sacking':(.48,.48,384,0), 'iron':(.74,.74,384,.72), 'paint':(.85,.85,384,.22),
    'china':(.45,.45,192,.05), 'rubber':(.45,.45,192,0), 'stone':(1.25,1.25,384,0)
}


def bake(key):
    sx,sy,n,metal=SURFACES[key]
    rng=np.random.default_rng(700+list(SURFACES).index(key))
    y,x=np.indices((n,n),dtype=np.float32)/n
    def noise(w,h=0):
        h=h or w
        a=rng.standard_normal((h,w),dtype='f')
        u,v=x*w,y*h
        i,j=u.astype(int),v.astype(int)
        u-=i
        v-=j
        u*=u*(3-2*u)
        v*=v*(3-2*v)
        return ((a[j,i]*(1-u)+a[j,(i+1)%w]*u)*(1-v)
              +(a[(j+1)%h,i]*(1-u)+a[(j+1)%h,(i+1)%w]*u)*v)
    def cut(f): return np.clip(f,0,1)
    cloud=noise(5)*.53+noise(13)*.31+noise(33)*.18
    fine=noise(n//3)*.63+rng.standard_normal(x.shape)*.41
    rough=.76+.06*fine
    lum=.91+.054*cloud+.043*fine
    h=.23*cloud+.09*fine
    tint=(1,1,1)
    metallic=np.ones_like(x)
    if key in ('oak','bark'):
        t=y*26+noise(4,9)*.21+.13*noise(8,17)+noise(15,55)*.045
        grain=noise(6,126)*.64+noise(11,240)*.33+noise(32,315)*.16
        line=np.cos(t*np.pi*2)
        scar=cut((grain+.42*cloud-.66)*3.8)
        if key=='oak':
            lum+=.104*grain+.035*line-.23*scar
            h+=.13*grain+.14*line-.25*scar
        else:
            fissure=cut((line+grain*.4+.18*cloud-.34)*2)
            lum+=.155*grain-.33*fissure+.075*cloud
            h+=1.5*grain-2.1*fissure+cloud*1.7
    elif key=='endgrain':
        d=np.hypot(x-.5,y-.5)
        rings=np.sin(2*np.pi*(d*28+cloud*.28+.02*fine))
        cracks=cut((np.cos(13*np.arctan2(y-.5,x-.5)+cloud*.55)-.956)*28)*cut(6*d-1.65)
        lum+=.088*rings-.53*cracks
        h+=rings*.24-cracks*.87
    elif key=='sacking':
        a,b=np.sin(np.pi*104*x+cloud*.82),np.sin(np.pi*104*y+cloud*.81)
        weave=a*b+np.abs(a)-np.abs(b)
        h+=weave*.27
        lum+=.088*weave
    elif key in ('earth','rock','stone'):
        flake=noise(51)*.52+noise(24)*.37+fine*.41
        pits=cut((fine+flake*.4-1.1)*2.2)
        strength={'earth':1,'rock':.81,'stone':.34}[key]
        lum+=strength*(.14*flake-.42*pits+.14*cloud)
        h+=strength*(1.35*flake-1.5*pits+1.35*cloud)
        rough+=.13 if key=='earth' else -.065
    elif key=='straw':
        # Draw wrapping straw fibres across tile boundaries and derive matching relief.
        tile=Image.new('L',(n,n),96)
        pen=ImageDraw.Draw(tile)
        for i in range(14500):
            a,b=rng.uniform(0,n,2)
            dx,dy=rng.normal(0,11),rng.normal(22,25)
            val=int(rng.integers(52,255))
            w=int(rng.integers(1,4))
            for u in (0,n if a+dx<0 else -n):
                for v in (0,n if b+dy<0 else -n):
                    pen.line((a+u,b+v,a+dx+u,b+dy+v),val,w)
        straw=np.asarray(tile)/255.-.58
        h+=straw*2.9
        lum+=straw*.61
        tint=np.stack((1+.08*straw,1+.13*straw,1+.44*straw),axis=-1)
    elif key in ('paint','iron'):
        drips=noise(38,4)*.34+noise(130,8)*.15
        rust=cut((cloud+drips+.23*fine-(.84 if key=='paint' else .48))*3.7)
        metallic=1-.85*rust
        h=h*.21-.15*rust+drips*.09
        lum+=.048*drips-.119*rust
        rough=.41+.066*cloud+.055*fine+.33*rust
        tint=np.stack([1-.08*rust,1-.37*rust,1-.62*rust],axis=2)
    elif key=='china':
        h*=.035
        rough-=.51
        lum=1+.023*cloud+.012*fine
    elif key=='rubber':
        h*=.43
        rough-=.11
    def slope(axis,span): return (np.roll(h,-1,axis)-np.roll(h,1,axis))*n/(2000*span)
    normal=np.stack([-slope(1,sx),slope(0,sy),np.ones_like(x)],axis=-1)
    normal/=np.linalg.norm(normal,axis=2,keepdims=True)
    return {'Color':lum[:,:,None]*tint,'Normal':normal*.5+.5,
            'MR':np.stack([np.ones_like(x),rough,metallic],axis=-1)}


def build(folder):
    folder.mkdir(exist_ok=True,parents=True)
    for name in SURFACES:
        for kind,map_data in bake(name).items():
            step=2 if kind=='Normal' else 3
            pix=np.clip(np.rint(map_data*(255/step))*step,0,255).astype('uint8')
            Image.fromarray(pix).save(folder/f'{name}_{kind}.png',compress_level=5)


if __name__=='__main__':
    build(Path(__file__).resolve().parents[3]/'art/pannonia-props/textures')
