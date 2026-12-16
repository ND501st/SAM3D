"""Fit a single perspective camera per image from hand-picked 3D/2D correspondences."""
import cv2, json
import numpy as np
from pathlib import Path
root=Path(__file__).resolve().parents[1]
def trace(name):
    return json.loads((root/'tools/traces'/name).read_text(encoding='utf8'))
spec=trace('site.json')
for tag in ('truckSide','truckFront'):
    row=trace('transport.json')[tag]
    row['source']='../CarStudy/'+row['source']
    row['id']='bm21'
    row['points']=[p for p in row['points'] if p[0]>200 or p[2]==607]
    spec[tag]=row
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
        if key.endswith("Profile"):
            # Wheel centres are almost collinear. The near side and level ground constrain the
            # otherwise ambiguous roll in the cropped side photograph.
            for it in range(14):
                uv,J=cv2.projectPoints(src,r,t,K,None)
                def prior(vec):
                    R=cv2.Rodrigues(vec)[0]
                    return np.array([R[0,2]*2,(R[2,2]-.075)*.74,(R[2,0]+.255)*.74])
                roll=prior(r)
                dr=np.array([(prior(r+delta[:,None]*1e-6)-roll)*1e6
                             for delta in np.eye(3)])
                A=np.vstack([J[:,:6],np.hstack([dr.T,np.zeros((3,3))])*w])
                residual=np.r_[(dst-uv.reshape(-1,2)).ravel(),-roll*w]
                step=np.linalg.lstsq(A,residual,rcond=None)[0]
                r+=step[:3,None]*.8
                t+=step[3:,None]*.8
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
out=root/'out/Fleet/Cabins'
out.mkdir(exist_ok=True)
(out/'cameras.json').write_text(json.dumps(spec,indent=2))
