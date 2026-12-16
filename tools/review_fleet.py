"""Validate Pannonia fleet outputs and build a local contact sheet. Requires NumPy."""
from pathlib import Path
from html import escape
import json
import struct
import numpy as np

root=Path(__file__).resolve().parents[1]
catalogue=json.loads((root/'data/scenery/basic_models.json').read_text(encoding='utf8'))
folder=root/'out/Fleet'
runtime=root/'build/placement/runtime'
refs=json.loads((root/'docs/scenery/fleet_photos.json').read_text(encoding='utf8'))
gallery=folder/'Detail/frames.json'
frames=json.loads(gallery.read_text(encoding='utf8')) if gallery.exists() else {}
enamel=['osa_9a33', 'strela1_9p31', 'strela10', 's75_launcher', 's125_launcher', 'kub_launcher', 's75_transloader', 's125_transloader', 'kub_transloader'] if (folder/'Enamel/cameras.json').exists() else []
profile=list(json.loads((root/'tools/traces/profile_views.json').read_text(encoding='utf8'))) if (folder/'Profile/cameras.json').exists() else []
glazing=list(json.loads((root/'tools/traces/glazing_views.json').read_text(encoding='utf8'))) if (folder/'Glazing/cameras.json').exists() else []
entries=[]
field=folder/'Field'
carriers=[]
finish_only=[]
if (folder/'Carriers/index.html').exists():
    carriers=list(dict.fromkeys(v['id'] for v in json.loads((folder/'Carriers/cameras.json').read_text()).values()))
    finish_only='s125_launcher s75_launcher zu23 s60_gun ks30_gun d30 mortar_82 spg9'.split()
site=[]
if (folder/'Cabins/index.html').exists():
    site=list(dict.fromkeys(v['id'] for v in json.loads((folder/'Cabins/cameras.json').read_text()).values()))
road=[]
if (folder/'Trucks/index.html').exists():
    road=list(dict.fromkeys(v['id'] for v in json.loads((folder/'Trucks/cameras.json').read_text()).values()))
service=[]
if (field/'index.html').exists():
    service=list(dict.fromkeys(v['id'] for v in json.loads((field/'cameras.json').read_text()).values()))
def read_mesh(path):
    levels=[]
    with path.open('rb') as f:
        assert struct.unpack('<4sII',f.read(12))==(b'PNM2',0,3),path
        for index in range(3):
            n,t=struct.unpack('<II',f.read(8))
            assert 0<n<=1000000 and 0<t<=1000000
            v=np.fromfile(f,dtype='<f4',count=12*n).reshape(n,12)
            faces=np.fromfile(f,dtype='<u4',count=t*3).reshape(t,3)
            assert np.isfinite(v).all() and faces.max()<n,path
            assert np.allclose(np.linalg.norm(v[:,3:6],axis=1),1,atol=.001),path
            a,b,c=v[faces,:3].transpose(1,0,2)
            norm=np.cross(b-a,c-a)
            assert (np.sum(norm*v[faces[:,0],3:6],axis=1)>0).all(),(path,index)
            levels.append(t)
            if not index:
                bounds=[v[:,:3].min(0),v[:,:3].max(0)]
        assert not f.read(1)
    return np.array(levels),bounds

