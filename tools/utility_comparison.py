"""Produce the local comparison board using private references outside version control."""
from html import escape
from pathlib import Path
import json,sys
from base64 import b64encode
from urllib.parse import quote

root=Path(__file__).resolve().parents[1]
folder=root/'out/Fleet/Study'
photos=Path(sys.argv[1])
shots=json.loads((folder/'cameras.json').read_text(encoding='utf8'))
diff=json.loads((folder/'silhouettes.json').read_text())
notes={
 'tankFront':'Check the full-width grille, cab corners and curved windscreen. This 2023 water truck is useful for the common chassis. Its tank, trim and colours differ.',
 'tankSide':'Check axle position, door length, roofline and wheel arches. The airfield body is an interpretation of the 1965 example linked below. The water tank in this photograph is a different shape.',
 'bikeSide':'Use the motorcycle portion of the photo. The catalogue specifies a solo machine. The example has a sidecar, and the paint and accessory trim differ.',
 'bikeRear':'Compare the exposed frame, rack, rear arc, seat and exhaust. This example has a second seat on the rack and a sidecar. The rear hub alignment still needs refinement.',
 'truckSide':'Use the cargo bed, roofline, folding step and front wing. The preserved truck shows an open frame, while the rebuilt truck uses a covered cargo bed. The bonnet is still an approximate fit.',
 'truckFront':'Compare the four-pane windscreen, front wing, grille and lamp placement. The equipment behind this cab is a different body. The fictional cargo model retains its canvas cover.',
 'period':'Use this view for the 1983 soft top, bonnet, door openings and stance. The fitted camera leaves a visible offset at the near lamp. The cloth colour, mirrors and glazing are artistic choices.',
 'profile':'Check the arch shoulders, axle spacing and door rake. The 2013 example has an open rear body and different tyres. Compare below the belt line.',
 'rear':'Check the rear corner, tailgate, spare and mud flaps. The later car carries a different roof, plates and seat trim.',
 'nose':'Compare the grille openings, lamp spacing and curved edge of the bonnet. The black guard and extra lamps on the 2013 car are absent from the 1983 photo. This close camera is the least certain.'}
def src(path):
    key='jpeg' if path.suffix.lower()!='.png' else 'png'
    return 'data:image/'+key+';base64,'+b64encode(path.read_bytes()).decode()
