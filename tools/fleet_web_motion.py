"""Match GLB primitive runs to engine animation groups by triangle positions, after material splitting."""
from pathlib import Path
import json,struct
import numpy as np

def annotate(root,key,doc,blob):
    base=root/'build/placement/runtime'/('fleet_'+key)
    file=base.with_suffix('.stage')
    if not file.exists():return
    data=file.read_bytes()
    count=struct.unpack_from('<I',data,8)[0]
    if not count:return
    rows=json.loads((root/'out/Fleet/motion-index.json').read_text())[key]
    raw=base.with_suffix('.mesh').read_bytes()
    nv,nt=struct.unpack_from('<II',raw,12)
    xyz=np.frombuffer(raw,'<f4',nv*12,20).reshape(-1,12)[:,[0,2,1]]
    faces=np.frombuffer(raw,'<u4',3*nt,20+48*nv).reshape(-1,3)
    def read(index):
        a=doc['accessors'][index]
        view=doc['bufferViews'][a['bufferView']]
        offset=view.get('byteOffset',0)+a.get('byteOffset',0)
        width=3 if a['type']=='VEC3' else 1
        dt={5123:'<u2',5125:'<u4',5126:'<f4'}[a['componentType']]
        return np.frombuffer(blob,dt,width*a['count'],offset).reshape(-1,3)
    cached={}
    at=16
    props=0
    for i in range(count):
        kind,parent,x,y,z,num=struct.unpack_from('<ii3fi',data,at)
        _,_,start,length,drop,total=struct.unpack_from('<6I',data,at+24)
        first=rows[parent]['range'][2]+drop
        at+=96
        target=xyz[faces[first:first+total]].mean(1)
        node=next(q for q in doc['nodes'] if q['name']==rows[parent]['node'])
        centre=node.get('translation',[0,0,0])
        for p in doc['meshes'][node['mesh']]['primitives']:
            if p['indices'] not in cached:
                coordinates=read(p['attributes']['POSITION'])
                cached[p['indices']]=coordinates[read(p['indices'])].mean(1)+centre
            pts=cached[p['indices']]
            options=np.flatnonzero(np.max(abs(pts-target[0]),axis=1)<1e-5)
            index=next((j for j in options if j+total<=len(pts) and np.max(abs(pts[j:j+total]-target))<1e-5),None)
            if index is None:continue
            group=dict(first=int(index)*3,count=total*3)
            if kind==4:
                knots=np.frombuffer(data,'<f4',num*3,at).reshape(-1,3)[:,[0,2,1]]
                group.update(at=(int(index)+start-first)*3,size=length*3,origin=([x,z,y]-np.array(centre)).tolist(),path=knots.tolist())
            else:
                props+=1
                group.update(slot=props)
            p.setdefault('movement',[]).append(group)
            break
        else:raise ValueError((key,node['name'],i,total,'GLB surface misalignment'))
        at+=num*12
    assert at==len(data)
if __name__=='__main__':
    import sys
    root=Path(sys.argv[1])
    for file in (root/'build/placement/runtime').glob('fleet_*.stage'):
        key=file.stem[6:]
        if file.stat().st_size==16:continue
        glb=(root/'out/Fleet'/(key+'.glb')).read_bytes()
        n=int.from_bytes(glb[12:16],'little')
        annotate(root,key,json.loads(glb[20:20+n]),glb[28+n:])
        print(key)
