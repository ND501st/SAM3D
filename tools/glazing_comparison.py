"""Create the offline revision review from verified studio and engine pairs."""
import json,sys,base64
from html import escape as esc
from pathlib import Path
from PIL import Image
import numpy as np
root=Path(__file__).resolve().parents[1]
home=root/'out/Fleet'
d=home/'Glazing'
photos=Path(sys.argv[1])
def load(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))
items={x['id']:x for x in load(home/'audit.json')}
previous=load(d/'Before/frames.json')
current=load(home/'Detail/frames.json')

views=load(d/'cameras.json')
assert len(views)==37 and len(previous)==7
assert set(previous)=={r['id'] for r in views.values()}
notes=['# Pannonia exterior studies, pass 23','','Photographs are unmodified Wikimedia Commons previews, used for the OSA exterior study. The source links credit the photographers. Other entries show original decorative artwork. Geometry is original.','']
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
assert len({r['url'] for r in views.values() if 'url' in r})==5
for index,key in enumerate(previous):
    label=esc(items[key]['name'])
    poses=[(t,r) for t,r in views.items() if r['id']==key]
    assert len(poses)>=2
    group=['OSA exterior','Painted miniature','Painted miniature','Painted miniature','Transport','Transport','Transport'][index]
    assert len(poses)==(13 if index==0 else 4)
    options+=f'<option value="{key}">{index+1:02} / {label}</option>'
    notes+=['## '+key,'']
    if not index:
        explanation='The first pair follows the annotated viewpoint. The next pair shows the side glass. Turn on Guides to compare both roof outlines and the previous glass edge. The photo perspective is approximate.'
        order=[12,5,2,0,1,6,7,3,4,8,9,10,11]
        poses=[poses[j] for j in order]
        notes+=['Roof review based on a user-supplied marked photo. The supplied image stays local. Additional cab reference from the [Opisy Broni museum walk-around](https://opisybroni.pl/9k33-osa/) including IMG_3785, IMG_3788 and IMG_3790 through IMG_3793. These images are excluded from the gallery.','']
    else:
        other=key.replace('launcher','transloader') if index<4 else key.replace('transloader','launcher')
        explanation=f'Painted scenery miniature with raised graphics, graded edges and worn finish. <a href="#{other}">See the companion asset</a>.'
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
        if key=='osa_9a33':
            caption=['Marked viewpoint','Side glass','Cab','Front quarter','Profile','Opposite window','Bow','Front','Rear','Upper finish','Paint detail','Rear quarter','Overview'][idx]
        else: caption=['Front quarter','Rear quarter','Finish','Opposite detail'][idx]
        verify(d/('old-'+t+'.png'),d/('new-'+t+'.png'),True)
        overlay=''
        if not index and idx==0:
            overlay='<svg viewBox="0 0 1144 752"><path d="M540 327L610 302L674 296L755 304L776 318L778 356L713 354L630 335Z M787 278L859 282L959 301L1016 312L1046 339L1058 380L1056 400L918 391L787 374Z"/></svg>'
        if not index and idx==1:
            shapes=load(d/'windows.json')
            edge=' '.join(str(x)+','+str(y) for x,y in shapes['previous'])
            overlay=f'<svg viewBox="0 0 1080 675"><polygon points="{edge}"/></svg>'
        size=' matched' if not idx and not index else ''
        def proof(prefix,title,kind):
            return cell(prefix+t+'.png',title+' · '+caption,kind).replace('</a>',overlay+'</a>')
        body+=f'<div class="pair studio{size}">'+ref+proof('old-','Previous','prior')+proof('new-','Revised','')+'</div>'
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
out=(root/'tools/glazing_comparison.html').read_text(encoding='utf8').replace('__OPTIONS__',options).replace('__CONTENT__',body)
(d/'index.html').write_text(out,encoding='utf8')
(root/'docs/scenery/GLAZING_SOURCES.md').write_text('\n'.join(notes),encoding='utf8')
print(len(previous),'assets,',len(views),'studio pairs,',sum('source' in r for r in views.values()),'photo slots, 14 UE pairs')
