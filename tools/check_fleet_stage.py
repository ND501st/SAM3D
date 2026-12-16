"""Audit display subsets against the complete buffers, including each hidden triangle run and loop seam."""
from pathlib import Path
import struct,zlib,json,sys
import numpy as np
root=Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).resolve().parents[1]
path=root/'build/placement/runtime'
summary={}
for file in sorted(path.glob("fleet_*.stage")):
    key=file.stem[6:]
    data=file.read_bytes()
    meta=file.with_suffix('.motion').read_bytes()
    magic,digest,count,check=struct.unpack_from('<4sIII',data)
    assert magic==b'STG1' and zlib.crc32(meta)==digest and zlib.crc32(data[16:])==check
    raw=file.with_suffix('.mesh').read_bytes()
    assert zlib.crc32(raw)==struct.unpack_from('<I',meta,4)[0]
    ptr=12
    source=[]
    for i in range(3):
        n,t=struct.unpack_from('<II',raw,ptr)
        ptr+=8
        xyz=np.frombuffer(raw,'<f4',n*12,ptr).reshape(-1,12)[:,:3]
        ptr+=48*n
        tris=np.frombuffer(raw,'<u4',3*t,ptr).reshape(-1,3)
        ptr+=12*t
        source.append((xyz,tris))
    assert ptr==len(raw)
    at=16
    last={}
    links=belts=props=0
    for j in range(count):
        kind,parent,x,y,z,num=struct.unpack_from('<ii3fi',data,at)
        assert kind in (4,5)
        at+=24
        for lod,(xyz,tris) in enumerate(source):
            i,n,k,t,a,b=struct.unpack_from('<6I',data,at)
            at+=24
            first,vertices,offset,total=struct.unpack_from('<4I',meta,16+80*parent+32+16*lod)
            assert first<=i<i+n<=first+vertices and offset+a<=k<k+t<=offset+a+b<=offset+total,(key,j,lod)
            assert a>=last.get((parent,lod),0) and b<total,(key,j,lod)
            last[parent,lod]=a+b
            assert tris[k:k+t].min()>=i and tris[k:k+t].max()<i+n,(key,j,lod)
            assert np.isfinite(xyz[i:i+n]).all()
            if kind==5:assert b==t
            if not lod:
                span=np.ptp(xyz[i:i+n],axis=0)
                assert span.min()>.01
        if kind==4:
            knots=np.frombuffer(data,'<f4',num*3,at).reshape(-1,3)
            at+=num*12
            lengths=np.linalg.norm(np.roll(knots,-1,axis=0)-knots,axis=1)
            assert 8<num<512 and lengths.min()>.87*lengths.max() and np.ptp(knots[:,1])<1e-5
            assert span[0]<lengths.max()*1.55 and span[2]<.2,(key,span)
            belts+=1
            links+=num
        else:
            assert num==0
            props+=1
    assert at==len(data) and belts in (0,2)
    summary[key]=dict(links=links,belts=belts,props=props)
assert len(summary)==70
for k in ('links','belts','props'):
    print(k,sum(x[k] for x in summary.values()),'across',sum(x[k]>0 for x in summary.values()))
print({k:d['props'] for k,d in summary.items() if d['props']})
report=Path(__file__).resolve().parents[1]/'out/Fleet/Studio/stage.json'
report.parent.mkdir(parents=True,exist_ok=True)
report.write_text(json.dumps(summary,indent=2))