for m in catalogue['models']:
    key=m['id']
    if key in ('rail_wagon','locomotive'):
        continue
    if m['archetype'] not in ('gun','launcher','wheeled','tracked','truck','radar','motorcycle','mast') and key!='cp_tent':
        continue
    for ext in ('png','glb','blend'):
        assert (folder/(key+'.'+ext)).stat().st_size>512,key
    with (folder/(key+'.glb')).open('rb') as f:
        magic,ver,size,n,tag=struct.unpack('<4sIII4s',f.read(20))
        doc=json.loads(f.read(n))
        assert magic==b'glTF' and len(doc['animations'])==1,key
        assert len(doc['images'])>=3
        assert any('normalTexture' in mat and 'metallicRoughnessTexture' in mat.get('pbrMetallicRoughness',{}) for mat in doc['materials'])
        f.read(8)
        raw=f.read()
        def sample(i,width):
            ptr=doc['accessors'][i]
            view=doc['bufferViews'][ptr['bufferView']]
            at=view.get('byteOffset',0)+ptr.get('byteOffset',0)
            return np.frombuffer(raw,'<f4',ptr['count']*width,at).reshape(-1,width)
        anim=doc['animations'][0]
        for channel in anim['channels']:
            if channel['target']['path']!='rotation':
                continue
            sampler=anim['samplers'][channel['sampler']]
            times=sample(sampler['input'],1)
            q=sample(sampler['output'],4)
            assert abs(times[-1,0]-times[0,0]-5)<1e-5 and len(q)==121,key
            assert abs(np.dot(q[0],q[-1]))>.9999 and np.abs(q@q[0]).min()<.999,key
    count=sum(c['target']['path'] in ('rotation','translation') for c in doc['animations'][0]['channels'])
    levels,(lo,hi)=read_mesh(runtime/f'fleet_{key}.mesh')
    if m.get('antenna_rpm'):
        other,(a,b)=read_mesh(runtime/f'fleet_{key}_turn.mesh')
        lo=np.minimum(lo,a)
        hi=np.maximum(hi,b)
        levels+=other
    assert -.09<lo[2]<.09 and levels[0]>=levels[1]>=levels[2],(key,lo,levels)
    entry=dict(id=key,name=m['name'],category=m['archetype'],moving=count,
               triangles=levels.tolist(),bounds_m=np.round(hi-lo,3).tolist())
    entry.update(refs['assets'][key])
    if key in ('uaz469','ural_truck','motorcycle','atz_38') and (folder/'Study/index.html').exists():
        entry['shapeStudy']='Study/index.html#'+key
    if key in carriers:
        entry['shapeStudy']='Carriers/index.html#'+key
    if key in ('t72','t64','sk105','m1','m60a3','leopard1','leopard2','t55','t55_rebels','bmp1','bmp1_warsaw_pact','bmp2','marder','btr60','m2','btr60_rebels','btr70','m3','saurer_4k4f','m113') and (folder/'Portraits/index.html').exists():
        entry['shapeStudy']='Portraits/index.html#'+key
    if key in finish_only:
        entry['finishStudy']='Carriers/index.html#'+key
    if key in site:
        entry['shapeStudy']='Cabins/index.html#'+key
    if key in road:
        entry['shapeStudy']='Trucks/index.html#'+key
    if key in service:
        entry['shapeStudy']='Field/index.html#'+key
    if (folder/'Crests/cameras.json').exists() and key in ['osa_9a33', 'dummy_osa', 'kub_launcher', 'kub_radar', 'strela10', 'p40', 'zsu_23_4', 'strela1_9p31', 'm109', 'm110', 'mlrs', '2s1', '2s3', 's125_launcher', 's75_launcher', 'zu23', 's60_gun', 'ks30_gun', 'd30', 'mortar_82', 'spg9', 'm1', 'm60a3', 'leopard1', 'leopard2', 't55', 't55_rebels', 't72', 't64', 'sk105']:
        entry['revisionStudy']='Crests/index.html#'+key
        if key in ('osa_9a33', 'dummy_osa', 'kub_launcher', 'kub_radar', 'strela10', 'p40', 'zsu_23_4', 'strela1_9p31', 'm109', 'm110', 'mlrs', '2s1', '2s3'):
            entry['shapeStudy']=entry['revisionStudy']
        if key in finish_only:
            entry['propStudy']=entry['revisionStudy']
    if (folder/'Forms/cameras.json').is_file() and key in ['s75_radar', 's125_radar', 'son9_radar', 'son30_radar', 'p14', 'p15', 'p18', 'p19', 'prv11', 'p40', 'kub_radar', 'kub_launcher', 'osa_9a33', 'dummy_osa', 'strela1_9p31', 'strela10', 'zsu_23_4', 's75_launcher', 's125_launcher', 'zu23', 's60_gun']:
        entry['formStudy']='Forms/index.html#'+key
    if key in ('pu12m','kub_launcher','kub_transloader') and (folder/'Studio/index.html').exists():
        entry['studioStudy']='Studio/index.html#'+key
        if key=='pu12m':entry['shapeStudy']=entry['studioStudy']
    if (folder/'Studio/fleet.html').exists():entry['motionStudy']='Studio/fleet.html#'+key
    elif (folder/'Motion/index.html').exists():entry['motionStudy']='Motion/index.html#'+key
    if key in profile:entry['profileStudy']='Profile/index.html#'+key
    if key in glazing:entry['glazingStudy']='Glazing/index.html#'+key
    if key in enamel:
        entry['enamelStudy']='Enamel/index.html#'+key
    if frames:
        entry['frames']=frames[key]
    entries.append(entry)
