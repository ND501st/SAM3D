"""Check matched photo projections, old/revised artwork and UE gallery bindings."""
from pathlib import Path
import json
import numpy as np
from PIL import Image
home=Path(__file__).resolve().parents[1]/'out/Fleet'
root=home/'Portraits'
def load(p):return json.loads(p.read_text(encoding='utf8'))
poses=load(root/'cameras.json')
current=load(home/'Detail/frames.json')
previous=load(root/'Before/frames.json')
entries={v['id']:v for v in load(home/'audit.json')}
for key in ('t72','t64','sk105','m1','m60a3','leopard1','leopard2','t55','t55_rebels','bmp1','bmp1_warsaw_pact','bmp2','marder','m113','saurer_4k4f','btr70','m3','btr60','m2','btr60_rebels'):
    views=[(tag,v) for tag,v in poses.items() if v['id']==('btr60' if key=='btr60_rebels' else key)]
    assert entries[key]['shapeStudy']=='Portraits/index.html#'+key
    assert len({v['url'] for _,v in views})==len(views)>=2
    directions=[]
    for tag,v in views:
        world=np.array(v['camera'])
        xyz=np.array(v['points'])
        rel=(xyz[:,:3]*.001-world[:3,3])@world[:3,:3]
        assert (rel[:,2]<0).all() and np.isclose(np.linalg.det(world[:3,:3]),1)
        uv=rel[:,:2]/rel[:,2:]*[-v['focal'],v['focal']]+np.array(v['size'])/2
        assert np.isclose(np.sqrt(((uv-xyz[:,3:])**2).sum(1).mean()),v['rms'])
        directions.append(world[:2,3]/np.linalg.norm(world[:2,3]))
        with Image.open(root/('new-'+tag+'.png')) as a:
            assert a.size==tuple(v['size']) and a.getchannel('A').getextrema()==(0,255)
            if v['source'].startswith(('studies/','profiles/','lines/')):
                with Image.open(root/('old-'+tag+'.png')) as b:
                    assert b.size==a.size and b.getchannel('A').getextrema()==(0,255)
                    assert np.count_nonzero(np.asarray(a)[:,:,3]!=np.asarray(b)[:,:,3])>500
    d=np.stack(directions)
    spread=np.degrees(np.arccos(np.clip((d@d.T).min(),-1,1)))
    assert spread>35,key
    for old,new in zip(previous[key],current[key],strict=True):
        with Image.open(root/'Before'/old) as a,Image.open(home/'Detail'/new) as b:
            assert a.size==b.size==(1600,900)
            delta=np.abs(np.asarray(a.convert('RGB'),dtype='i')-np.asarray(b.convert('RGB'),dtype='i'))
            assert np.count_nonzero(delta.max(axis=2)>4)>400,key
    print(key,len(views),'angles',round(spread),'degree spread')
