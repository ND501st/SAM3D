"""Create the offline revision review from verified studio and engine pairs."""
import json,sys,base64
from html import escape as esc
from pathlib import Path
from PIL import Image
import numpy as np
root=Path(__file__).resolve().parents[1]
home=root/'out/Fleet'
d=home/'Crests'
photos=Path(sys.argv[1])
def load(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))
items={x['id']:x for x in load(home/'audit.json')}
previous=load(d/'Before/frames.json')
current=load(home/'Detail/frames.json')
models=load(root/'tools/traces/exhibit_previews.json')
studio=load(d/'exhibit.json')
portraits={t:r for t,r in load(home/'Portraits/cameras.json').items() if r['source'].startswith('lines/')}
views={**portraits,**studio}
assert len(views)==63 and len(models)==22 and len(previous)==30
assert set(previous)=={r['id'] for r in views.values()}
(d/'cameras.json').write_text(json.dumps(views,indent=2),encoding='utf8')
notes=['# Pannonia exterior review','','Photographs are unmodified Wikimedia Commons previews. Select each credit to open its source. Model links point to secondary visual references. Geometry is original.','']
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
for index,key in enumerate(previous):
    label=esc(items[key]['name'])
    poses=[(t,r) for t,r in views.items() if r['id']==key]
    assert len(poses)>=2
    group='Upper contours' if poses[0][0] in portraits else 'Vehicle bodies' if key in models else 'Covered props'
    options+=f'<option value="{key}">{index+1:02} / {label}</option>'
    notes+=['## '+key,'']
    explanation='Reused photo cameras. The fit numbers describe the original landmark alignment.' if group=='Upper contours' else 'Approximate camera angles. Both renders share a frame. Photos have their original crop.' if key in models else 'Original covered scenery. Two studio angles, with no photo alignment.'
    if key=='dummy_osa':explanation='Fictional prop. The photos show the vehicle used as a body reference. Angles are approximate.'
    if key in ('mlrs','m110'):explanation+=' The pose differs between views.'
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
            if l!='PD':
                licenceurl='https://creativecommons.org/'+('publicdomain/' if l.startswith('zero') else 'licenses/')+l+'/'
                license=f'<a href="{licenceurl}">CC {l.replace("/"," ").upper()}</a>'
            fit=(' · '+('loose ' if r['rms']>20 else '')+str(r['rms'])+' px RMS') if 'rms' in r else ''
            ref=f'<figure><a href="{url}" target="_blank"><img src="data:image/jpeg;base64,{data}" alt="Photo {idx+1}"></a><figcaption><a href="{url}">{c}</a> · {license}{fit}</figcaption></figure>'
            notes.append(f"- [{r['credit']}]({r['url']}) · {l}")
        verify(d/('old-'+t+'.png'),d/('new-'+t+'.png'),True)
        body+='<div class="pair studio">'+ref+cell('old-'+t+'.png','Previous · '+str(idx+1),'prior')+cell('new-'+t+'.png','Revised · '+str(idx+1))+'</div>'
    if key in models:
        links=[]
        for artist,url in models[key]:
            links.append(f'<a href="{esc(url)}">{esc(artist)}</a>')
            notes.append(f'- [Model preview by {artist}]({url})')
        body+='<p>Additional model reference &nbsp; '+' · '.join(links)+'</p>'
    else:notes.append('Studio and engine comparisons only.')
    notes.append('')
    for j,(old,new) in enumerate(zip(previous[key],current[key],strict=True)):
        verify(d/'Before'/old,home/'Detail'/new)
        title='Unreal · '+('overview' if j==0 else 'close-up')
        body+='<div class="pair engine">'+cell('Before/'+old,title+' · previous','prior')+cell('../Detail/'+new,title+' · revised')+'</div>'
    body+='</article>'
out=(root/'tools/exhibit_comparison.html').read_text(encoding='utf8').replace('__OPTIONS__',options).replace('__CONTENT__',body)
(d/'index.html').write_text(out,encoding='utf8')
(root/'docs/scenery/CREST_SOURCES.md').write_text('\n'.join(notes),encoding='utf8')
print(len(previous),'assets,',len(views),'studio pairs,',sum('source' in r for r in views.values()),'photos, 60 UE pairs')
