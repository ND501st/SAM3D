"""Make the portable rolling stock comparison with local photos and audited Unreal frames."""
from pathlib import Path
from urllib.parse import quote
from html import escape
import base64, json, sys
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'tools/blender'))
from carrier_bodies import PROFILES,FINISH
home=root/'out/Fleet'
dest=home/'Carriers'
refs=Path(sys.argv[1])/'Carrier16'
def load(p):return json.loads(p.read_text(encoding='utf-8-sig'))
catalogue=load(root/'tools/traces/carrier_sources.json')
poses=load(dest/'cameras.json')
before=load(dest/'Before/frames.json')
after=load(home/'Detail/frames.json')
images={}
credits={}
register=['## Carrier body and finish comparisons','',
          'Seven shared photographic references cover lower body proportions and surface weathering. They show transport and construction equipment of different dates. The original game bodies retain the catalogue scale. They are not traced replicas.','',
          '### Photographs','']
for source,(name,author,license) in catalogue['photos'].items():
    url=name if name.startswith('https://') else 'https://commons.wikimedia.org/wiki/File:'+quote(name)
    lic='Public domain' if license=='PD' else '<a href="https://creativecommons.org/licenses/'+license+'/">CC BY-SA 4.0</a>'
    images[source]='data:image/jpeg;base64,'+base64.b64encode((refs/source).read_bytes()).decode()
    credits[source]=f'<a href="{url}">{escape(author)}</a> · {lic}'
    register.append('* '+credits[source])
register+=['','The appearance of U.S. Department of Defense visual information does not imply or constitute DoD endorsement.','',
           '### 3D model previews','',
           'Public previews were consulted for proportion, surface wear and edge treatment. No external mesh data was imported. The generated carrier preview is a loose silhouette reference only.','']
links={}
for k,v in catalogue['previews'].items():
    links[k]='<a href="'+v['url']+'">'+escape(v['name']+' / '+v['user'])+'</a>'
    register.append('* '+links[k])
register+=['','### Coverage','',
    'Each tracked chassis uses the two cargo tractor photographs. The wheeled bodies use the three ATV views. The two earthmoving photographs provide surface context across the batch. The eight remaining static props have finish comparisons only.','']
notes={
'm113':'Short body with a broad upper deck, open wheels and a raised cover. The tractor is considerably longer.',
'saurer_4k4f':'Low deck with paired roof panels. The side storage is shallow to keep the roofline clear.',
'kub_launcher':'Long wheel base with a narrow edge rail and a canvas bundle on the left side.',
'kub_radar':'The paired carrier shares a lower frame with the other long chassis. Its side cases and canvas are arranged differently.',
'strela10':'A narrow central tub sits between the two exposed track loops. Compare the open gap above the wheels.',
'p40':'The long deck carries an extended wheel run, a shallow rail and side cases of different heights.',
't55':'Open track edges and a longer gap between the last wheel centres. Look at the stowage outline across the rear.',
't55_rebels':'This variant keeps the common tub. It leaves a gap in the lockers and adds a small cargo rack.',
'bmp1':'Low shoulders taper into a long nose. Short flexible flaps hang from the upper rail.',
'bmp1_warsaw_pact':'The shared outline is intentional. Paired side cases take the place of the taller locker and canvas bundle.',
'zsu_23_4':'A short rail leaves most of the wheel faces exposed. The luggage is set back from the front corner.',
'm1':'A broad deck with deep segmented side panels. The photographs are useful for the exposed portion of the lower run.',
'm60a3':'An open wheel run with paired spacing, short channels and a small basket above the rear lockers.',
'leopard1':'Low hanging side strips and shallow front stowage. The end panels stop above the rising track.',
'leopard2':'Squared shoulders and deep side panels give this body a wider profile than the short-flap variant.',
'm2':'High shoulders and a stepped line of lockers. The near side has a low rolled bag at the rear.',
'm3':'Shared body and wheel positions with the paired variant. The taller middle cupboards and open luggage rack change the top edge.',
'marder':'A long sloping front, flexible side strips and a canvas bundle on the rear shelf.',
'm109':'A stepped rear shelf sits above an uncovered wheel run. The upper deck narrows toward the nose.',
'm110':'A longer body with widely spaced wheels, an offset run and an exposed front section.',
'mlrs':'The original cab block is replaced by a separate glazed cabin with a rain lip, wipers and a sloping front.',
't72':'Repeated mid-height lockers and short hanging side strips. The reference wheels are more exposed.',
't64':'A narrow upper deck over deep side panels. Look for the distinct gap below the rolled bag.',
'bmp2':'The longer front slope and low skirt follow the broad carrier style. The second storage bay stays open.',
'2s1':'Extended wheel spacing and a narrow upper rail. Shorter track segments follow the tight end curves.',
'2s3':'Higher end boxes and an uncovered lower run. The side shelf stops short of the nose.',
'sk105':'The short chassis uses finer track segmentation on the tight return curves. A raised rack sits over the back corner.',
'osa_9a33':'A long three-axle body with separate curved mudguards. The small rescue ATV only guides the belt line and lights.',
'dummy_osa':'The alternate body keeps the same wheel centres and cab. A fabric roll and open storage bay change its side profile.',
'btr60':'Four separated wheel arches carry a continuous upper rim. The photographed ATV has smaller gaps and a taller screen.',
'btr60_rebels':'Shared wheel spacing with an open rack and a break in the storage line. The body stays within the same envelope.',
'btr70':'The slightly higher shoulder sits above offset wheel groups. The front overhang differs from the smaller rescue ATV.',
'strela1_9p31':'Two large wheel openings and wide mudguards. The four-axle reference does not establish this body’s axle count or length.'}
assert set(notes)==set(PROFILES)
entries=[]
for k in [*notes,*FINISH]:
    row=dict(id=k,before=before[k],after=after[k],poses=[])
    if k in FINISH:
        row.update(group='finish',note='Finish only. The existing outline and arrangement are retained. Compare the painted edges, warm oxidation and sun fading in the Unreal close-ups.',links=['winch','scan'])
    else:
        track=isinstance(PROFILES[k][0],int)
        models=['crawler','track',('snow','scan','tractor')[PROFILES[k][-2]]] if track else ['atv','carrier']
        row.update(group='tracked' if track else 'wheeled',note=notes[k],links=models)
        for tag,p in poses.items():
            if p['id']!=k:continue
            src='new-'+tag+'.png'
            assert (dest/src).exists()
            row['poses'].append(dict(file=src,ref=p['source'],error=round(p['rms']*500/p['size'][0],1),n=len(p['points'])))
        assert len(row['poses'])==(2 if track else 3)
    assert all((dest/'Before'/f).exists() for f in row['before'])
    assert all((home/'Detail'/f).exists() for f in row['after'])
    entries.append(row)
    register.append('* '+k+' · '+row['group']+' · '+', '.join(row['links']))
data=json.dumps(dict(rows=entries,images=images,credits=credits,links=links),ensure_ascii=False).replace('</','<\\/')
template=(root/'tools/carrier_comparison.html').read_text(encoding='utf8')
(dest/'index.html').write_text(template.replace('/*DATA*/',data),encoding='utf8')
(dest/'sources.md').write_text('\n'.join(register)+'\n',encoding='utf8')
print(len(entries),'gallery entries,',len(poses),'photo comparisons')
