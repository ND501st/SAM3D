"""Partition existing PNM2 buffers into local-space display nodes without rebaking art."""
from pathlib import Path
import numpy as np
import struct,zlib,json

def index(parts,split):
    rows=[]
    for name,(verts,faces,_,pivot,axis,_) in parts.items():
        if not verts or name.startswith('Lift_'):continue
        p=np.asarray(verts,dtype='f')*[1,-1,1]
        ctr=np.array(pivot)*[1,-1,1]
        kind=1 if name.startswith('Wheel') else 2 if name=='Crown' else 3 if axis else 0
        assert kind!=1 or axis=='Y'
        r=float(np.linalg.norm((p-ctr)[:,[0,2]],axis=1).max()) if kind==1 else 0
        if not axis:ctr=np.zeros(3)
        n=sum(map(len,faces))
        rows.append(dict(node=name,kind=kind,pivot=ctr.tolist(),radius=r,source=int(split and name=='Crown'),
                         axis='XYZ'.index(axis) if axis else -1,verts=n,tris=n-2*len(faces),
                         bounds=np.r_[p.min(0),p.max(0)].tolist()))
    return rows

def write(runtime,dest,key,levels):
    # The static base is first even when the generator happened to build the wheels first.
    names=[j['node'] for j in sorted(levels[0],key=lambda r:r['kind'])]
    assert len(names)==len(set(names)) and len(names)<96,(key,names)
    table={r['node']:r for r in levels[0]}
    for rows in levels:
        assert set(names)=={r['node'] for r in rows},(key,names,[r['node'] for r in rows])
    crc=[0,0]
    for src in sorted({r['source'] for r in levels[0]}):
        buf=(runtime/('fleet_'+key+('_turn' if src else '')+'.mesh')).read_bytes()
        crc[src]=zlib.crc32(buf)
        assert struct.unpack_from('<4sII',buf)==(b'PNM2',0,3)
        pos=12
        for lod,rows in enumerate(levels):
            n,t=struct.unpack_from('<II',buf,pos)
            pos+=8
            xyz=np.frombuffer(buf,'<f4',n*12,pos).reshape(n,12)[:,:3]
            pos+=48*n
            tri=np.frombuffer(buf,'<u4',t*3,pos).reshape(t,3)
            pos+=12*t
            v=f=0
            for r in rows:
                if src!=r['source']:continue
                r['range']=[v,r['verts'],f,r['tris']]
                pp=xyz[v:v+r['verts']]
                ff=tri[f:f+r['tris']]
                assert len(pp) and len(ff) and ff.min()>=v and ff.max()<v+r['verts'],(key,lod,r['node'],v,f)
                assert np.allclose(np.r_[pp.min(0),pp.max(0)],r['bounds'],atol=.0001),(key,lod,r['node'])
                v+=r['verts']
                f+=r['tris']
            assert v==n and f==t,(key,v,n,f,t)
        assert pos==len(buf)
    data=bytearray(struct.pack('<4sIII',b'RIG1',*crc,len(names)))
    for name in names:
        row=table[name]
        data+=struct.pack('<4i4f',row['kind'],row['source'],row['axis'],names.index(name),*row['pivot'],row['radius'])
        for rows in levels:
            r=next(q for q in rows if q['node']==name)
            data+=struct.pack('<4I',*r['range'])
    dest.mkdir(exist_ok=True,parents=True)
    (dest/('fleet_'+key+'.motion')).write_bytes(data)
    print('INDEX',key,len(names),flush=True)
    return [table[name] for name in names]
