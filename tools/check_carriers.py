"""Check reference coverage, geometry changes, wheel placement and before/after captures."""
from pathlib import Path
import json, struct, hashlib
import numpy as np
from PIL import Image
base=Path(__file__).resolve().parents[1]
folder=base/'out/Fleet'
field=folder/'Carriers'
def load(f):
    return json.loads(f.read_text(encoding='utf8'))
poses=load(field/'cameras.json')
old=load(field/'Before/frames.json')
new=load(folder/'Detail/frames.json')
items={a['id']:a for a in load(folder/'audit.json')}
import sys
sys.path.insert(0,str(base/'tools/blender'))
from carrier_bodies import PROFILES,FINISH
wheel_count={k:2*(v[0]+2) if isinstance(v[0],int) else 2*len(v[0]) for k,v in PROFILES.items()}
previous={e['id']:e for e in load(field/'Before/audit.json')}
expected={k:previous[k]['moving'] for k in [*PROFILES,*FINISH]}
assert {k for k in previous if not previous[k].get('shapeStudy')}==set(expected)
assert {p['id'] for p in poses.values()}==set(PROFILES)
assert len(poses)==72 and sum('rms' in p for p in poses.values())==72
current_studies={'t72','t64','sk105','m1','m60a3','leopard1','leopard2','t55','t55_rebels','bmp1','bmp1_warsaw_pact','bmp2','marder','btr60','btr60_rebels','m2','btr70','m3','saurer_4k4f','m113'}
# The revised M113 and Saurer each have five lower and two raised wheels per side.
for subject in ('m113','saurer_4k4f'):
    expected[subject]=wheel_count[subject]=14
# Two revised sets of wheels have an extra pair. Each retains its upper art node.
for subject in ('m109','2s1'):
    wheel_count[subject]=18
    expected[subject]=19
exhibits=('osa_9a33', 'dummy_osa', 'kub_launcher', 'kub_radar', 'strela10', 'p40', 'zsu_23_4', 'strela1_9p31', 'm109', 'm110', 'mlrs', '2s1', '2s3')
def digest(path):
    return hashlib.sha256(path.read_bytes()).digest()
for key,moving in expected.items():
    assert items[key]['moving']==moving and items[key]['finishStudy' if key in FINISH else 'shapeStudy'].startswith('Crests/' if key in exhibits else 'Portraits/' if key in current_studies else 'Carriers/')
    assert digest(base/f'build/placement/runtime/fleet_{key}.mesh')!=digest(field/f'Before/fleet_{key}.mesh')
    with (folder/(key+'.glb')).open('rb') as f:
        _,_,_,n,_=struct.unpack('<4sIII4s',f.read(20))
        doc=json.loads(f.read(n))
    wheels=[o for o in doc['nodes'] if o.get('name','').startswith('Wheel_')]
    assert len(wheels)==wheel_count.get(key,0)
    if wheels:
        wheel=np.array([o['translation'] for o in wheels])
        axles=np.unique(wheel[:,0])
        for x in axles:
            pair=wheel[wheel[:,0]==x]
            assert len(pair)==2 and np.isclose(sum(pair[:,2]),0)
            assert np.isclose(*pair[:,1])
        # End wheels sit above the main run. Test centre separation in both dimensions.
        for j,(x,y,z) in enumerate(wheel):
            for a,b,c in wheel[j+1:]:
                if np.sign(z)==np.sign(c):
                    assert np.hypot(x-a,y-b)>.1,key
    sources=set()
    directions=[]
    for tag,p in poses.items():
        if p['id']!=key:continue
        sources.add(p['source'])
        with Image.open(field/('new-'+tag+'.png')) as shot:
            assert shot.size==tuple(i*(2 if p['size'][0]==500 else 1) for i in p['size'])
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
    spread=0
    if key in PROFILES:
        assert len(sources)==(2 if isinstance(PROFILES[key][0],int) else 3)
        d=np.stack(directions)
        spread=np.rad2deg(np.arccos(np.clip((d@d.T).min(),-1,1)))
        assert spread>35,key
    else:assert not sources
    for a,b in zip(old[key],new[key],strict=True):
        before=field/'Before'/a
        after=folder/'Detail'/b
        with Image.open(before) as x, Image.open(after) as y:
            assert x.size==y.size==(1600,900)
            difference=np.abs(np.asarray(x.convert('RGB'),dtype=float)-np.asarray(y.convert('RGB'),dtype=float))
            assert np.count_nonzero(difference.max(axis=2)>3)>150,(key,a)
    print(key,len(sources),'photos, azimuth range',round(spread,1),'degrees')
