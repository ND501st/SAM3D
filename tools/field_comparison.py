"""Regenerate the private photo comparison, after field_views and both Unreal captures."""
from pathlib import Path
import json, sys, base64
from html import escape
from urllib.parse import quote
root=Path(__file__).resolve().parents[1]
folder=root/'out/Fleet'
site='--site' in sys.argv
road='--road' in sys.argv
field=folder/('Cabins' if site else 'Trucks' if road else 'Field')
refs=Path(sys.argv[1])/('Cabin16' if site else 'Truck16' if road else 'Service16')
def load(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))
catalogue=load(root/'tools/traces'/('site_sources.json' if site else 'road_sources.json' if road else 'field_sources.json'))
poses=load(field/'cameras.json')
last=load(field/'Before/frames.json')
now=load(folder/'Detail/frames.json')
credits={5:('Brian Harrington Spier · 2000','2.0'),22:('Georg Pik · 2009','PD'),
 2:('LutzBruno · 2012','3.0'),3:('MarkusHagenlocher · 2007','3.0'),
 4:('Brian Harrington Spier · 2010','2.0'),21:('Brian Harrington Spier · 2000','2.0'),
 7:('M.E. Bishop · 1986','PD'),18:('Mike Dial · 1981','PD'),
 9:('Emoskvin · 2017','4.0'),17:('Алексей Задонский · 2018','4.0'),
 11:('Vitaly V. Kuzmin · 2017','4.0'),14:('Vitaly V. Kuzmin · 2012','4.0'),
 19:('Editor abcdef · 2015','0'),20:('Chetvorno · 2010','0')}
entries={
 '9v210m3':('Workshop truck','The ZiL photographs show different workshop bodies. Compare the split glazing and the sloped upper windows. The roof cargo, rear extension, door layout and nose are approximate. The local ZiL cargo mesh provided four additional views of the cab and running gear.',['zil 131 kung0','zil 131 kung1']),
 'zip2':('Spares truck','The two photographs cover the Ural chassis. The rounded van, shutters and doors are an original interpretation using box van previews. The photos show other rear bodies.',['Ural kung0','zil 131 kung1']),
 'pmp_pontoon_park':('Pontoon carrier','The rear photograph shows the folded load. The other photograph and the 3D preview show a cargo body on a related chassis. The front view has the largest landmark residual. The cab is a simplified approximation.',['Kraz 2550']),
 'at_t_tractor':('Heavy tractor','Opposite sides show an open rack and a covered body. This model keeps the cover. The track profile, bonnet and cab taper remain approximate. The modern tractor preview was useful only for general surface treatment.',['tracked tractor2']),
 'propellant_tanker':('Tanker','A two-axle municipal water truck provides two photographic views of the cab and tank. The three-axle illustration guided the overall layout. The fit uses the centre of the rear axle pair as a proxy for the single rear hub.',['zil tanker1']),
 'diesel_generator':('Generator trailer','Three views from Tajikistan show the rounded roof, high frame and stowage rack. The side doors and chassis length differ. The separate 3D trailer reference has a different roof and axle arrangement.',['generator trailer5']),
 'cp_tent':('Canvas shelter','Two period photographs show a related tent pattern. Compare the repeated sag along the fly and the doorway width. The dark entrance is a closed backdrop.',['army tent0']),
 'antenna_mast':('Broadcast mast','The two photographs are structural and paint references from different civilian towers. Both views are manually framed. The height, simplified top and pennant are original scenery choices.',['lattice tower0'])}
if road:
    entries={
        'technical':('Long-bed pickup','The two beige views show the same lifted pickup. The opposite side comes from a different truck. The original game body has smaller tyres, simpler mirrors, a different ride height and no accessory lights.',['Toyota Hilux 1983']),
        'p15':('Arched-roof van','The two photographs show the post-war cab with different rear bodies. Compare the swept front wings and the divided windscreen. The roof and window arrangement are estimates.',['ZiL 157','Box van scan']),
        'p18':('Sloped-roof van','The first two photographs show the same preserved 1978 van. The older cab used here differs most at the front bumper and bonnet. The third angle checks the alternate nose.',['Ural kung0','Ural box truck']),
        'p19':('Flat-roof van','Compare the cab, ride height and axle spacing. One photograph shows a flatbed, the others are taller workshop bodies. The service panels and roof vents are original.',['zil 131 kung0']),
        'tzm_9t217':('Drop-side carrier','A short-cab workshop truck supplies the two cab angles. The long chassis, spare position, underbody stowage and bed are original scenery geometry.',['zil 131 kung0']),
        's75_transloader':('Tractor and trailer','The old civilian truck photographs guide the bonnet, grille and cab. The long trailer and its separate wheel group are visual estimates. Only the tractor nose and front axle enter the fit.',['ZiL 157']),
        's125_transloader':('Low-bed carrier','The lowered short cab shares its reference photographs with the drop-side carrier. The frame length, storage and flat bed are estimates.',['zil 131 kung0']),
        'kub_transloader':('Utility flatbed','These cargo trucks provide the two cab angles. The flat rear deck, rails and overhang are original. The photograph with the raised canvas body is useful only for the cab.',['Ural box truck'])}