assert len(entries)==len(refs['assets'])==70
print('Checked',len(entries),'models,',sum(e['moving'] for e in entries),'moving nodes')
print('Triangles',np.sum([e['triangles'] for e in entries],axis=0))
(folder/'audit.json').write_text(json.dumps(entries,indent=2),encoding='utf8')
page="""<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width">
<title>Pannonia · Ground fleet</title>
<style>
body{background:#172321;color:#f5f0e4;font:16px system-ui;margin:4vw auto;width:92%;max-width:1570px}
h1{font-size:clamp(2rem,6vw,5rem);font-weight:450;letter-spacing:-.055em;margin:.18em 0}
header{border-top:2px solid #adbfa2;padding:1.5rem 0}p{max-width:64ch;line-height:1.55}
small,summary{font:13px monospace;color:#b7c6ac;text-transform:uppercase;letter-spacing:.08em}
main{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(100%,335px),1fr));gap:24px}
article{background:#23312e;border-radius:6px;overflow:hidden;display:flex;flex-direction:column}
section{padding:18px;flex:1}footer{padding:0 18px 18px;display:flex;gap:16px;flex-wrap:wrap;align-items:center}
details{margin-top:16px}summary{cursor:pointer}details p{font-size:14px}
button{background:#c8d2b7;border:none;padding:9px 14px;color:#19221d;cursor:pointer;font:600 14px system-ui;border-radius:3px}
dialog{padding:12px;border:none;background:#172321;color:white;width:min(94vw,1300px)}
dialog::backdrop{background:#060a09e8}
dialog form{display:flex;justify-content:space-between;align-items:center;margin-bottom:10px}
dialog img{aspect-ratio:auto;object-fit:contain;max-height:76vh}
#stage{position:relative}#old{position:absolute;inset:0;height:100%}
#bar{position:absolute;top:0;bottom:0;width:2px;background:#fdf2ce}
#slider{width:100%;padding:0;margin:16px 0;accent-color:#ffce83}
nav{display:flex;gap:14px;flex-wrap:wrap;align-items:center}
img{width:100%;display:block;aspect-ratio:1.5;object-fit:contain}
body.engine main img{aspect-ratio:16/9}
header nav{gap:6px}header nav span{margin:0 0 12px auto}
a{color:#ffce83;text-underline-offset:4px}h3{margin:.5em 0;font-size:1.07rem;font-weight:550}
input,select{color:inherit;background:#23312e;border:1px solid #859383;border-radius:4px;padding:12px;font:inherit;max-width:95%;margin:0 8px 12px 0}
[hidden]{display:none}span{font:14px monospace;color:#c0c9bf}</style>
<header><small>SAM3D &nbsp; / &nbsp; Asset review</small><h1>Pannonia ground fleet</h1>
<p><a href="Forms/index.html">Pass 21</a> · <a href="Crests/index.html">Prior 30 revisions</a> in paired studio and Unreal views. Switch between Previous and Revised in the 3D viewer to keep the same camera. Press Space in Blender for the five-second loop.</p>
<nav><input type=search placeholder="Find a model" aria-label="Find a model"><select aria-label="Category"><option value="">All categories</option>"""
if enamel:
    page=page.replace('<p><a href="Forms/index.html">','<p><a href="Enamel/index.html">OSA, Strela and exposed scenery props</a> · <a href="Forms/index.html">')
