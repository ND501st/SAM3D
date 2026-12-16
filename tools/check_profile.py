"""Reproject exported carrier landmarks into both hand-registered profile views."""
from pathlib import Path
import json,struct
import numpy as np

root=Path(__file__).resolve().parents[1]
study=root/'out/Fleet/Profile'
cams=json.loads((study/'cameras.json').read_text(encoding='utf8'))
def read(folder):
    with (folder/'fleet_osa_9a33.mesh').open('rb') as f:
        assert struct.unpack('<4sII',f.read(12))==(b'PNM2',0,3)
        for level in range(3):
            n,t=struct.unpack('<II',f.read(8))
            pts=np.fromfile(f,'<f4',n*12).reshape(n,12)[:,:3]*[1,-1,1]
            f.seek(12*t,1)
            yield pts
        assert not f.read(1)

def project(v,cam):
    m=np.array(cam['camera'])
    q=(v-m[:3,3])@m[:3,:3]
    w,h=cam['size']
    return q[:,:2]*[-cam['focal'],cam['focal']]/q[:,2:]+[w*.5,h*.5+cam.get('shift_y',0)*w]

def measure(pts,prior):
    x,y,z=pts.T
    deck=2.15 if prior else 2.15*.951
    # Corner of the raised side strip at the lower outside edge of each rib.
    edge=pts[(y>1.306)&(y<1.365)&(x>-1.61)&(x<1.694)&(z>deck+.021)&(z<deck+.051)]
    # Exclude the front hatch handles, which are higher up on the brow.
    if not prior:edge=edge[edge[:,0]<1.13]
    assert len(edge)>5
    ends=edge[[edge[:,0].argmax(),edge[:,0].argmin()]]
    centres=[]
    for c in (2.3,-.4,-3):
        # Only the tyres go through the bottom of this horizontal slice.
        patch=pts[(abs(x-c)<.67)&(z<.26)&(y>.85)]
        mid=(patch.max(0)+patch.min(0))*.5
        centres.append([mid[0],mid[1]+.25,.64 if prior else .60864])
    wheelbase=centres[0][0]-centres[-1][0]
    track=2*(centres[0][1]-.25)
    return dict(length=round(float(np.ptp(x)),4),span=round(float(wheelbase),4),
                deck=round(deck,4),track=round(float(track),4),centres=centres,strip=ends)

results={}
for tag,folder in [('previous',study/'Before'),('revised',root/'build/placement/runtime')]:
    runs=[measure(p,tag=='previous') for p in read(folder)]
    r=runs[0].copy()
    # On the plain tyre LOD the sidewall is symmetric. The nearer LODs include raised detail.
    r['track']=runs[-1]['track']
    print(tag,[(v['length'],v['span'],v['track']) for v in runs])
    if tag=='revised':
        assert abs(r['length']-9.165)<.002
        assert all(abs(v['span']-5.4)<.002 for v in runs)
        assert abs(r['track']-2.275)<.001
    result={k:v for k,v in r.items() if k not in ('centres','strip')}
    result['views']={}
    for i,photo_x in [(14,[673-260,935-260]),(15,[326,590])]:
        view=cams['osa_9a33-'+str(i)]
        strip=project(r['strip'],view)
        hubs=project(r['centres'],view)
        # The hub locations were used in camera registration. Only score the side strip.
        residual=round(float(abs(strip[:,0]-photo_x).mean()),1)
        print(i,'strip',strip.round().tolist(),'hubs',hubs.round().tolist(),'error',residual)
        result['views'][i]=dict(photo=photo_x,render=strip[:,0].round().astype(int).tolist(),mae=residual)
    results[tag]=result
for i in (14,15):
    assert results['revised']['views'][i]['mae']<results['previous']['views'][i]['mae']
(study/'registration.json').write_text(json.dumps(results,indent=2),encoding='utf8')
