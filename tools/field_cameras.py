"""Fit a single perspective camera per image from hand-picked 3D/2D correspondences."""
import cv2, json
import numpy as np
from pathlib import Path
root=Path(__file__).resolve().parents[1]
def trace(name):
    return json.loads((root/'tools/traces'/name).read_text(encoding='utf8'))
spec=trace('field.json')
for tag in ('truckSide','truckFront'):
    row=trace('transport.json')[tag]
    spec[tag]=dict(row,id='zip2',source='../CarStudy/'+row['source'])
for tag in ('tankSide','tankFront'):
    row=trace('tanker.json')[tag]
    # The civilian water truck has two axles. Use its rear hub as the centre of the tandem.
    pts=row['points']
    for p in pts:
        x,y,z=p[:3]
        p[:3]=[-1690 if x==-1375 else 2340 if x==2425 else 3288 if x==3500 else 3159 if x==3396 else
               1683 if x==1975 else 1786 if x==1990 else x, y,
               599 if z==523 else 2420 if z==2302 else 1880 if z==1824 else z]
    spec[tag]=dict(row,id='propellant_tanker',source='../CarStudy/'+row['source'])
def framed(position,target,focal):
    z=np.subtract(position,target)
    z=z/np.linalg.norm(z)
    x=np.cross([0.,0.,1.],z)
    x/=np.linalg.norm(x)
    T=np.eye(4)
    T[:3,:3]=np.stack([x,np.cross(z,x),z],axis=1)
    T[:3,3]=position
    return dict(camera=T.tolist(),focal=focal,manual=True)
spec['clothA'].update(framed([14,0,1.61],[6,.263,1.212],546))
spec['towerA']=dict(id='antenna_mast',size=[500,375],source='19.jpg',
                    **framed([5,2,2],[0,0,13.8],895))
spec['towerB']=dict(id='antenna_mast',size=[500,1151],source='20.jpg',
                    **framed([8,-19,1.3],[0,0,7.31],1450))
for key,row in spec.items():
    if row.get('manual'):continue
    w,h=row['size']
    p=np.array(row['points'],dtype=float)
    src,dst=p[:,:3].copy()*.001,p[:,3:].copy()
    best=1e9
    for f in np.geomspace(.68*w,4*w,130):
        K=np.array([[f,0,w/2],[0,f,h/2],[0,0,1.]])
        ok,r,t=cv2.solvePnP(src,dst,K,None,flags=cv2.SOLVEPNP_SQPNP)
        if not ok:continue
        r,t=cv2.solvePnPRefineLM(src,dst,K,None,r,t)
        q=cv2.projectPoints(src,r,t,K,None)[0].reshape(-1,2)
        m=cv2.Rodrigues(r)[0]
        if ((src@m.T+t.T)[:,2]<=0).any(): continue
        T=np.eye(4)
        T[:3,:3]=m.T@np.diag([1,-1,-1])
        T[:3,3]=(-m.T@t)[:,0]
        if T[2,3]<.6: continue
        err=np.linalg.norm(dst-q,axis=1)
        cost=np.sqrt((err**2).mean())
        if cost<best:
            best=cost
            row.update(camera=T.tolist(),focal=f,rms=cost,projected=q.round(1).tolist())
    print(key,round(row['focal']),round(best,2),np.round(np.array(row['camera'])[:3,3],2))
    print(np.rint(np.array(row['projected'])-dst).astype(int).tolist())
out=root/'out/Fleet/Field'
out.mkdir(exist_ok=True)
(out/'cameras.json').write_text(json.dumps(spec,indent=2))
