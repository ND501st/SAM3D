"""Build a local photo register, aligned images and audited UE pairs."""
from pathlib import Path
import base64,json,sys

root=Path(__file__).resolve().parents[1]
home=root/'out/Fleet'
dest=home/'Portraits'
photos=Path(sys.argv[1])/'Portrait16'
def load(p):
    return json.loads(p.read_text(encoding='utf-8-sig'))
views=load(dest/'cameras.json')
before=load(dest/'Before/frames.json')
after=load(home/'Detail/frames.json')
keys=('t72','t64','sk105','m1','m60a3','leopard1','leopard2','t55','t55_rebels','bmp1','bmp1_warsaw_pact','bmp2','marder','btr60','m2','btr60_rebels','m113','saurer_4k4f','btr70','m3')
refs={'btr60':[['unhappy_nation','07c06f6275834d25b81b191578136e7b'],['42manako','23ae907413764bdf8a2b02981d40602a']],
      'm2':[['Renafox · raw scan','a842a1ca579a4957be7d8e9704a341e7'],['42manako','ab022158ab5f4fbfa55d4142db7595ab']]}
refs.update({
'm113':[['arc4de','7fe132c071584049b51d3569726021a0'],['youssef.koumi','e1885b7516bc4d5f8935b1a1043a444d']],
'saurer_4k4f':[['Bergman · Bunker Miniatures','https://www.bunker-miniatures.co.uk/product-page/saurer-4k-4fa-g2']],
'btr70':[['Sean Boland','1e63355f527748309cafcc85db85c3bf'],['42manako','de02d1ead5e24700872e9d3c6bb3eb6b'],['unhappy_nation','140a18e5f1b24569aecf0e6e7bef2b7c']],
'm3':[['42manako','adcf482347be4857a85890b52f8fe794'],['Quasar','99ab5c2396784da49e26adac2626548d']]
})
refs.update({
'bmp1':[['blackfirefilms','5e98f70ce4e44a4988f4b50dd310f126'],['Pavel Platil animation studios','2e9655fefeb64789876282cd9fbef692']],
'bmp1_warsaw_pact':[['slavka','d2a19ec22ec44a61bb8e27fe1f3b5efd'],['blackfirefilms','5e98f70ce4e44a4988f4b50dd310f126']],
'bmp2':[['pervonharke · scan','fe516c430c3849fd995c9c8b89d587d1'],['42manako','a843e922897c499ca53e718235b3875a']],
'marder':[['ScurvyWoof · stylised preview','b61eb91ed1c242e085aa2e84c54fc80c']]
})
refs.update({"m1":[["Arthur C. Galuppo · stylised","d325cb49878e4776b761c30aca315c45"]],"m60a3":[["42manako","d8ca3da8b3a947c08676007f7e268b04"]],"leopard1":[["pervonharke · 1A4 scan","84183131e08248d58a927e4c4c97b4c5"]],"leopard2":[["Jeyhun1985","d914bf65a41044db9b24350d0d777d26"]],"t55":[["ActionScripter · museum scan","88b655a0b6f942a88896f08e12bab249"]],"t55_rebels":[["AleksejFonGrozni","b52f04749fe04f429f5bf361e79c1cff"],["ActionScripter · museum scan","88b655a0b6f942a88896f08e12bab249"]]})
refs.update({'t72':[['pervonharke · museum scan','81ae81f0dbf24a89804eebd007074ac0']],
't64':[['42manako','44e51e78e6c048588586e2c4b4a509fa']],
'sk105':[['TheFalkonett','2cd60a965a974f20ac1e49a295bfd640']]})
credits=['## Pannonia exterior studies','',
         'Original photographs via Wikimedia Commons, displayed as local previews up to 960 px wide. Separate translucent Blender layers can be toggled without altering the image files. Each source retains its original credit and licence.','']
for tag,v in views.items():
    assert (dest/('new-'+tag+'.png')).is_file()
    src=v['source']
    photo=photos/src
    if src.startswith('lines/'):
        photo=photos.parent/'Lines19'/Path(src).name
        assert (dest/('old-'+tag+'.png')).is_file()
    if src.startswith('profiles/'):
        photo=photos.parent/'Profiles18'/Path(src).name
        assert (dest/('old-'+tag+'.png')).is_file()
    if src.startswith('studies/'):
        photo=photos.parent/'Studies17'/Path(src).name
        assert (dest/('old-'+tag+'.png')).is_file()
    v['image']='data:image/jpeg;base64,'+base64.b64encode(photo.read_bytes()).decode()
    lic=v.get('lic','PD')
    v['license']='Public domain' if lic=='PD' else 'CC '+lic.upper().replace('/',' ')
    if lic=='zero/1.0':v['license']='CC0 1.0'
    info=v['license']
    if lic!='PD':
        v['terms']='https://creativecommons.org/'+('publicdomain/' if lic=='zero/1.0' else 'licenses/')+lic+'/'
        info=f"[{info}]({v['terms']})"
    credits.append(f"- {v['id']} · [{v['angle']}]({v['url']}) · {v['credit']} · {info}")
credits+=['','Additional views for context only','',
    "- Jim Pearson, 1983, [M113 in Stockhausen](https://commons.wikimedia.org/wiki/File:M113_during_Reforger_%2783_in_Stockhausen_(Herbstein)_Germany.JPEG), public domain",
    "- Boyd Belcher, 1985, [M113 convoy](https://commons.wikimedia.org/wiki/File:A_convoy_of_M113_armored_personnel_carriers_in_Germany_Exercise_REFORGER_%2785.JPEG), public domain",
    "- Satunnainen2020, [Saurer roof](https://commons.wikimedia.org/wiki/File:Saurer_4K_4FA_in_Pornainen.jpg), CC0",'',
    'Public 3D previews used for secondary visual checks. All meshes were drawn independently.','']
for key,entries in refs.items():
    for entry in entries:
        name,uid=entry
        entry[1]=uid if uid.startswith('https:') else 'https://sketchfab.com/models/'+uid
        credits.append(f'- {key} · [{name}]({entry[1]})')
data=json.dumps(dict(views=views,refs=refs,old={k:before[k] for k in keys},now={k:after[k] for k in keys}))
page=(root/'tools/portrait_comparison.html').read_text(encoding='utf8').replace('__SCENES__',data)
(dest/'index.html').write_text(page,encoding='utf8')
(root/'docs/scenery/PORTRAIT_SOURCES.md').write_text('\n'.join(credits)+'\n',encoding='utf8')
print(len(views),'photo comparisons and',2*len(keys),'engine pairs')
names={'m1':'M1 Abrams','m60a3':'M60A3','leopard1':'Leopard 1','leopard2':'Leopard 2',
       't55':'T-55','t55_rebels':'T-55 · alternate finish','t72':'T-72','t64':'T-64','sk105':'SK-105'}
recent={k:v for k,v in views.items() if v['id'] in names}
assert len(recent)==21
summary=json.dumps(dict(names=names,views=recent,refs=refs,old=before,now=after))
page=(root/'tools/portrait_lines.html').read_text(encoding='utf8').replace('__DATA__',summary)
(dest/'lines.html').write_text(page,encoding='utf8')
