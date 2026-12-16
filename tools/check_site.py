"""Check reference coverage, geometry changes, wheel placement and before/after captures."""
from pathlib import Path
import json, struct, hashlib
import numpy as np
from PIL import Image
base=Path(__file__).resolve().parents[1]
folder=base/'out/Fleet'
field=folder/'Cabins'
def load(f):
    return json.loads(f.read_text(encoding='utf8'))
poses=load(field/'cameras.json')
old=load(field/'Before/frames.json')
new=load(folder/'Detail/frames.json')
items={a['id']:a for a in load(folder/'audit.json')}
wheel_count=dict(son9_radar=4,son30_radar=4,s125_radar=4,s75_radar=4,prv11=0,p14=0,bm21=6,pu12=8,pu12m=8)
expected={key:n+int(key not in ('pu12','pu12m')) for key,n in wheel_count.items()}
assert {p['id'] for p in poses.values()}==set(expected)
assert len(poses)==20 and sum('rms' in p for p in poses.values())==20
def digest(path):
    return hashlib.sha256(path.read_bytes()).digest()
for key,moving in expected.items():
    assert items[key]['moving']==moving and items[key]['shapeStudy'].startswith('Cabins/')
    assert digest(base/f'build/placement/runtime/fleet_{key}.mesh')!=digest(field/f'Before/fleet_{key}.mesh')
    with (folder/(key+'.glb')).open('rb') as f:
        _,_,_,n,_=struct.unpack('<4sIII4s',f.read(20))
        doc=json.loads(f.read(n))
    wheels=[o for o in doc['nodes'] if o.get('name','').startswith('Wheel_')]
    assert len(wheels)==wheel_count[key]
    if wheels:
        wheel=np.array([o['translation'] for o in wheels])
        axles=np.unique(wheel[:,0])
        for x in axles:
            pair=wheel[wheel[:,0]==x]
            assert len(pair)==2 and np.isclose(sum(pair[:,2]),0)
            assert np.isclose(*pair[:,1])
        assert np.diff(axles).min()>2*wheel[:,1].max(),key
    sources=set()
    directions=[]
    for tag,p in poses.items():
        if p['id']!=key:continue
        sources.add(p['source'])
        with Image.open(field/('new-'+tag+'.png')) as shot:
            assert shot.size==tuple(i*2 for i in p['size'])
            assert shot.getchannel('A').getextrema()==(0,255)
        t=np.array(p['camera'])
        assert t[2,3]>0 and np.isclose(np.linalg.det(t[:3,:3]),1)
        directions.append(t[:2,3]/np.linalg.norm(t[:2,3]))
        if not p.get('manual'):
            pts=np.array(p['points'])
            camera=(pts[:,:3]*.001-t[:3,3])@t[:3,:3]
            assert np.all(camera[:,2]<0)
            uv=camera[:,:2]/camera[:,2:]*[-p['focal'],p['focal']]+np.array(p['size'])/2
            assert np.isclose(np.sqrt(((pts[:,3:]-uv)**2).sum(1).mean()),p['rms'])
    assert len(sources)>=2
    d=np.stack(directions)
    spread=np.rad2deg(np.arccos(np.clip((d@d.T).min(),-1,1)))
    assert spread>35
    for a,b in zip(old[key],new[key],strict=True):
        before=field/'Before'/a
        after=folder/'Detail'/b
        with Image.open(before) as x, Image.open(after) as y:
            assert x.size==y.size==(1600,900)
            assert np.abs(np.asarray(x.convert('RGB'),dtype=float)-np.asarray(y.convert('RGB'),dtype=float)).mean()>.2
    print(key,len(sources),'photos, azimuth range',round(spread,1),'degrees')