page="""<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Pannonia / Transport · Shape review</title>
<style>
*{box-sizing:border-box}
body{max-width:1780px;background:#13201f;color:#ece9dd;font:16px system-ui;margin:auto;padding:30px 3.6vw}
header{border-top:2px solid #9fbba6;padding-top:16px}header,nav,.rows{display:flex;align-items:center;justify-content:space-between;gap:18px;flex-wrap:wrap}
small,label,figcaption,output{font:13px ui-monospace,Consolas,monospace;letter-spacing:.055em;text-transform:uppercase;color:#bbd2c1}
h1{font-weight:450;letter-spacing:-.05em;font-size:clamp(34px,4.5vw,78px);margin:25px 0 6px}
h2{font-size:23px;font-weight:500;letter-spacing:-.025em;margin:0}
p{max-width:84ch;line-height:1.53;color:#cfdbd2}
article{padding:25px 0;border-bottom:1px solid #5a6d64}
.grid{display:grid;grid-template-columns:repeat(3,1fr);gap:12px;margin:18px 0 10px}
figure{margin:0}img{display:block;width:100%}
figure>div{background:linear-gradient(#b4bfbb,#ece9df);position:relative;overflow:hidden;border-radius:4px}
figcaption{margin:0 0 9px}
a{color:#f2bf7f;text-underline-offset:4px}
#tools{position:sticky;top:0;z-index:4;background:#203431;padding:13px 18px;gap:14px;justify-content:flex-start;border-radius:6px}
button{background:#192826;font:inherit;color:inherit;border:1px solid #76887f;padding:9px 18px;border-radius:4px;cursor:pointer}
button[aria-pressed=true]{color:#1c2723;background:#e2e7c5}
input{width:clamp(150px,18vw,400px);accent-color:#ffbd72;vertical-align:middle}
.sub{margin-left:auto}
.overlay{position:absolute;inset:0;opacity:var(--mix,.5)}
body:not(.blend) .overlay,body:not(.blend) .control{display:none}
body.blend .grid{grid-template-columns:repeat(2,1fr)}
body.blend .ref{display:none}
.engine{display:grid;grid-template-columns:repeat(2,1fr);gap:14px}
section{scroll-margin-top:88px;margin-top:35px;border-top:1px solid #bfd0bb;background:#203431;padding:16px}
section strong{font:500 clamp(22px,3vw,36px) system-ui}section small{display:block;margin:10px 0}
footer{padding-top:30px}
@media(max-width:820px){.grid,body.blend .grid,.engine{grid-template-columns:1fr}.sub{display:none}#tools{position:relative}}
</style>
<header><small>Pannonia &nbsp; / &nbsp; Transport studies</small><nav><a href="../index.html">All models</a><a href="#uaz469">Utility car</a><a href="#motorcycle">Motorcycle</a><a href="#ural_truck">Lorry</a><a href="#atz_38">Tanker</a></nav></header>
<h1>Four vehicles, ten views</h1>
<p>Each row uses one fitted camera for the previous and rebuilt meshes. The first photograph dates from 1983. Later photographs guide the body contours. Read the notes for differences in trim and body style.</p>
<nav id="tools"><button id="compare" aria-pressed="true">Side by side</button><button id="mix" aria-pressed="false">Overlay</button>
<label class="control">Model opacity <input id="opacity" type="range" min="0" max="100" value="50"> <output>50%</output></label>
<small class="sub">Photo &nbsp; / &nbsp; Previous &nbsp; / &nbsp; Rebuilt</small></nav>"""
names={'uaz469':('UAZ-469 · Soft top','Wheelbase 2.80 m → 2.38 m'),
       'motorcycle':('M-72 · Solo motorcycle','Wheelbase 1.47 m → 1.40 m'),
       'atz_38':('ZiL-based tanker · Airfield body','Two axles · 3.80 m wheelbase'),
       'ural_truck':('Ural · Cargo truck','Axle spacing 3.525 m + 1.400 m')}
def engine(key):
    frame_names=json.loads((folder.parent/'Detail/frames.json').read_text(encoding='utf8'))[key]
    return '<article><small>Unreal Engine 5.8 · Gallery lighting</small><div class="engine">'+''.join(
        f'<a href="../Detail/{i}"><img alt="Unreal {key} view" src="../Detail/{i}"></a>' for i in frame_names)+'</div></article>'
last=None
for i,(tag,r) in enumerate(shots.items(),1):
    key=r.get('id','uaz469')
    if last!=key:
        if last: page+=engine(last)
        title,metric=names[key]
        page+=f"""<section id="{key}" class="rows"><div><strong>{title}</strong><small>{metric}</small></div>
        <nav><a href="../Orbit/index.html#{key}">Inspect in 3D</a><a href="../{key}.blend">Blender</a><a href="../{key}.glb">Animated GLB</a></nav></section>"""
        last=key
    photo=photos/('Fleet16/archive0.jpg' if tag=='period' else 'CarStudy/'+r['source'])
    url='https://commons.wikimedia.org/wiki/File:'+quote(r['source'])
    im=src(photo)
    page+=f"""<article><div class="rows"><h2>{i:02} &nbsp; {escape(r['description'])}</h2>
    <small>{len(r['points'])} landmarks &nbsp; / &nbsp; RMS {r['rms']:.1f} px at 500 px</small></div>
    <div class="grid"><figure class="ref"><figcaption>Photograph &nbsp; <a href="{url}">Source ↗</a></figcaption>
    <div><img src="{im}" alt="Reference for {tag}"></div></figure>"""
    for key,label in [('old','Previous mesh'),('new','Rebuilt mesh')]:
        model=src(folder/(key+'-'+tag+'.png'))
        page+=f"""<figure><figcaption>{label}</figcaption><div><img src="{model}" alt="{label}, {tag}">
        <img src="{im}" alt="" class="overlay"></div></figure>"""
    page+=f'</div><p>{notes[tag]}</p></article>'
