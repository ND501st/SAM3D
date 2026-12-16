"""Generate studio views from shared before/after bounds. Yaw and pitch are visual estimates."""
from pathlib import Path
import numpy as np
import json,struct,sys
root=Path(__file__).resolve().parents[1]
before=Path(sys.argv[1]) if len(sys.argv)>1 else root/'out/Fleet/Glazing/Before'
views=json.loads((root/'tools/traces/glazing_views.json').read_text(encoding='utf8'))
def read(file):
    with file.open('rb') as f:
        assert f.read(4)==b'PNM2'
        f.seek(12)
        n,t=struct.unpack('<II',f.read(8))
        return np.fromfile(f,'<f4',n*12).reshape(-1,12)[:,:3]*[1,-1,1]
spec={}
for key,rows in views.items():
    pts=np.vstack([read(p) for where in (root/'build/placement/runtime',before)
                   for suffix in ('','_turn') if (p:=where/f'fleet_{key}{suffix}.mesh').exists()])
    if not (root/"build/placement/runtime"/f"fleet_{key}.mesh").exists():continue
    for j,row in enumerate(rows):
        if 'camera' in row:
            spec[f'{key}-{j+1}']=dict(row,id=key)
            continue
        a,e=np.radians([row['yaw'],row['elevation']])
        x=np.array([-np.sin(a),np.cos(a),0])
        z=np.array([np.cos(a)*np.cos(e),np.sin(a)*np.cos(e),np.sin(e)])
        rot=np.stack([x,np.cross(z,x),z]).T
        q=pts@rot
        centre=(q.max(0)+q.min(0))/2
        w,h,f=1080,675,1660
        centre[2]=np.max(q[:,2:]+np.abs(q[:,:2]-centre[:2])*f/[w*.453,h*.45])
        if 'focus' in row:
            centre=np.asarray(row['focus'])@rot
            centre[2]+=row['span']*f/w
        mat=np.eye(4)
        mat[:3,:3]=rot
        mat[:3,3]=rot@centre
        spec[f'{key}-{j+1}']=dict(row,id=key,camera=mat.tolist(),size=[w,h],focal=f)
dest=root/'out/Fleet/Glazing'
dest.mkdir(exist_ok=True)
(dest/'cameras.json').write_text(json.dumps(spec,indent=2),encoding='utf8')
