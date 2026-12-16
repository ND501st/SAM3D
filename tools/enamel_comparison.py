"""Create the offline revision review from verified studio and engine pairs."""
import json,sys,base64
from html import escape as esc
from pathlib import Path
from PIL import Image
import numpy as np
root=Path(__file__).resolve().parents[1]
home=root/'out/Fleet'
d=home/'Enamel'
photos=Path(sys.argv[1])
def load(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))
items={x['id']:x for x in load(home/'audit.json')}
previous=load(d/'Before/frames.json')
current=load(home/'Detail/frames.json')

views=load(d/'cameras.json')
assert len(views)==34 and len(previous)==9
assert set(previous)=={r['id'] for r in views.values()}
notes=['# Pannonia exterior studies, pass 22','','Photographs are unmodified Wikimedia Commons previews, used for the OSA exterior study. The source links credit the photographers. Other entries show original decorative artwork. Geometry is original.','']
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
assert len({r['url'] for r in views.values() if 'url' in r})==6
for index,key in enumerate(previous):
    label=esc(items[key]['name'])
    poses=[(t,r) for t,r in views.items() if r['id']==key]
    assert len(poses)>=2
    group=['OSA exterior','Shared upper','Shared upper','Painted miniature','Painted miniature','Painted miniature','Transport','Transport','Transport'][index]
    assert len(poses)==(10 if index==0 else 3)
    options+=f'<option value="{key}">{index+1:02} / {label}</option>'
    notes+=['## '+key,'']
    if index==0:
        explanation='Six saved photographs, a rear view and three detail crops. The studio pairs share a camera. Photo framing and poses are approximate.'
    elif index<3:
        other='strela10' if index==1 else 'strela1_9p31'
        explanation=f'Both bodies carry the same upper sculpture. The last pair uses a common local camera. <a href="#{other}">Compare the other hull</a>.'
    else:
        other=key.replace('launcher','transloader') if index<6 else key.replace('transloader','launcher')
        explanation=f'Painted scenery prop with an original silhouette and fictional stencils. <a href="#{other}">See the companion asset</a>.'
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
        caption='Detail' if 'focus' in r else 'View'
        if key=='osa_9a33' and idx>=7:caption=['Cab','Wheel','Roof'][idx-7]
        verify(d/('old-'+t+'.png'),d/('new-'+t+'.png'),True)
        body+='<div class="pair studio">'+ref+cell('old-'+t+'.png','Previous · '+caption+' '+str(idx+1),'prior')+cell('new-'+t+'.png','Revised · '+caption+' '+str(idx+1))+'</div>'
    with Image.open(d/('clay-'+key+'.png')) as clay:
        assert clay.size==(1008,630) and clay.getchannel('A').getextrema()==(0,255)
    body+='<div class="pair clay studio">'+cell('clay-'+key+'.png','Unpainted geometry')+cell('../'+key+'.png','Studio finish')+'</div>'
    if index:notes.append('Studio and engine comparisons only.')
    notes.append('')
    for j,(old,new) in enumerate(zip(previous[key],current[key],strict=True)):
        verify(d/'Before'/old,home/'Detail'/new)
        title='Unreal · '+('overview' if j==0 else 'close-up')
        body+='<div class="pair engine">'+cell('Before/'+old,title+' · previous','prior')+cell('../Detail/'+new,title+' · revised')+'</div>'
    body+='</article>'
out=(root/'tools/enamel_comparison.html').read_text(encoding='utf8').replace('__OPTIONS__',options).replace('__CONTENT__',body)
(d/'index.html').write_text(out,encoding='utf8')
(root/'docs/scenery/ENAMEL_SOURCES.md').write_text('\n'.join(notes),encoding='utf8')
print(len(previous),'assets,',len(views),'studio pairs,',sum('source' in r for r in views.values()),'photo slots, 18 UE pairs')
