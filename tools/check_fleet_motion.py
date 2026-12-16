"""Cross-check every display node, PNM range map, GLB loop and optional paired Unreal render."""
from pathlib import Path
import struct, json, zlib, sys, hashlib, re
import numpy as np
from PIL import Image

root=Path(__file__).resolve().parents[1]
source=Path(sys.argv[1]) if len(sys.argv)>1 else root
folder=source/'out/Fleet'
runtime=source/'build/placement/runtime'
dest=root/('out/Fleet/Studio' if '--studio' in sys.argv else 'out/Fleet/Motion')
rows=json.loads((folder/'audit.json').read_text(encoding='utf8'))
index=json.loads((root/'out/Fleet/motion-index.json').read_text(encoding='utf8'))
assert len(rows)==70 and {r['id'] for r in rows}==set(index)
def inspect(key):
    with (folder/(key+'.glb')).open('rb') as glb:
        magic,version,size,n,tag=struct.unpack('<4sIII4s',glb.read(20))
        assert magic==b'glTF' and version==2 and tag==b'JSON'
        doc=json.loads(glb.read(n))
        glb.read(8)
        data=glb.read()
    def arr(i,d):
        a=doc['accessors'][i]
        b=doc['bufferViews'][a['bufferView']]
        o=b.get('byteOffset',0)+a.get('byteOffset',0)
        assert a['componentType']==5126 and b.get('byteStride',4*d)==4*d
        return np.frombuffer(data,'<f4',a['count']*d,o).reshape(-1,d).astype('d')
    parts=index[key]
    parts_by_name={p['node']:p for p in parts if p['kind']}
    anim,=doc['animations']
    names=set()
    if key=='pu12m':
        spans=[]
        for ch in anim['channels']:
            if ch['target']['path']!='translation':continue
            name=doc['nodes'][ch['target']['node']]['name']
            if not name.startswith('Lift_'):continue
            poses=arr(anim['samplers'][ch['sampler']]['output'],3)
            assert len(poses)==121 and np.allclose(poses[0],poses[-1]) and np.allclose(poses[:,[0,2]],poses[0,[0,2]])
            assert np.diff(poses[:56,1]).min()>-1.e-4 and np.diff(poses[65:,1]).max()<1.e-4
            spans.append(poses[55,1]-poses[0,1])
        assert len(spans)==8 and min(spans)>0 and max(spans)>12,spans
        print('Mast sections',len(spans),'rise, hold, descend, close')
    for ch in anim['channels']:
        if ch['target']['path']!='rotation':continue
        target=doc['nodes'][ch['target']['node']]
        name=target['name']
        assert name not in names,(key,name)
        names.add(name)
        r=parts_by_name[name]
        x,y,z=r['pivot']
        assert np.allclose(target.get('translation',[0,0,0]),[x,z,y],atol=2e-5),(key,name)
        sample=anim['samplers'][ch['sampler']]
        t=arr(sample['input'],1).ravel()
        q=arr(sample['output'],4)
        assert len(q)==len(t)==121 and np.allclose(t-t[0],np.arange(121)/24,atol=1e-5),(key,name)
        assert np.allclose(np.linalg.norm(q,axis=1),1,atol=2e-5) and abs(q[0]@q[-1])>.99999
        if r['kind'] in (1,2):
            axis=2 if r['kind']==1 else 1
            assert abs(np.delete(q[:,:3],axis,axis=1)).max()<1e-4
            steps=2*np.arccos(np.clip(abs((q[1:]*q[:-1]).sum(1)),0,1))
            assert np.allclose(steps,np.pi/60,atol=.0001),(key,name)
            assert abs(q[0]@q[60])<.0001
        else:assert abs(q[30]@q[90])<.99,(key,name)
    assert names==set(parts_by_name)
    base=runtime/('fleet_'+key)
    binary=base.with_suffix('.motion').read_bytes()
    magic,crc,secondary,count=struct.unpack_from('<4sIII',binary)
    assert magic==b'RIG1' and count==len(parts) and len(binary)==16+80*count
    for source_id,hashcode in enumerate((crc,secondary)):
        if source_id and not hashcode:continue
        path=runtime/(base.name+('_turn' if source_id else '')+'.mesh')
        mesh=path.read_bytes()
        assert zlib.crc32(mesh)==hashcode
        pos=12
        for level in range(3):
            v,t=struct.unpack_from('<II',mesh,pos)
            pos+=8
            tris=np.frombuffer(mesh,'<u4',t*3,pos+48*v).reshape(-1,3)
            pos+=48*v+12*t
            ranges=[]
            for j,p in enumerate(parts):
                start=16+j*80
                kind,src,axis,idx=struct.unpack_from('<4i',binary,start)
                assert (kind,src,axis,idx)==(p['kind'],p['source'],p['axis'],j)
                if src!=source_id:continue
                a,n,b,m=struct.unpack_from('<4I',binary,start+32+16*level)
                assert n and m and tris[b:b+m].min()>=a and tris[b:b+m].max()<a+n
                ranges.append((a,n,b,m))
            x=y=0
            for a,n,b,m in sorted(ranges):
                assert (a,b)==(x,y)
                x+=n
                y+=m
            assert (x,y)==(v,t)
        assert pos==len(mesh)
    return [sum(j['kind']==kind for j in parts) for kind in (1,2,3)]

