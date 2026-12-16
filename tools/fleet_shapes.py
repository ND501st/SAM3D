"""Find repeated silhouettes within the project, independently of colour and tessellation.

The metric is the mean mask IoU across orthographic X/Y/Z projections.
No comparison with real vehicles or assertion of historical accuracy.
"""
import json, struct, sys
from pathlib import Path
import numpy as np
import cv2

root=Path(__file__).resolve().parents[1]
if len(sys.argv)>1:
    root=Path(sys.argv[1])
folder=root/'out/Fleet'
dst=folder/'Study'
dst.mkdir(exist_ok=True)
def faces(path):
    with path.open('rb') as f:
        assert f.read(12)==struct.pack('<4sII',b'PNM2',0,3)
        n,t=struct.unpack('<II',f.read(8))
        points=np.fromfile(f,'<f4',n*12).reshape(-1,12)[:,:3]
        idx=np.fromfile(f,'<u4',t*3).reshape(-1,3)
        return points[idx]

def mask(key):
    paths=[root/'build/placement/runtime'/('fleet_'+key+tail+'.mesh') for tail in ['','_turn']]
    triangles=np.concatenate([faces(p) for p in paths if p.exists()])
    bounds=triangles.reshape(-1,3)
    span=np.ptp(bounds,axis=0)
    assert np.min(span)>0
    # Uniform scale preserves all three aspect ratios and ground height.
    q=(triangles-bounds.min(axis=0))*(316/span.max())
    q[:,:,:2]+=158-span[:2]*158/span.max()
    q=np.rint(q+2).astype(np.int32)
    out=np.zeros((3,321,321),np.uint8)
    for view,axes in enumerate([(0,2),(1,2),(0,1)]):
        pts=np.ascontiguousarray(q[:,:,axes])
        a=pts[:,1]-pts[:,0]
        b=pts[:,2]-pts[:,0]
        for tri in pts[(a[:,0]*b[:,1]-a[:,1]*b[:,0])!=0]:
            cv2.fillConvexPoly(out[view],tri,1)
    return out

entries=json.loads((folder/'audit.json').read_text())
masks=np.stack([mask(e['id']) for e in entries])
assert np.all(masks.sum((2,3))>0)
pairs=[]
for i,a in enumerate(masks):
    for j in range(i):
        b=masks[j]
        iou=(a&b).sum((1,2))/(a|b).sum((1,2))
        if iou.mean()>=.965:
            pairs.append(dict(ids=[entries[k]['id'] for k in (j,i)],iou=iou.round(4).tolist()))
result={'count':len(entries),'threshold':.965,'flagged':len(set(s for p in pairs for s in p['ids'])),'pairs':pairs}
(dst/'silhouettes.json').write_text(json.dumps(result,indent=2))
print(len(entries),'shapes.',result['flagged'],'entries in',len(pairs),'pairs at >=96.5% mean three-view overlap.')
