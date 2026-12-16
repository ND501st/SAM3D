"""Create the offline revision review from verified studio and engine pairs."""
import json,sys,base64
from html import escape as esc
from pathlib import Path
from PIL import Image
import numpy as np
root=Path(__file__).resolve().parents[1]
home=root/'out/Fleet'
d=home/'Forms'
photos=Path(sys.argv[1])
def load(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))
items={x['id']:x for x in load(home/'audit.json')}
previous=load(d/'Before/frames.json')
current=load(home/'Detail/frames.json')
models=load(root/'tools/traces/form_previews.json')
views=load(d/'cameras.json')
assert len(views)==63 and len(previous)==21
assert set(previous)=={r['id'] for r in views.values()}
notes=['# Pannonia exterior studies, pass 21','','Photographs are unmodified Wikimedia Commons previews, including related vehicle bodies. Select each credit to open its source. Model links point to secondary visual references. Geometry is original.','']
def verify(a,b,studio=False):
    with Image.open(a) as i,Image.open(b) as j:
        assert i.size==j.size,(a,b)
        if studio:
            for k in (i,j):assert k.getchannel('A').getextrema()==(0,255),a
        else:assert i.size==(1600,900)
        change=np.abs(np.array(i,dtype=np.int16)-np.array(j,dtype=np.int16))
        assert (change.max(2)>3).sum()>100,(a,b)
def cell(src,label,kind=''):
    return f'<figure class="{kind}"><a href="{src}" target="_blank"><img alt="{label}" src="{src}"></a><figcaption>{label}</figcaption></figure>'
options=body=''
assert len({r['url'] for r in views.values() if 'url' in r})==49
for index,key in enumerate(previous):
    label=esc(items[key]['name'])
    poses=[(t,r) for t,r in views.items() if r['id']==key]
    assert len(poses)>=2
    group='Radar studies' if index<11 else 'Vehicle bodies' if index<17 else 'Scenery props'
    assert len(poses)==3 and len({r['yaw'] for t,r in poses})==3
    options+=f'<option value="{key}">{index+1:02} / {label}</option>'
    notes+=['## '+key,'']
    explanation='Camera angles estimated by eye. Each render pair shares a camera. Original photo crops and display poses vary.'
    if index>=17:explanation='Decorative stand-in. Three studio views and an unpainted view. No direct photographic reconstruction.'
    if key=='dummy_osa':explanation='Fictional prop. The photos show the vehicle used as a body reference.'
    if key=='son30_radar':explanation='Related museum trailer photographs only. The body and roofline are an artistic interpretation.'
    if key=='p19':explanation='One wider collection view and two closer photographs. The studio pose is fixed for comparison.'
    if key=='p14':explanation='The game keeps its existing shelter footprint. The museum photos show a different setting.'
    if key=='kub_launcher':explanation='The museum photographs include different display poses. Compare the body and the stance.'
    body+=f'<article id="{key}"><span>{index+1:02} / {group}</span><div class="bar"><h2>{label}</h2><a href="../Orbit/index.html#{key}">Explore in 3D ↗</a><a href="../{key}.glb">GLB</a><a href="../{key}.blend">Blender</a></div><p>{explanation}</p>'
    for idx,(t,r) in enumerate(poses):
        ref=''
        if 'source' in r:
            path=photos/r['source'].replace('lines/','Lines19/')
            data=base64.b64encode(path.read_bytes()).decode()
            c=esc(r['credit'])
            url=esc(r['url'],quote=True)
            l=r['lic']
            license='Public domain'
            if l=='Attribution':license='Attribution'
            elif l!='PD':
                licenceurl='https://creativecommons.org/'+('publicdomain/' if l.startswith('zero') else 'licenses/')+l+'/'
                license=f'<a href="{licenceurl}">CC {l.replace("/"," ").upper()}</a>'
            fit=(' · '+('loose ' if r['rms']>20 else '')+str(r['rms'])+' px RMS') if 'rms' in r else ''
            ref=f'<figure><a href="{url}" target="_blank"><img src="data:image/jpeg;base64,{data}" alt="Photo {idx+1}"></a><figcaption><a href="{url}">{c}</a> · {license}{fit}</figcaption></figure>'
            notes.append(f"- [{r['credit']}]({r['url']}) · {l}")
        verify(d/('old-'+t+'.png'),d/('new-'+t+'.png'),True)
        body+='<div class="pair studio">'+ref+cell('old-'+t+'.png','Previous · '+str(idx+1),'prior')+cell('new-'+t+'.png','Revised · '+str(idx+1))+'</div>'
    with Image.open(d/('clay-'+key+'.png')) as clay:
        assert clay.size==(1008,630) and clay.getchannel('A').getextrema()==(0,255)
    body+='<div class="pair clay studio">'+cell('clay-'+key+'.png','Unpainted geometry')+cell('../'+key+'.png','Studio finish')+'</div>'
    if key in models:
        links=[]
        for artist,url in models[key]:
            links.append(f'<a href="{esc(url)}">{esc(artist)}</a>')
            notes.append(f'- [Model preview by {artist}]({url})')
        body+='<p>Additional model reference &nbsp; '+' · '.join(links)+'</p>'
    elif index>=17:notes.append('Studio and engine comparisons only.')
    notes.append('')
    for j,(old,new) in enumerate(zip(previous[key],current[key],strict=True)):
        verify(d/'Before'/old,home/'Detail'/new)
        title='Unreal · '+('overview' if j==0 else 'close-up')
        body+='<div class="pair engine">'+cell('Before/'+old,title+' · previous','prior')+cell('../Detail/'+new,title+' · revised')+'</div>'
    body+='</article>'
out=(root/'tools/form_comparison.html').read_text(encoding='utf8').replace('__OPTIONS__',options).replace('__CONTENT__',body)
(d/'index.html').write_text(out,encoding='utf8')
(root/'docs/scenery/FORM_SOURCES.md').write_text('\n'.join(notes),encoding='utf8')
print(len(previous),'assets,',len(views),'studio pairs,',sum('source' in r for r in views.values()),'photo slots, 42 UE pairs')
