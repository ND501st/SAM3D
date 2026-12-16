"""Independent camera per archive frame. The points constrain framing only."""
import cv2,sys,json
import numpy as np
from pathlib import Path
root=Path(__file__).resolve().parents[1]
spec={}
for file in ('portraits.json','additional_views.json','profile_views.json','line_views.json'):
    spec.update(json.loads((root/'tools/traces'/file).read_text(encoding='utf8')))
for key,row in spec.items():
    if row.get('manual'):continue
    w,h=row['size']
    p=np.array(row['points'],dtype=float)
    src,dst=p[:,:3].copy()*.001,p[:,3:].copy()
    best=1e9
    for f in np.geomspace(.68*w,4*w,76):
        K=np.array([[f,0,w/2],[0,f,h/2],[0,0,1.]])
        ok,r,t=cv2.solvePnP(src,dst,K,None,flags=cv2.SOLVEPNP_SQPNP)
        if not ok:continue
        r,t=cv2.solvePnPRefineLM(src,dst,K,None,r,t)
        # Regularize roll and elevation in the two near-profile images. The
        # wheels by themselves are nearly collinear and allow extreme camera rolls.
        for _ in range(9):
            def prior(v):
                R=cv2.Rodrigues(v)[0]
                if key=="heath":return np.array([R[0,2]*.45,(R[2,2]+.113)*1.65])
                return np.array([R[0,2],(R[2,2]+.061)*(.68 if key in ('left','rear','mSide','mEarly','dSide','sign','elm','curve','vienna') else .08)])
            uv,J=cv2.projectPoints(src,r,t,K,None)
            deriv=np.array([(prior(r+v[:,None]*1e-6)-prior(r))*1e6 for v in np.eye(3)]).T
            A=np.vstack((J[:,:6],np.hstack((deriv*w,np.zeros((2,3))))))
            res=np.r_[(dst-uv.reshape(-1,2)).ravel(),-prior(r)*w]
            step=np.linalg.lstsq(A,res,rcond=None)[0]
            r+=step[:3,None]*.76
            t+=step[3:,None]*.76
        q=cv2.projectPoints(src,r,t,K,None)[0].reshape(-1,2)
        m=cv2.Rodrigues(r)[0]
        if ((src@m.T+t.T)[:,2]<=0).any(): continue
        T=np.eye(4)
        T[:3,:3]=m.T@np.diag([1,-1,-1])
        T[:3,3]=(-m.T@t)[:,0]
        if T[2,3]<.25: continue
        err=np.linalg.norm(dst-q,axis=1)
        cost=np.sqrt(((err**2).sum()+sum((w*prior(r))**2))/len(err))
        if cost<best:
            best=cost
            row.update(camera=T.tolist(),focal=f,rms=np.sqrt((err**2).mean()),projected=q.round(1).tolist())
    assert 'focal' in row,key
    print(key,round(row['focal']),round(best,2),np.round(np.array(row['camera'])[:3,3],2))
    print(np.rint(np.array(row['projected'])-dst).astype(int).tolist())
out=root/'out/Fleet/Portraits'
out.mkdir(exist_ok=True)
(out/'cameras.json').write_text(json.dumps(spec,indent=2))