for cat in sorted({e['category'] for e in entries}):
    page+=f'<option>{cat}</option>'
page+='</select><select id="evidence" aria-label="Finish references"><option value="">All finish references</option>'
for scope in sorted({e['scope'] for e in entries}):
    page+=f'<option>{escape(scope)}</option>'
page+='</select><select id="study" aria-label="Geometry references"><option value="">All geometry</option><option value="review">Multi-angle studies</option><option value="carrier">Tracked and wheeled bodies</option><option value="site">Trailers, shelters and carriers</option><option value="road">Pickup and truck bodies</option><option value="pending">Finish only • awaiting shape review</option></select>'
if frames:
    page+='<select id="view" aria-label="Preview"><option value="studio">Blender studio</option><option value="wide">Unreal overview</option><option value="close">Unreal close-up</option></select>'
page+='<span></span></nav></header><main>'
featured=['t72','t64','sk105','m1','m60a3','leopard1','leopard2','t55','t55_rebels','bmp1','bmp1_warsaw_pact','bmp2','marder',"m113","saurer_4k4f","btr70","m3","btr60","m2","btr60_rebels",'m113','btr70','saurer_4k4f','strela10']+carriers+finish_only+site+road+service+['uaz469','motorcycle','ural_truck','atz_38','t55','p18','kub_launcher','m1','p14','osa_9a33']
featured=[k for k in ['s75_radar', 's125_radar', 'son9_radar', 'son30_radar', 'p14', 'p15', 'p18', 'p19', 'prv11', 'p40', 'kub_radar', 'kub_launcher', 'osa_9a33', 'dummy_osa', 'strela1_9p31', 'strela10', 'zsu_23_4', 's75_launcher', 's125_launcher', 'zu23', 's60_gun'] if (folder/'Forms/cameras.json').exists()]+featured
featured=profile+glazing+enamel+featured
if glazing:
    page=page.replace('<p><a href="Enamel/index.html">','<p><a href="Glazing/index.html">Cab and finish</a> · <a href="Enamel/index.html">')
if profile:
    page=page.replace('<p><a href="Glazing/index.html">','<p><a href="Profile/index.html">Proportions</a> · <a href="Glazing/index.html">')