def check():
    log=dest/'motion-ue.log'
    engine=log.exists()
    if engine:
        text=log.read_text(encoding='utf8',errors='replace')
        assert 'Model gallery: done' in text
        if '--studio' in sys.argv:
            stage=json.loads((dest/'stage.json').read_text())
            measured=re.findall(r'FleetStage (\S+) links=(\d+) props=(\d+) errors=(\d+)',text)
            assert len(measured)==70 and set(k for k,*_ in measured)==set(stage)
            for k,l,n,e in measured:
                assert [int(l),int(n),int(e)]==[stage[k]['links'],stage[k]['props'],0],(k,l,n,e)
    items=[]
    hashes=set()
    for row in rows:
        k=row['id']
        counts=inspect(k)
        item=dict(id=k,name=row['name'],wheels=counts[0],turn=counts[1],sweep=counts[2])
        if engine:
            result=re.findall('LogSAM3D: FleetMotion '+re.escape(k)+r' wheels=(\d+) loops=(\d+) sweeps=(\d+) errors=(\d+)',text)
            assert len(result)==1 and list(map(int,result[0]))==counts+[0],(k,result,counts)
            match=re.findall(r'LogSAM3D: FleetReview (\d+) '+re.escape(k)+r' (\S+) M_FieldFinish',text)
            assert len(match)==1 and match[0][1].startswith('SM_Pannonia_fleet_'),(k,match)
            pixels=[]
            item['views']=[]
            for i in range(2):
                file='UE/gallery_%02d.png'%(int(match[0][0])+i)
                item['views'].append(file)
                with Image.open(dest/file) as image:
                    assert image.size==(1280,720)
                    p=np.asarray(image.convert('RGB'))
                    assert p.std()>4
                    pixels.append(p.astype('i2'))
                    hashes.add(hashlib.sha256(p.tobytes()).digest())
            item['delta']=int((abs(pixels[1]-pixels[0]).max(2)>7).sum())
            assert item['delta']>25,(k,item['delta'])
        items.append(item)
    if engine:assert len(hashes)==140
    print(len(items),'models',sum(r['wheels']>0 for r in items),'rolling',sum(r['wheels'] for r in items),'wheel nodes',
          sum(r['turn'] for r in items),'full turns',sum(r['sweep'] for r in items),'sweeps',len(hashes),'UE images')
    (dest/('verified.json' if engine else 'clips.json')).write_text(json.dumps(items,indent=1),encoding='utf8')
if __name__=='__main__':check()