if site:
    entries={
        'son9_radar':('Short barrel roof','The green generator gives the clearest view of the roof curve and the spacing between the wheels. The taller yellow wagon is a loose comparison for the corner posts. The storage and window layouts are original.',['portable','mobile']),
        'son30_radar':('Long barrel roof','The generator photograph shows the raised roof, lower sill and external stowage. The longer body, panel divisions and wider axle spacing here come from the scenery design.',['mobile','site']),
        's125_radar':('Compact service trailer','Compare the corners and overhangs. The two wagons have curved roofs. This shorter, flat-roofed body has a projecting gutter, a side ladder and separate louvres.',['site','portable']),
        's75_radar':('Hipped workshop','The model has a broader shoulder and straighter roof slopes than the generator. The yellow wagon is much taller relative to its length. These views are proportion checks only.',['portable','mobile']),
        'prv11':('Raised shelter','The two wagon ends informed the arched roof and edge trim. This room sits on skids. The photographs show wheeled bodies, so the lower structure differs.',['site']),
        'p14':('Paired site rooms','The cameras use the corners of the nearer room only. The second room, bridging vestibule, stairs and side cupboards are original. Both photographed bodies are shorter and have higher roof crowns.',['site','mobile']),
        'bm21':('Bonneted truck','The two cargo truck photographs guide the cab, bonnet, tyre spacing and bumper. The deck and lockers differ. Existing equipment appears only in the full game views.',['bonnet']),
        'pu12':('Low utility carrier','Compare the lower hull edge, wheel line and paired lights. The rescue photographs show a much smaller open ATV with tracks over its tyres. The enclosed cab and stern are original. The linked AI model is a silhouette reference only.',['carrier']),
        'pu12m':('Raised utility carrier','The taller cabin, more even wheel spacing and long side lockers differ from the other carrier. The head-on and profile photographs show the same type of rescue ATV. Its screen and ride height differ markedly. The AI preview supplies no dimensions.',['carrier'])}

def photo(row):
    path=refs/row['source']
    if road or site:
        name,author,v=catalogue['photos'][row['source']]
    elif path.stem.isdecimal():
        idx=int(path.stem)
        name=catalogue['photos'][str(idx)]
        author,v=credits[idx]
    else:
        name=path.name
        author,v=('MKFI','PD') if 'Torpin' in name else ('Alf van Beem','0') if 'URAL' in name else ('Nikolai Bulykin','4.0')
    url=name if name.startswith('https://') else 'https://commons.wikimedia.org/wiki/File:'+quote(name)
    lic='Public domain' if v=='PD' else '<a href="https://creativecommons.org/publicdomain/zero/1.0/">CC0</a>' if v=='0' else f'<a href="https://creativecommons.org/licenses/by-sa/{v}/">CC BY-SA {v}</a>'
    if (road or site) and v not in ('PD','0'):
        ident,version=v.split('/')
        lic=f'<a href="https://creativecommons.org/licenses/{v}/">CC {ident.upper()} {version}</a>'
    return 'data:image/jpeg;base64,'+base64.b64encode(path.read_bytes()).decode(),f'<a href="{url}">{author}</a> · {lic}'
def link(name):
    data=catalogue['previews'][name]
    if road or site:return '<a href="'+data['url']+'">'+escape(data['name']+' / '+data['user'])+'</a>'
    return '<a href="https://sketchfab.com/models/'+data['url'].split('-')[-1]+'">'+escape(data['name']+' / '+data['user'])+'</a>'
