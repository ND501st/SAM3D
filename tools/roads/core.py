"""Metre-based material generation. X runs right, Y down in the image. Relief in mm."""
from pathlib import Path
import json, math
from functools import lru_cache
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT=Path(__file__).resolve().parents[2]
ART=ROOT/'art/pannonia-roads'
OUT=ROOT/'build/roads'
OUT.mkdir(parents=True,exist_ok=True)
ART.mkdir(parents=True,exist_ok=True)
GROUPS=('surfaces','ribbons','shapes','features')
F=np.float32
pi=np.pi

def sat(t): return np.clip(t,0,1)
def smooth(t):
    t=sat(t)
    return t*t*(3-2*t)
def ramp(a,b,t): return smooth((t-a)/(b-a))
def tone(a): return np.asarray(a,dtype=F)
def rgb(col,amount): return tone(amount)[...,None]*tone(col)
def mix(a,b,t):
    t=tone(t)
    if max(np.ndim(a),np.ndim(b))==3: t=t[...,None]
    return a+(b-a)*t
def quant(v): return np.rint(sat(v)*255).astype('uint8')
def seed(key): return sum((i+17)*ord(c) for i,c in enumerate(key))+1985

def blur(a,r,wrap=True):
    # Separable box with periodic padding. Use fractional bins for broad cavities.
    out=a
    for ax in (0,1):
        p=int(r)
        if wrap:
            cum=np.zeros_like(out)
            for j in range(-p,p+1): cum+=np.roll(out,j,axis=ax)
            out=cum/(p*2+1)
        else:
            out=np.moveaxis(out,ax,0)
            padded=np.pad(out,((p+1,p),(0,0)),mode='edge')
            c=padded.cumsum(axis=0,dtype='float64')
            out=np.moveaxis(tone((c[2*p+1:]-c[:-2*p-1])/(2*p+1)),0,ax)
    return out

class Grid:
    def __init__(self,key,w=1024,h=1024,lx=2,ly=2):
        self.key=key
        self.r=np.random.default_rng(seed(key))
        self.w,self.h,self.lx,self.ly=w,h,lx,ly
        self.u,self.v=(np.arange(w,dtype=F)[None,:]+.5)/w,(np.arange(h,dtype=F)[:,None]+.5)/h
        self.x,self.y=(self.u-.5)*lx,(self.v-.5)*ly
        self.shape=(h,w)
        self.dust=self.r.standard_normal(self.shape,dtype=F)
    def noise(self,n,m=0):
        # Periodic bicubic interpolation at pixel centres.
        m=m or max(2,round(n*self.ly/self.lx))
        a=self.r.standard_normal((m,n),dtype=F)
        t=3
        p=np.pad(a,((t,t),(t,t)),mode='wrap')
        im=Image.fromarray(p)
        return np.asarray(im.resize((self.w,self.h),Image.Resampling.BICUBIC,box=(t,t,n+t,m+t)))
    def hash(self,i,j,n,m):
        table=self.r.standard_normal((m,n),dtype=F)
        return table[np.asarray(j,dtype=int)%m,np.asarray(i,dtype=int)%n]
    def cloud(self,n=3,bands=6,fall=.68):
        return sum(self.noise(n*2**j)*fall**j for j in range(bands))*.73
    def strokes(self,count,length,width,type='straw',ratio=1.):
        size=(self.w,self.h)
        im=Image.new('L',size,0)
        d=ImageDraw.Draw(im)
        for x,y,a,l,b,v in self.r.random((count,6)):
            x,y=x*self.w,y*self.h
            phi=a*2*pi if type=='straw' else (a-.5)*ratio
            dx,dy=math.cos(phi)*length*(l+.16),math.sin(phi)*length*(l+.16)
            pts=[(x,y),(x+dx*.53+dy*.15,y+dy*.53-dx*.15),(x+dx,y+dy)]
            shifts=lambda x,m,p: (0,m) if x<p else (0,-m) if x>m-p else (0,)
            for i in shifts(x,self.w,length*1.5):
                for j in shifts(y,self.h,length*1.5):
                    d.line([(a+i,b+j) for a,b in pts],int(38+216*v),max(1,round(width*(.4+b))))
        return np.asarray(im,dtype=F)/255

