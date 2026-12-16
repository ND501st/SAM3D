"""Verify the shared gallery sculpture after glTF splits vertices along shading seams."""
from pathlib import Path
import json
import numpy as np

folder=Path(__file__).resolve().parents[1]/'out/Fleet'

def surface(key):
    with (folder/(key+'.glb')).open('rb') as f:
        size=int.from_bytes(f.read(20)[12:16],'little')
        doc=json.loads(f.read(size))
        f.read(8)
        buf=f.read()
    def get(index):
        a=doc['accessors'][index]
        view=doc['bufferViews'][a['bufferView']]
        start=view.get('byteOffset',0)+a.get('byteOffset',0)
        dtype={5121:'u1',5123:'<u2',5125:'<u4',5126:'<f4'}[a['componentType']]
        width=3 if a['type']=='VEC3' else 1
        data=np.dtype(dtype)
        return np.ndarray((a['count'],width),data,buf,start,(view.get('byteStride',width*data.itemsize),data.itemsize))
    node=next(n for n in doc['nodes'] if n['name']=='Rack')
    assert 'matrix' not in node and 'scale' not in node
    tris=[]
    for part in doc['meshes'][node['mesh']]['primitives']:
        tris.append(get(part['attributes']['POSITION'])[get(part['indices']).ravel()].reshape(-1,3,3))
    return np.concatenate(tris)

a=surface('strela1_9p31')
b=surface('strela10')
assert len(a)>0 and a.shape==b.shape,(a.shape,b.shape)
error=float(abs(a-b).max())
assert error<1e-6,error
print(f'Shared Strela GLB sculpture matched {len(a):,} triangles. Maximum local deviation {error:.2g}.')