page="""<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Pannonia | Transport and scenery</title>
<style>
*{box-sizing:border-box}html{overflow-anchor:none}section,h3{scroll-margin-top:98px}body{background:#12211f;color:#eeeede;font:16px/1.48 system-ui;margin:0 auto;padding:2vw 4vw;max-width:1680px}
h1,h2{font-weight:460;letter-spacing:-.045em;line-height:1.1}h1{font-size:clamp(34px,5vw,80px);margin:26px 0}
h2{font-size:clamp(30px,3.2vw,50px);margin:8px 0 15px}p{max-width:82ch}a{color:#f8cb8b;text-underline-offset:.21em}
nav,header,.links{display:flex;flex-wrap:wrap;gap:15px;align-items:center}nav{position:sticky;top:0;z-index:3;background:#12211ff7;border-bottom:1px solid #769584;padding:14px 0}
button,select{background:#233b36;padding:9px 13px;color:inherit;border:1px solid #648679;border-radius:4px;font-size:15px}
button[aria-pressed=true]{background:#ccd9be;color:#192523}input{accent-color:#f8cb8b}
small,figcaption{font:13px/1.6 ui-monospace,Consolas,monospace;color:#c1d4be}
section{padding:38px 0 16px;border-bottom:1px solid #577568}figure{margin:0;min-width:0}
.pair{display:grid;grid-template-columns:repeat(2,1fr);gap:12px;margin:25px 0}
img{width:100%;display:block;object-fit:contain;max-height:65vh}.render{background:#b7b9ac}
.pic{position:relative;background:#23332f}.over{display:none;position:absolute;inset:0;opacity:var(--alpha,.5)}
.mix .over{display:block}.mix .photo{grid-template-columns:1fr}.mix .rendered{display:none}
h3{font-size:20px;font-weight:480;margin:28px 0 0}figcaption{padding:6px 0}
@media(max-width:740px){.pair{grid-template-columns:1fr}nav{gap:8px;position:static}section,h3{scroll-margin-top:5px}select{max-width:100%}}
</style>
<header><a href="../index.html">All 70 assets</a><a href="../Study/index.html">Earlier transport study</a></header>
<h1>Transport and field scenery</h1>
<p>Eight revised models, each shown against two or three photographs. Use the overlay to inspect differences in shape. The pixel error measures the fit of selected landmarks on a 500-pixel-wide image, expressed as a root mean square. It does not measure the full outline. Three views use manual framing.</p>
<nav><select aria-label="Choose model" id="pick">"""
sources=['## Transport and field scenery references','',
    'Commons previews for two or three views per study. Links to 3D work are for visual comparison only. The original scenery geometry is procedural. No third-party models or textures are distributed.','']
if road:
    sources[0]='## Road body study'
    page=page.replace('Transport and scenery','Road bodies').replace('Transport and field scenery','Pickup and truck bodies').replace('Three views use manual framing.', 'All 19 views use fitted cameras. Some share references for the same cab. The photo renders isolate the road body. The Unreal pairs show the full game asset.').replace('Eight revised models', 'Eight revised road bodies')
    page=page.replace('Earlier transport study</a>','First four vehicles</a><a href="../Field/index.html">Field scenery</a>')
if site:
    sources[0]='## Trailer, shelter and carrier body studies'
    sources[2]='Photographs from Commons and DVIDS. Each camera compares a transport body or room with a civilian analogue. Sketchfab previews were consulted for visual reference only. No third-party mesh data was used. The appearance of U.S. Department of Defense visual information does not imply or constitute DoD endorsement.'
    page=page.replace('Transport and scenery','Site bodies').replace('Transport and field scenery','Trailers, shelters and carriers')
    page=page.replace('Eight revised models','Nine revised bodies').replace('Three views use manual framing.', 'The photographs show similar vehicles and structures. The Blender views isolate the new bodywork. Unreal shows each complete game asset with existing mounted equipment. The linked 3D previews were used for visual comparison only.')
    page=page.replace('Earlier transport study</a>','First four vehicles</a><a href="../Field/index.html">Field scenery</a><a href="../Trucks/index.html">Road bodies</a>')
    page=page.replace('on a 500-pixel-wide image','after scaling to a common width of 500 pixels')
for key,(title,note,links) in entries.items():
    page+=f'<option value="{key}">{title}</option>'
