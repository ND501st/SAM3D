"""Fit two tractor views and two or three civilian ATV views per revised body."""
import cv2,sys,json
import numpy as np
from pathlib import Path
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'tools/blender'))
from carrier_bodies import PROFILES,layout
def trace(name):
    return json.loads((root/'tools/traces'/name).read_text(encoding='utf8'))
marks=trace('carrier.json')
fleet=json.loads((root/'data/scenery/basic_models.json').read_text(encoding='utf8'))
spec={}
for asset in fleet['models']:
    name=asset['id']
    if name not in PROFILES:continue
    tracked=asset['archetype']=='tracked'
    tank=name in 't55 t55_rebels t72 t64 m1 m60a3 leopard1 leopard2 sk105 m109 m110 2s1 2s3'.split()
    L,W=asset['length_m']*(.704 if tank else 1),asset['width_m']
    wheels=layout(name,L,W)
    for tag,ref in marks.items():
        if tracked!=tag.startswith('Track'):continue
        s=ref['side']
        if tracked:
            front,rear=wheels[-1],wheels[-2]
            y=W*.48*s
            pts=[(front[0],y,front[1]),(wheels[-3][0],y,wheels[-3][1]),
                 (wheels[0][0],y,wheels[0][1]),(rear[0],y,rear[1]),
                 (.474*L,s*W*.48,1.059),(.474*L,-s*W*.48,1.059),
                 (-.473*L,s*W*.48,1.059),(wheels[-3][0],y,.004),
                 (wheels[0][0],y,.004),(front[0],-y,front[1])]
        else:
            h=PROFILES[name][1]*2+.084
            r=wheels[-1][1]
            y=W*.48*s
            pts=[(wheels[0][0],y,r),(wheels[-1][0],y,r),(wheels[-1][0],-y,r),
                 (-.487*L,s*W*.404,h),(.436*L,s*W*.486,h),(.498*L,s*W*.35,h),
                 (.498*L,-s*W*.35,h),(.436*L,-s*W*.486,h),
                 (.484*L,s*.326*W,h+.115),(.484*L,-s*.326*W,h+.115),
                 (wheels[-1][0],y,r*2),(wheels[-1][0],-y,r*2)]
        points=[[*np.rint(np.array(pt)*1000).astype(int).tolist(),*uv] for pt,uv in zip(pts,ref['pixels'],strict=True) if uv]
        spec[name+'_'+tag]=dict(id=name,source=ref['source'],size=ref['size'],points=points)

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
        if key.endswith(('Profile','Head')):
            # Wheel centres are almost collinear. The near side and level ground constrain the
            # otherwise ambiguous roll in the cropped side photograph.
            for it in range(14):
                uv,J=cv2.projectPoints(src,r,t,K,None)
                def prior(vec):
                    R=cv2.Rodrigues(vec)[0]
                    if key.endswith('Head'):return np.array([R[0,2]*2,(R[2,2]+.042)*2,R[2,1]*1.2])
                    return np.array([R[0,2]*2,(R[2,2]+.052)*1.4,(R[2,0]+.255)*.74])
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
    assert 'focal' in row,key
    print(key,round(row['focal']),round(best,2),np.round(np.array(row['camera'])[:3,3],2))
    print(np.rint(np.array(row['projected'])-dst).astype(int).tolist())
out=root/'out/Fleet/Carriers'
out.mkdir(exist_ok=True)
(out/'cameras.json').write_text(json.dumps(spec,indent=2))