page+=engine(last)
page+="""
<footer><h2>Evidence and limits</h2><p>Each camera uses a pinhole fit to hand-picked landmarks. RMS is the camera reprojection residual on those same landmarks. It cannot certify accuracy on the rest of the body. The tyre contact patch, arch curves, soft top, interior and panel depths are estimates.</p>
<p>UAZ scale from the <a href="https://www.uaz.ru/data/uploads/uaz/originals/c1d06d23-2bf9-4340-8f0a-06a9f4822957.pdf#page=4">factory elevation</a> and <a href="https://www.mo.gov.cz/assets/files/9368/Katalog_kolov__a_p_sov__techniky.pdf#page=20">vehicle catalogue</a>.
The <a href="https://sketchfab.com/3d-models/uaz-469-1973-classic-027fa204ce25452fac61a93ccfb8f1f8">zhe_kan soft-top model</a> and <a href="https://sketchfab.com/3d-models/uaz-469-a-469-bb90dcb38f8e4a2d89a681320266e737">strannik961 profile</a> were secondary preview references.
See the <a href="https://www.kolesa.ru/article/skromnyy-mladshiy-brat-s-sotney-voennykh-professiy-armeyskoe-oborudovanie-na-gruzovikakh-zil-130">1965 airport tanker photograph</a> for the rear enclosure and oval tank. I also reviewed previews of the <a href="https://sketchfab.com/3d-models/ural-375-with-box-body-nva-ddr-1979-b2a181d33c0a40559ed87d11ae65fc61">Ural cab by pervonharke</a>,
<a href="https://sketchfab.com/3d-models/zil-130-38e93a0437c84184a141fe44a5125e4f">ZiL profile by nghesiyeubuom97</a>
and <a href="https://sketchfab.com/3d-models/motocycle-kmz-dnipro-m-72-custom-28ce1fd9a8484c2ead5d413c90d36baf">custom motorcycle by zahainyigedz</a>. These illustrate other configurations. No third-party mesh is embedded.</p>
<p>See also the <a href="https://tech.wikireading.ru/871">Ural dimensions</a>, <a href="https://www.eurooldtimers.com/eng/galerie-stroj/2521-1952-imz-m72.html">motorcycle wheelbase</a> and <a href="https://ru.djvu.online/file/i420RqaizW6wC">ZiL catalogue</a>.</p><p>Image credits &nbsp; 1983, Spec. 4 Long, public domain in the US. 2013, Piergiuliano Chesi,
<a href="https://creativecommons.org/licenses/by/3.0/">CC BY 3.0</a>. Motorcycle photographs © Andrzej Otrębski, <a href="https://creativecommons.org/licenses/by-sa/3.0/">CC BY-SA 3.0</a>. Truck photographs by MKFI (public domain) and Alf van Beem (<a href="https://creativecommons.org/publicdomain/zero/1.0/">CC0</a>). Almaty water truck © Nikolai Bulykin, <a href="https://creativecommons.org/licenses/by-sa/4.0/">CC BY-SA 4.0</a>. Commons previews shown at reduced scale with an optional render overlay.</p>"""
page+=f"""<p>Fleet check &nbsp; {diff['flagged']} of {diff['count']} assets share at least 96.5% mean silhouette overlap with another entry across three orthographic views. Some are intentional variants. This checks shape reuse only. Four vehicles have fitted photo views. The other 66 still need independent shape review.</p></footer>"""
page+="""<script>
function mode(enabled){
 document.body.classList.toggle('blend',enabled);
 document.querySelector('#mix').setAttribute('aria-pressed',enabled);
 document.querySelector('#compare').setAttribute('aria-pressed',!enabled);
}
const slide=document.querySelector('#opacity');
slide.oninput=()=>{
 document.querySelector('output').value=slide.value+'%';
 document.body.style.setProperty('--mix',1-Number(slide.value)/100);
};
document.querySelector('#mix').onclick=()=>mode(true);
document.querySelector('#compare').onclick=()=>mode(false);
</script></html>"""
(folder/'index.html').write_text(page,encoding='utf8')