page+='''</select><button id="pair" aria-pressed="true">Side by side</button>
<button id="mix" aria-pressed="false">Overlay</button><label>Opacity <input id="alpha" type="range" value="50"></label>
<a id="jump" href="#ue-9v210m3">Unreal captures ↓</a></nav>'''
if road:page=page.replace('#ue-9v210m3','#ue-technical')
if site:page=page.replace("#ue-9v210m3","#ue-son9_radar")
for no,(key,(title,note,links)) in enumerate(entries.items(),1):
    page+=f'''<section id="{key}"><small>{no:02d} / {len(entries):02d} &nbsp; · &nbsp; {key}</small><h2>{title}</h2><p>{note}</p>
<div class="links"><a href="../Orbit/index.html#{key}">Orbit model</a><a href="../{key}.blend">Blender</a>
<a href="../{key}.glb">Animated GLB</a><a href="#ue-{key}">Unreal before and after</a></div>'''
    sources.extend(['### '+title,'',note,''])
    subset=[(tag,row) for tag,row in poses.items() if row['id']==key]
    assert 2<=len(subset)<=3
    for j,(tag,row) in enumerate(subset):
        src,credit=photo(row)
        sources.append('* '+credit)
        model='new-'+tag+'.png'
        assert (field/model).exists()
        label='Manually framed' if row.get('manual') else f"{len(row['points'])} landmarks · {row['rms']:.1f} px RMS"
        if site:
            rms=row['rms']*500/row['size'][0]
            label=f"{len(row['points'])} landmarks · {rms:.1f} px RMS at 500 px"
            if rms>20:label+=' · loose fit'
        page+=f'''<div class="pair photo"><figure><div class="pic"><img src="{src}" alt="{title} reference {j+1}">
<img class="over" src="{model}" alt=""></div><figcaption>{credit} · {label}</figcaption></figure>
<figure class="rendered"><a href="{model}"><img class="render" src="{model}" alt="{title} render {j+1}"></a>
<figcaption>Blender · View {j+1}</figcaption></figure></div>'''
    refs3=' &nbsp; · &nbsp; '.join(map(link,links))
    sources.extend(['* '+refs3,''])
    page+=f'<small>3D preview references &nbsp; / &nbsp; {refs3}</small><h3 id="ue-{key}">Unreal Engine 5.8</h3>'
    for j,angle in enumerate(('Overview','Close-up')):
        page+='<div class="pair engine">'
        for tag,name in [('Before','Before/'+last[key][j]),('Revised','../Detail/'+now[key][j])]:
            assert (field/name).exists()
            page+=f'<figure><a href="{name}"><img src="{name}" alt="{title} {tag} {angle}"></a><figcaption>{angle} · {tag}</figcaption></figure>'
        page+='</div>'
    page+='</section>'
if site:page+='<p>The appearance of U.S. Department of Defense visual information does not imply or constitute DoD endorsement.</p>'
page+='''<script>
const pick=document.querySelector('#pick'),mix=document.querySelector('#mix'),pair=document.querySelector('#pair');
function toggle(on){
 const section=document.getElementById(pick.value);
 const anchor=[...section.querySelectorAll('.pair')].find(e=>e.getBoundingClientRect().bottom>innerHeight*.4);
 const current=anchor&&anchor.getBoundingClientRect().top<120?anchor:section;
 const old=current.getBoundingClientRect().top;
 document.body.classList.toggle('mix',on);mix.setAttribute('aria-pressed',on);pair.setAttribute('aria-pressed',!on);window.scrollTo(0,scrollY+current.getBoundingClientRect().top-old)}
mix.onclick=()=>toggle(true);pair.onclick=()=>toggle(false);
document.querySelector('#alpha').oninput=e=>document.body.style.setProperty('--alpha',e.target.value/100);
pick.onchange=()=>{location.hash=pick.value;document.getElementById(pick.value).scrollIntoView()};
function sync(id){pick.value=id;document.querySelector('#jump').href='#ue-'+id}
const sections=[...document.querySelectorAll('section')];
function update(){sync((sections.filter(s=>s.getBoundingClientRect().top<innerHeight*.36).pop()||sections[0]).id)}
addEventListener('scroll',update,{passive:true});addEventListener('load',update)
</script></html>'''
(field/'index.html').write_text(page,encoding='utf8')
if '--sources' in sys.argv:
    (field/'sources.md').write_text('\n'.join(sources),encoding='utf8')