class Field:
    def __init__(self,g,c,z,r,m=0):
        self.g=g
        self.c=np.broadcast_to(tone(c),(*g.shape,3)).copy()
        self.z,self.r,self.m=[np.broadcast_to(tone(k),g.shape).copy() for k in (z,r,m)]
    def layer(self,mask,c=None,z=None,r=None,m=None):
        for name,k in zip(('c','z','r','m'),(c,z,r,m)):
            if k is not None: setattr(self,name,mix(getattr(self,name),tone(k),mask))
    def blend(self,other,k):
        self.layer(k,other.c,other.z,other.r,other.m)
    def save(self,group,title,opacity=None,masks=None,notes='',ports=()):
        g=self.g
        folder=ART/group/g.key
        folder.mkdir(parents=True,exist_ok=True)
        # Height pre-filter and physical derivatives. Clamp only on non-repeating edges.
        wrap=group in ('surfaces','ribbons') or g.key in ('stripe','double','kerb','no_stop','no_wait')
        z=np.clip(self.z,-124.99,124.99)
        def grad(ax,span):
            d=np.roll(z,-1,ax)-np.roll(z,1,ax)
            if not wrap or (ax==0 and group!='surfaces'):
                if ax==0:d[0],d[-1]=d[1],d[-2]
                else:d[:,0],d[:,-1]=d[:,1],d[:,-2]
            return d*z.shape[ax]/(span*2000)
        normals=np.stack((-grad(1,g.lx),grad(0,g.ly),np.ones_like(z)),axis=-1)
        normals/=np.sqrt(np.sum(normals*normals,axis=2,keepdims=True))
        ao=np.exp(-np.maximum(0,blur(z,2,wrap)-z)*.112-np.maximum(0,blur(z,6,wrap)-z)*.042)
        orm=np.stack([np.maximum(.29,ao),np.clip(self.r,.042,1),self.m],axis=2)
        color=np.rint(np.clip(self.c,0,255)).astype('uint8')
        if opacity is not None:
            color=np.dstack([color,quant(opacity)])
        maps={'BaseColor':color,'NormalGL':quant(normals*.5+.5),'ORM':quant(orm),
              'Height':np.rint((z+125)*262.14).astype('uint16')}
        if masks is not None:maps['Masks']=quant(np.stack(masks,axis=2))
        files={}
        for name,data in maps.items():
            p=folder/f'{g.key}_{name}.png'
            Image.fromarray(data).save(p,compress_level=2)
            files[name]=p.relative_to(ART).as_posix()
        info=dict(id=g.key,title=title,group=group,metres=[g.lx,g.ly],pixels=[g.w,g.h],
                  repeat='UV' if group=='surfaces' else 'U' if wrap else 'none',description=notes,
                  maps=files,ports=ports)
        (OUT/(g.key+'.json')).write_text(json.dumps(info,ensure_ascii=False),encoding='utf8')
        print(group,g.key,g.w,g.h,round(float(z.min()),2),round(float(z.max()),2),flush=True)

@lru_cache(8)
def source(key):
    p=ART/'surfaces'/key
    def get(kind):
        with Image.open(p/f'{key}_{kind}.png') as a:return np.asarray(a).copy()
    return get('BaseColor'),get('Height'),get('ORM'),json.loads((OUT/(key+'.json')).read_text())['metres']

def sample(g,key,tile=None,x=None,y=None,shift=(0,0)):
    color,h,orm,metres=source(key)
    sx,sy=tile or metres
    x=g.x if x is None else x
    y=g.y if y is None else y
    # Use area-filtered tiles at the requested density to suppress aliasing.
    uw,vh=round(sx*g.w/g.lx),round(sy*g.h/g.ly)
    ii=np.floor((x/sx+.5+shift[0])*uw).astype(int)%uw
    jj=np.floor((y/sy+.5+shift[1])*vh).astype(int)%vh
    def resize(a):
        b=np.array(Image.fromarray(a).resize((uw,vh),Image.Resampling.BILINEAR))
        return tone(b[jj,ii])
    return Field(g,resize(color),resize(h)/262.14-125,resize(orm[:,:,1])/255)

def crackmap(g,count,scale=1):
    # Subdivide each main fracture, then seed tapering secondary fractures.
    im=Image.new('L',(g.w,g.h))
    pen=ImageDraw.Draw(im)
    def draw(x,y,angle,steps,thick,branch):
        pts=[(x,y)]
        for j in range(steps):
            a=angle+g.r.normal(0,.48)
            step=g.r.uniform(.005,.015)*g.w*scale
            x+=math.cos(a)*step
            y+=math.sin(a)*step
            angle+=g.r.normal(0,.136)
            pts.append((x,y))
            if branch and g.r.random()<.083:
                draw(x,y,angle+g.r.choice([-1,1])*1.02,g.r.integers(6,23),max(1,thick-1),False)
        ink=int(g.r.integers(145,256))
        for i in (-g.w,0,g.w):
            for j in (-g.h,0,g.h):
                pen.line([(a+i,b+j) for a,b in pts],ink,thick)
    for k in range(count):
        draw(g.r.uniform(0,g.w),g.r.uniform(0,g.h),g.r.uniform(0,2*pi),g.r.integers(21,73),int(g.r.integers(1,4)),True)
    return np.asarray(im,dtype=F)/255
