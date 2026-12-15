"""Check pixels, normal lengths, boundary continuity and shape connections."""
from build import *
from hashlib import sha256
from collections import Counter

def read(path):
    with Image.open(ART/path) as im:return np.array(im)
def seam(im,axis):
    v=tone(im)
    inner=np.abs(np.diff(v,axis=axis)).mean()
    if inner==0:return 0
    return float(np.abs(np.take(v,0,axis)-np.take(v,-1,axis)).mean()/inner)
def edges(v):
    return dict(N=v[0],S=v[-1],E=v[:,-1],W=v[:,0])
def validate():
    cat=json.loads((ART/'catalogue.json').read_text())['materials']
    assert [m['id'] for m in cat]==KEYS
    assert Counter(m['group'] for m in cat)==dict(zip(GROUPS,[12,14,20,26]))
    hashes=set()
    stats=[]
    joins=0
    refs={}
    for m in cat:
        name=m['id']
        w,h=m['pixels']
        tested={}
        for kind,path in m['maps'].items():
            v=read(path)
            assert v.shape[:2]==(h,w),(path,v.shape)
            if kind=='Height':
                assert v.dtype==np.uint16 and 0<v.min()<v.max()<65535,path
            else:assert v.dtype==np.uint8 and v.shape[2] in (3,4)
            if kind=='NormalGL':
                n=tone(v)/127.5-1.
                assert n[:,:,2].min()>0 and np.allclose(np.linalg.norm(n,axis=-1),1,atol=.0071),name
            if kind=='BaseColor':
                sig=sha256(v.tobytes()).hexdigest()
                assert sig not in hashes
                hashes.add(sig)
                if v.shape[2]==4:
                    a=v[:,:,3]
                    assert a.min()==0 and a.max()>30
                    if m['group']=='features':
                        if m['repeat']=='none':assert max(x.max() for x in edges(a).values())==0,name
                        else:assert max(a[0].max(),a[-1].max())==0,name
            if m['repeat']!='none' and kind!='Masks':
                for axis in ([0,1] if m['repeat']=='UV' else [1]):
                    stats.append((seam(v,axis),name,kind,axis))
            if m['group']=='shapes' and kind in ('BaseColor','Masks','Height'):
                template='path_straight' if name.startswith('path_') else 'straight'
                if name==template:refs[template,kind]=v[0].copy()
                for side,edge in edges(v).items():
                    want=np.zeros(1024,dtype='uint8')
                    for s,q in m['ports']:
                        if side!=s:continue
                        ref=refs[template,kind]
                        centre=512+round(q*512)
                        span=165
                        actual=edge[centre-span:centre+span]
                        ideal=ref[512-span:512+span]
                        if kind=='BaseColor':
                            want[centre-span:centre+span]=ideal[:,3]
                            joins+=1
                        assert np.max(abs(tone(actual)-tone(ideal)))<=1,(name,side,kind)
                    if kind=='BaseColor':assert np.array_equal(edge[:,3],want),(name,side)
        assert (ART/m['preview']).is_file()
    print('Verified',len(hashes),'unique materials and',joins,'connectors.')
    print('Largest edge ratios',sorted(stats,reverse=True)[:9])
    legacy=read('compatibility/T_MapRibbon.png')
    assert legacy.shape==(128,1024,4)
    assert np.array_equal(legacy[:,:,2:],quant(map_textures.ribbon())[:,:,2:])
    for i in range(4):
        c=legacy[:,:,i]
        assert abs(c.mean()/255-.5)<.05 and c.std()/255>.05 and seam(c,1)<1.5
    print('Legacy map passed. Rail and water channels match the original.')
    assert max(stats)[0]<1.5, max(stats)
    return stats
if __name__=='__main__':validate()