for e in sorted(entries,key=lambda e:featured.index(e['id']) if e['id'] in featured else 100):
    key=e['id']
    links=''
    for tag in e['photos']:
        record=refs['records'][tag]
        links+=f'<p><a href="{escape(record["url"])}" target="_blank" rel="noopener">{record["year"]} · {escape(record["author"])}</a><br>{escape(record["cue"])}</p>'
    extra=f'<a href="Orbit/index.html#{key}">Explore in 3D</a>' if (folder/'Orbit'/(key+'.js')).exists() else ''
    if e.get('studioStudy'):
        extra+=f'<a href="{e["studioStudy"]}">Mission review</a>'
    if e.get('motionStudy'):
        extra+=f'<a href="{e["motionStudy"]}">Motion</a>'
    if e.get('profileStudy'):
        extra+=f'<a href="{e["profileStudy"]}">Proportions</a>'
    if e.get('glazingStudy'):
        extra+=f'<a href="{e["glazingStudy"]}">Cab and finish</a>'
    if e.get('enamelStudy'):
        extra+=f'<a href="{e["enamelStudy"]}">Enamel study</a>'
    if e.get('formStudy'):
        extra+=f'<a href="{e["formStudy"]}">Pass 21</a>'
    if e.get('revisionStudy'):
        extra+=f'<a href="{e["revisionStudy"]}">Pass 20 comparison</a>'
    if e.get('finishStudy'):
        extra+=f'<a href="{e["finishStudy"]}">Finish comparison</a>'
    if not e.get('shapeStudy'):
        links='<p>These sources guide the materials. The scenery prop has studio comparisons only.</p>'+links
    if (folder/'Original'/(key+'.png')).exists():
        extra+=f'<button onclick="compare(this)" data-key="{key}">Compare</button>'
    if e.get('shapeStudy') and e['shapeStudy']!=e.get('revisionStudy'):
        extra+=f'<a href="{e["shapeStudy"]}">Photo overlays</a>'
    if key in frames:
        extra+=f'<a href="Detail/{frames[key][0]}">Unreal</a><a href="Detail/{frames[key][1]}">Close-up</a>'
    shots=f'data-wide="Detail/{frames[key][0]}" data-close="Detail/{frames[key][1]}"' if frames else ''
    page+=f"""<article data-study="{'review' if e.get('shapeStudy') else 'pending'}" data-kind="{e['category']}" data-scope="{escape(e['scope'])}"><a data-studio="{key}.png" {shots} href="{key}.png"><img loading="lazy" src="{key}.png" alt="{key}"></a>
<section><small>{e['category']} &nbsp; / &nbsp; {key}</small><h3>{escape(e['name'])}</h3>
<span>{e['moving']} animated · {e['triangles'][0]:,} triangles</span>
<details><summary>{e['scope']} · {len(e['photos'])} photos</summary>{links}</details></section>
<footer>{extra}</footer>
<footer><a href="{key}.blend">Blender</a><a href="{key}.glb">Animated GLB</a></footer></article>"""
page+="""</main>
<dialog><form method="dialog"><strong></strong><button>Close</button></form>
<div id="stage"><img id="revised" alt="Revised"><img id="old" alt="Original"><div id="bar"></div></div>
<nav>Original <input id="slider" type="range" aria-label="Reveal original" style="flex:1"> Revised</nav></dialog>
<script>
const dlg=document.querySelector('dialog'), slider=document.querySelector('#slider');
slider.oninput=()=>{document.querySelector('#old').style.clipPath='inset(0 '+(100-slider.value)+'% 0 0)';
document.querySelector('#bar').style.left=slider.value+'%'};
function compare(btn){
 const id=btn.dataset.key;dlg.querySelector('strong').textContent=id;
 dlg.querySelector('#old').src='Original/'+id+'.png';dlg.querySelector('#revised').src=id+'.png';
 slider.value=50;slider.oninput();dlg.showModal()
}
const query=document.querySelector('input'), kind=document.querySelector('select');
const study=document.querySelector('#study'),evidence=document.querySelector('#evidence'), view=document.querySelector('#view');
if(view) view.onchange=()=>{
 document.body.classList.toggle('engine',view.value!=='studio');
 for(const a of document.querySelectorAll('a[data-studio]')){
  a.href=a.dataset[view.value];
  a.querySelector('img').src=a.href;
 }
};
function show(){let n=0;for(const item of document.querySelectorAll('article')){
item.hidden=(study.value==='carrier' ? !(item.dataset.study==='review' && item.querySelector('a[href^="Carriers/"],a[href^="Portraits/"],a[href^="Crests/"]')) : study.value==='site' ? !item.querySelector('a[href^="Cabins/"]') : study.value==='road' ? !item.querySelector('a[href^="Trucks/"]') : (study.value && study.value!==item.dataset.study))||(evidence.value && evidence.value!==item.dataset.scope)||(kind.value && kind.value!==item.dataset.kind)||!item.textContent.toLowerCase().includes(query.value.trim().toLowerCase());
if(!item.hidden)n++}document.querySelector('header span').textContent=n+' models'}
query.oninput=kind.onchange=study.onchange=evidence.onchange=show;show()
</script></html>"""
(folder/'index.html').write_text(page,encoding='utf8')
