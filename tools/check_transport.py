"""Check axle positions and motion on the files the viewer actually consumes."""
import json
import struct
from pathlib import Path
import numpy as np

root=Path(__file__).resolve().parents[1]
folder=root/'out/Fleet'
# GLB axis order is forward X, height Y, lateral Z.
stances={
    'uaz469': ([-1.0475,1.3325],[.7225,.7225],.388),
    'ural_truck': ([-2.529,-1.129,2.396],[1.,1.,1.],.607),
    'motorcycle': ([-.7,.7],[0.,0.],.338),
    'atz_38': ([-1.375,2.425],[1.02,.90],.523)}
for key,(xs,tracks,height) in stances.items():
    with (folder/(key+'.glb')).open('rb') as f:
        magic,version,length,n,tag=struct.unpack('<4sIII4s',f.read(20))
        assert magic==b'glTF' and version==2
        doc=json.loads(f.read(n))
        f.read(8)
        raw=f.read()
    rig=doc['animations'][0]
    moving={ch['target']['node']:rig['samplers'][ch['sampler']] for ch in rig['channels'] if ch['target']['path']=='rotation'}
    hits=[]
    for idx,node in enumerate(doc['nodes']):
        if not node.get('name','').startswith('Wheel_'):
            continue
        assert idx in moving
        x,h,y=node['translation']
        hits.append([x,h,y])
        ptr=doc['accessors'][moving[idx]['output']]
        view=doc['bufferViews'][ptr['bufferView']]
        q=np.frombuffer(raw,dtype='<f4',count=4*ptr['count'],offset=view.get('byteOffset',0)+ptr.get('byteOffset',0)).reshape(-1,4)
        assert len(q)==121 and np.allclose(np.linalg.norm(q,axis=1),1,atol=.001)
        assert abs(q[-1]@q[0])>.9999 and np.max(abs(q[:,:2]))<1e-5
        assert np.allclose(np.abs((q[1:]*q[:-1]).sum(1)),np.cos(np.pi/120),atol=.0001)
    expected=[[x,height,y] for x,t in zip(xs,tracks) for y in sorted({-t,t})]
    assert len(moving)==len(hits)==len(expected) and np.allclose(sorted(hits),expected,atol=1e-5),key
    print(key,len(hits),'rolling nodes with spacing',np.diff(xs).round(4))
cameras=json.loads((folder/'Study/cameras.json').read_text(encoding='utf8'))
for asset in stances:
    views=[r for r in cameras.values() if r.get('id','uaz469')==asset]
    assert len({r['source'] for r in views})>=2,asset
    locations=np.asarray([np.array(r['camera'])[:2,3] for r in views])
    d=locations/np.linalg.norm(locations,axis=1,keepdims=True)
    separation=np.rad2deg(np.arccos(np.clip((d@d.T).min(),-1,1)))
    assert separation>20,asset
    print(asset,len(views),'camera fits. Azimuth spread',round(separation),'degrees')
