"""Optional visual subgroups. Ranges refer to original PNM2 triangle and corner order."""
import struct,zlib
import numpy as np

def reset(lod):
    global levels, marks
    if not lod:levels=[]
    marks=[]
    levels.append(marks)

def mark(g,name='Rack'):
    if name in g.parts:return len(g.parts[name][1])

def record(g,start,name='Rack',sample=None,path=None):
    if start is None:return
    end=mark(g,name)
    assert end>start,(g.key,name)
    marks.append((name,start,end,sample or (start,end),path or []))

def write(dest,key,rows):
    names=[r['node'] for r in sorted(rows[0],key=lambda r:r['kind'])]
    assert len(set(map(len,levels)))==1,key
    blob=bytearray()
    for group in zip(*levels):
        name,_,_,_,path=group[0]
        assert all(q[0]==name for q in group)
        pivot=None
        ranges=[]
        for i,(_,a,b,(u,v),_) in enumerate(group):
            r=next(p for p in rows[i] if p['node']==name)
            counts,faces,points=lookups[i][name]
            fv,_,ft,total=r['range']
            first=counts[u]
            last=counts[v]
            assert 0<=a<=u<v<=b and counts[b][1]-counts[a][1]<total
            ranges.extend([fv+first[0],last[0]-first[0],ft+first[1],last[1]-first[1],
                           counts[a][1],counts[b][1]-counts[a][1]])
            if i==0:
                vertices=points[np.fromiter((j for f in faces[u:v] for j in f),int)]*[1,-1,1]
                pivot=(vertices.max(0)+vertices.min(0))/2
                if path:
                    pivot=(np.array(path[u_index(path)])+path[u_index(path)+1])*.5
                    assert np.linalg.norm(vertices.mean(0)-pivot)<.45,(key,pivot,vertices.mean(0))
        blob+=struct.pack('<ii3fi18I',4 if path else 5,names.index(name),*pivot,len(path),*ranges)
        if path:blob+=np.array(path,dtype='<f4').tobytes()
    stem=dest/('fleet_'+key)
    digest=zlib.crc32(stem.with_suffix('.motion').read_bytes())
    stem.with_suffix('.stage').write_bytes(struct.pack('<4sIII',b'STG1',digest,len(levels[0]),zlib.crc32(blob))+blob)

def u_index(path):
    return (len(path)-4)//2*2

def capture(parts):
    global lookups
    if len(levels)==1:lookups=[]
    scope={}
    for name in {s[0] for s in marks}:
        points,faces=parts[name][:2]
        lengths=np.fromiter(map(len,faces),int)
        offsets=np.cumsum(np.column_stack((lengths,lengths-2)),axis=0)
        scope[name]=(np.vstack(([0,0],offsets)),faces,np.array(points))
    lookups.append(scope)
