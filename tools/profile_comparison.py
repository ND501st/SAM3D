"""Create the offline revision review from verified studio and engine pairs."""
import json,sys,base64
from html import escape as esc
from pathlib import Path
from PIL import Image
import numpy as np
from profile_overlays import photo_guide,silhouette
root=Path(__file__).resolve().parents[1]
home=root/'out/Fleet'
d=home/'Profile'
photos=Path(sys.argv[1])
def load(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))
items={x['id']:x for x in load(home/'audit.json')}
previous=load(d/'Before/frames.json')
current=load(home/'Detail/frames.json')

views=load(d/'cameras.json')
assert len(views)==46 and len(previous)==7
assert set(previous)=={r['id'] for r in views.values()}
notes=['# Pannonia exterior studies, pass 24','','Photographs are unmodified Wikimedia Commons previews, used for the OSA exterior study. The source links credit the photographers. Other entries show original decorative artwork. Geometry is original.','']
def verify(a,b,studio=False):
    with Image.open(a) as i,Image.open(b) as j:
        assert i.size==j.size,(a,b)
        if studio:
            for k in (i,j):assert k.getchannel('A').getextrema()==(0,255),a
        else:assert i.size==(1600,900)
        change=np.abs(np.array(i,dtype=np.int16)-np.array(j,dtype=np.int16))
        assert (change.max(2)>3).sum()>100,(a,b)
def cell(src,label,kind=''):
    return f'<figure class="{kind} art"><a href="{src}" target="_blank"><img alt="{label}" src="{src}"></a><figcaption>{label}</figcaption></figure>'
options=body=''
assert len({r['url'] for r in views.values() if 'url' in r})==5
for index,key in enumerate(previous):
    label=esc(items[key]['name'])
    poses=[(t,r) for t,r in views.items() if r['id']==key]
    assert len(poses)>=2
    group=['OSA exterior','Painted miniature','Painted miniature','Painted miniature','Transport','Transport','Transport'][index]
    assert len(poses)==(16 if index==0 else 5)
    options+=f'<option value="{key}">{index+1:02} / {label}</option>'
    notes+=['## '+key,'']
    if not index:
        explanation='The side panels extended too far toward the front wheel. Compare the new strip of open deck behind the cab and the position of the raised panels over the middle wheel. The upper assembly faces the other way in the book, so the first outline follows only the body. The dotted lines pass through the wheel centres.'
        order=[13,14,15,12,5,2,0,1,6,7,3,4,8,9,10,11]
        poses=[poses[j] for j in order]
        notes+=['Jan Horák and František Kořán, *SA-8 Gecko in Detail*, WWP G061, printed page 9, upper photo by Fanis Boskos. Only the hand-drawn body contour is included. The scan and the supplied marked photograph stay local.','',
                '[Vehicle handbook, table 5.5](https://www.compancommand.com/tecnica/Avtomobil/Spravochn_Ofic_Avtoslujb.pdf#page=36) and [Trucksplanet](https://www.trucksplanet.com/catalog/model.php?id=2220) were consulted for carrier proportions.','']
    else:
        other=key.replace('launcher','transloader') if index<4 else key.replace('transloader','launcher')
        poses=poses[-1:]+poses[:-1]
        text={'s75':'Cool grey paint, thin seams and clipped edges','s125':'Paler castings with a worn vermilion band and folded highlights','kub':'A longer ivory highlight, muted green paint and flatter relief'}[key.split('_')[0]]
        explanation=f'{text}. The orange line follows the previous artwork. <a href="#{other}">See the companion asset</a>.'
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
            caption=['Book profile · fixed body','1982 · cropped side','Studio · previous outline','Marked viewpoint','Side glass','Cab','Front quarter','Profile','Opposite window','Bow','Front','Rear','Upper finish','Paint detail','Rear quarter','Overview'][idx]
        else: caption=['Studio · previous outline','Front quarter','Rear quarter','Finish','Opposite detail'][idx]
        verify(d/('old-'+t+'.png'),d/('new-'+t+'.png'),True)
        num=int(t.rsplit('-',1)[-1])
        overlay=photo_guide(num) if not index else ''
        if (not index and num==16) or (index and num==5):
            overlay=silhouette(d/('old-'+t+'.png'))
        size={14:' book',15:' period',13:' matched'}.get(num,'') if not index else ''
        if not index and num==15:
            ref=ref.replace('</a><figcaption>',overlay+'</a><figcaption>')
        if not index and num in (14,15):
            results=load(d/'registration.json')
            prior,now=(results[k]['views'][str(num)]['mae'] for k in ('previous','revised'))
            title='WWP G061 · page 9' if num==14 else '1982 · period photograph'
            body+=f'<p class="metric studio">{title} &nbsp; / &nbsp; Mean error at panel ends &nbsp; <strong>{prior:g} → {now:g} px</strong></p>'
        if not index and num==15:
            body+='<label class="blend studio">Photo overlay on revised model <input id="mix" type="range" min="0" max="100" value="0"><output id="percent" for="mix">0%</output></label>'
        def proof(prefix,title,kind):
            return cell(prefix+t+'.png',title+' · '+caption,kind).replace('</a>',overlay+'</a>')
        body+=f'<div class="pair studio{size}">'+ref+proof('old-','Previous','prior')+proof('new-','Revised','')+'</div>'
    with Image.open(d/('clay-'+key+'.png')) as clay:
        assert clay.size==(1008,630) and clay.getchannel('A').getextrema()==(0,255)
    body+='<div class="pair clay studio">'+cell('clay-'+key+'.png','Unpainted geometry')+cell('../'+key+'.png','Studio finish')+'</div>'
    if index:
        import urllib.parse
        names=load(photos/'Crests20/photos.json')
        group={'s75':[42,43,44],'s125':[39,40,41],'kub':[6,7,8]}[key.split('_')[0]]
        notes.append('Colour and visual mass studies. The comparison traces come from the prior game art.')
        for j in group:notes.append('- [Museum photograph '+str(j)+'](https://commons.wikimedia.org/wiki/File:'+urllib.parse.quote(names[j])+')')
    notes.append('')
    for j,(old,new) in enumerate(zip(previous[key],current[key],strict=True)):
        verify(d/'Before'/old,home/'Detail'/new)
        title='Unreal · '+('overview' if j==0 else 'close-up')
        body+='<div class="pair engine">'+cell('Before/'+old,title+' · previous','prior')+cell('../Detail/'+new,title+' · revised')+'</div>'
    body+='</article>'
out=(root/'tools/profile_comparison.html').read_text(encoding='utf8').replace('__OPTIONS__',options).replace('__CONTENT__',body)
(d/'index.html').write_text(out,encoding='utf8')
(root/'docs/scenery/PROFILE_SOURCES.md').write_text('\n'.join(notes),encoding='utf8')
print(len(previous),'assets,',len(views),'studio pairs,',sum('source' in r for r in views.values()),'photo slots, 14 UE pairs')
