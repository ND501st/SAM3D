"""Compare the cab glass actually written into both runtime files and project it into the review."""
from pathlib import Path
import struct,json
import numpy as np

root=Path(__file__).resolve().parents[1]
d=root/'out/Fleet/Glazing'
view=json.loads((d/'cameras.json').read_text(encoding='utf8'))['osa_9a33-6']
def outline(points):
    pts=sorted(set(tuple(v) for v in np.round(points,2)))
    def chain(q):
        line=[]
        for u,v in q:
            while len(line)>=2:
                x,y=line[-2]
                a,b=line[-1]
                if (a-x)*(v-y)>(b-y)*(u-x):break
                line.pop()
            line.append((u,v))
        return line[:-1]
    return chain(pts)+chain(pts[::-1])

def check(file):
    data=[]
    with file.open('rb') as f:
        assert struct.unpack('<4sII',f.read(12))==(b'PNM2',0,3)
        for level in range(3):
            n,t=struct.unpack('<II',f.read(8))
            a=np.fromfile(f,'<f4',n*12).reshape(-1,12)
            f.seek(t*12,1)
            x,y,z=a[:,:3].T
            glass=(np.abs(a[:,11]-z-64)<.001)&(x>2.35)&(x<4.02)&(z>1.62)&(z<2.144)
            panels=[]
            for sign in (-1,1):
                pts=a[glass&(y*sign>1.183),:3].astype(float)
                assert len(pts)>10
                panels.append(np.unique(pts*[1,sign,1],axis=0))
            assert np.allclose(*panels,atol=1e-5)
            pane=panels[0]
            m=np.asarray(view['camera'])
            cam=(pane-m[:3,3])@m[:3,:3]
            proj=np.asarray(view['size'])/2+cam[:,:2]/(-cam[:,2:])*view['focal']*[1,-1]
            data.append((np.ptp(pane[:,0]),pane[:,2].min(),outline(proj)))
    return data
name='fleet_osa_9a33.mesh'
a=check(d/'Before'/name)
b=check(root/'build/placement/runtime'/name)
for old,new in zip(a,b):
    assert new[0]<old[0]*.72 and new[1]>old[1],(old[:2],new[:2])
ratio=round(100*(1-b[0][0]/a[0][0]),1)
print('Both side windows matched at three detail levels. Length reduction',ratio,'%')
(d/'windows.json').write_text(json.dumps(dict(previous=a[0][2],revised=b[0][2],shorter=ratio)),encoding='utf8')
