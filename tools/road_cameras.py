"""Fit a single perspective camera per image from hand-picked 3D/2D correspondences."""
import cv2, json
import numpy as np
from pathlib import Path
root=Path(__file__).resolve().parents[1]
def trace(name):
    return json.loads((root/'tools/traces'/name).read_text(encoding='utf8'))
spec=trace('road.json')
def add(key,asset,source,dx=0,dz=0,cab_only=False):
    row=source.copy()
    row['id']=asset
    pts=[]
    for x,y,z,u,v in row['points']:
        if cab_only and x<0: continue
        if x in (2340,2380,2396):
            z={'tzm_9t217':553,'s75_transloader':526,'s125_transloader':514}.get(asset,z)
        elif dz:
            z+=dz
        pts.append([x+dx,y,z,u,v])
    row['points']=pts
    spec[key]=row

vans=trace('field.json')
for tag in ('shopA','shopC'):
    vans[tag]['source']='../Service16/'+vans[tag]['source']
    add('short'+tag[-1],'p19',vans[tag])
for tag in ('truckSide','truckFront'):
    src=trace('transport.json')[tag]
    src['source']='../CarStudy/'+src['source']
    if tag=='truckFront':add('vanQuarter','p18',src,cab_only=True)
    add('flat'+tag[5:],'kub_transloader',src,312,cab_only=True)
for suffix in ('Left','Right'):
    add('tractor'+suffix,'s75_transloader',spec['vintage'+suffix],3530,cab_only=True)
for tag,asset,dx,dz in [('steel','tzm_9t217',1181,18),('flatbed','s125_transloader',1103,-77)]:
    for side in ('shopC','shopA'):
        add(tag+side[-1],asset,vans[side],dx,dz,True)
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
        if T[2,3]<.25: continue
        err=np.linalg.norm(dst-q,axis=1)
        cost=np.sqrt((err**2).mean())
        if cost<best:
            best=cost
            row.update(camera=T.tolist(),focal=f,rms=cost,projected=q.round(1).tolist())
    print(key,round(row['focal']),round(best,2),np.round(np.array(row['camera'])[:3,3],2))
    print(np.rint(np.array(row['projected'])-dst).astype(int).tolist())
out=root/'out/Fleet/Trucks'
out.mkdir(exist_ok=True)
(out/'cameras.json').write_text(json.dumps(spec,indent=2))
