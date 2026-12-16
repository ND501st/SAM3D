"""Match the side image using wheel centres and a weak perspective prior, keep both renders on one camera."""
from pathlib import Path
import numpy as np
import json,struct
from scipy.optimize import least_squares
root=Path(__file__).resolve().parents[1]
before=root/'out/Fleet/Studio/Before'
views={k:[dict(yaw=y,elevation=e) for y,e in angles] for k,angles in [
    ('pu12m',[(30,21),(146,18),(-94,1)]),('kub_launcher',[(90,0),(0,88),(0,15),(180,-1)]),
    ('kub_transloader',[(-90,5),(-130,26)])]}
obs=np.array([[509,349],[397,345],[277,341],[164,339]])
wheels=np.array([[x,-1.35,.562] for x in [2.2,.807,-.807,-2.2]])
def fit(p,report=False):
    a,e,r,u,v,d,f=p
    a,e,r=np.radians([a,e,r])
    x=np.array([-np.sin(a),np.cos(a),0])
    z=np.array([np.cos(a)*np.cos(e),np.sin(a)*np.cos(e),np.sin(e)])
    x=x*np.cos(r)+np.cross(z,x)*np.sin(r)
    rot=np.stack([x,np.cross(z,x),z]).T
    q=wheels@rot-[u,v,d]
    xy=q[:,:2]*[-f,f]/q[:,2:]+[320,227.5]
    if report:
        mat=np.eye(4)
        mat[:3,:3]=rot
        mat[:3,3]=rot@[u,v,d]
        print(xy.round(1),'hub rms px',np.sqrt(((xy-obs)**2).sum(axis=1).mean()))
        return dict(camera=mat.tolist(),focal=f*2,size=[1280,910],hubs=xy.tolist())
    return np.r_[(xy-obs).ravel(),(p[0]+96)/4,(p[1]-2)/2,(d-28)/6]
views['pu12m'][2]=fit(least_squares(fit,[-96,2,1,-.1,2,28,2100]).x,True)

def read(file):
    with file.open('rb') as f:
        assert f.read(4)==b'PNM2'
        f.seek(12)
        n,t=struct.unpack('<II',f.read(8))
        return np.fromfile(f,'<f4',n*12).reshape(-1,12)[:,:3]*[1,-1,1]
spec={}
for key,rows in views.items():
    pts=np.vstack([read(p) for where in (root/'build/placement/runtime',before)
                   for suffix in ('','_turn') if (p:=where/f'fleet_{key}{suffix}.mesh').exists()])
    if not (root/"build/placement/runtime"/f"fleet_{key}.mesh").exists():continue
    for j,row in enumerate(rows):
        if 'camera' in row:
            spec[f'{key}-{j+1}']=dict(row,id=key)
            continue
        a,e=np.radians([row['yaw'],row['elevation']])
        x=np.array([-np.sin(a),np.cos(a),0])
        z=np.array([np.cos(a)*np.cos(e),np.sin(a)*np.cos(e),np.sin(e)])
        rot=np.stack([x,np.cross(z,x),z]).T
        q=pts@rot
        centre=(q.max(0)+q.min(0))/2
        w,h,f=1080,675,1660
        centre[2]=np.max(q[:,2:]+np.abs(q[:,:2]-centre[:2])*f/[w*.453,h*.45])
        if 'focus' in row:
            centre=np.asarray(row['focus'])@rot
            centre[2]+=row['span']*f/w
        mat=np.eye(4)
        mat[:3,:3]=rot
        mat[:3,3]=rot@centre
        spec[f'{key}-{j+1}']=dict(row,id=key,camera=mat.tolist(),size=[w,h],focal=f)
dest=root/'out/Fleet/Studio'
dest.mkdir(exist_ok=True)
(dest/'cameras.json').write_text(json.dumps(spec,indent=2),encoding='utf8')
