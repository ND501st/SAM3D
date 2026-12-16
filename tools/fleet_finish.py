"""Generate original, seamless one-metre PBR tiles for the ground fleet."""
from pathlib import Path
import numpy as np
from PIL import Image

out=Path(__file__).resolve().parents[1]/'build/placement/finish'
out.mkdir(exist_ok=True,parents=True)
size=1024
rng=np.random.default_rng(1985)
def noise(nx,ny=None):
    ny=ny or nx
    a=rng.standard_normal((ny,nx)).astype('f')
    for n in (nx,ny):
        x=np.arange(size)*n/size
        i=x.astype(int)
        w=(x-i).astype('f')
        w=w*w*(3-2*w)
        a=(a[:,i]*(1-w)+a[:,(i+1)%n]*w).T
    return a
def clamp(x):
    return np.clip(x,0,1)
def write(key,*channels):
    img=np.stack(channels,axis=2)
    Image.fromarray((clamp(img)*255+.5).astype('uint8')).save(out/('T_Fleet'+key+'.png'))

grain=noise(size)
oxide=noise(6)*.41+noise(14)*.31+noise(42)*.28+noise(103)*.27+noise(220)*.19+grain*.13
silt=noise(9)*.34+noise(34)*.37+noise(113)*.24+noise(381)*.22+grain*.26
flow=noise(88,4)*.34+noise(180,9)*.23+noise(45,5)*.28
runs=clamp((flow+oxide*.36-.37)*1.8)
chips=clamp((oxide+grain*.19+noise(307)*.38-1.22)*5)
scuffs=clamp((noise(8,650)+silt-2.32)*2)
mud=clamp((silt+.39*oxide+.16)*1.43)
pits=clamp((grain+oxide-1.98)*2)
patina=clamp(.846+.091*oxide+.057*grain-.19*runs-.16*chips-.16*pits+.105*scuffs)
write('Coat',patina+.077*chips,patina-.072*chips,patina-.144*chips-.04*runs)
height=grain*.028+noise(234)*.059+oxide*.082+.025*scuffs-.146*chips-.11*pits
gx,gy=[np.roll(height,1,i)-np.roll(height,-1,i) for i in (1,0)]
den=np.sqrt(gx*gx+gy*gy+1)
write('Grain',.5+.5*gx/den,.5-.5*gy/den,.5+.5/den)
write('Masks',mud,.645+.097*silt+.11*runs-.24*chips+.06*grain,clamp(.068+chips*.37+scuffs*.19))
