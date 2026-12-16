"""Fit a single perspective camera per image from hand-picked 3D/2D correspondences."""
import cv2, json
import numpy as np
from pathlib import Path
root=Path(__file__).resolve().parents[1]
spec=json.loads((root/'tools/traces/uaz469.json').read_text(encoding='utf8'))
spec.update(json.loads((root/'tools/traces/transport.json').read_text(encoding='utf8')))
spec.update(json.loads((root/'tools/traces/tanker.json').read_text(encoding='utf8')))
for key,row in spec.items():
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
        err=np.linalg.norm(dst-q,axis=1)
        cost=np.sqrt((err**2).mean())
        if cost<best:
            best=cost
            row.update(camera=T.tolist(),focal=f,rms=cost,projected=q.round(1).tolist())
    print(key,round(row['focal']),round(best,2),np.round(np.array(row['camera'])[:3,3],2))
    print(np.rint(np.array(row['projected'])-dst).astype(int).tolist())
out=root/'out/Fleet/Study'
out.mkdir(exist_ok=True)
(out/'cameras.json').write_text(json.dumps(spec,indent=2))
