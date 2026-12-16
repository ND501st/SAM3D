"""Create the standalone art review including both animation formats and engine shots."""
import json
from pathlib import Path
from zipfile import ZipFile,ZIP_STORED,ZIP_DEFLATED

root=Path(__file__).resolve().parents[1]
base=root/'out/Fleet'
manifest=json.loads((base/'audit.json').read_text(encoding='utf8'))
files=['index.html','audit.json','Orbit/index.html','Orbit/list.js','Orbit/paint.js','Detail/frames.json']
assert len(manifest)==70
if any(row.get('shapeStudy','').startswith('Study/') for row in manifest):
    files.extend(['Study/index.html','Study/silhouettes.json','Study/cameras.json'])
if (base/'Field/index.html').exists():
    files.extend(['Field/index.html','Field/cameras.json','Field/Before/frames.json'])
    before=json.loads((base/'Field/Before/frames.json').read_text())
    views=json.loads((base/'Field/cameras.json').read_text())
    assert len(views)==18
    files.extend('Field/new-'+tag+'.png' for tag in views)
    for id_ in sorted({view['id'] for view in views.values()}):
        files.extend('Field/Before/'+name for name in before[id_])
if (base/'Trucks/index.html').exists():
    files.extend(['Trucks/index.html','Trucks/cameras.json','Trucks/Before/frames.json'])
    before=json.loads((base/'Trucks/Before/frames.json').read_text())
    views=json.loads((base/'Trucks/cameras.json').read_text())
    assert len(views)==19
    files.extend('Trucks/new-'+tag+'.png' for tag in views)
    for id_ in sorted({view['id'] for view in views.values()}):
        files.extend('Trucks/Before/'+name for name in before[id_])
if (base/'Cabins/index.html').exists():
    files.extend(['Cabins/index.html','Cabins/cameras.json','Cabins/Before/frames.json'])
    before=json.loads((base/'Cabins/Before/frames.json').read_text())
    views=json.loads((base/'Cabins/cameras.json').read_text())
    assert len(views)==20
    files.extend('Cabins/new-'+tag+'.png' for tag in views)
    for id_ in sorted({view['id'] for view in views.values()}):
        files.extend('Cabins/Before/'+name for name in before[id_])
if (base/'Carriers/index.html').exists():
    files.extend(['Carriers/index.html','Carriers/cameras.json','Carriers/Before/frames.json'])
    before=json.loads((base/'Carriers/Before/frames.json').read_text())
    views=json.loads((base/'Carriers/cameras.json').read_text())
    assert len(views)==72
    files.extend('Carriers/new-'+tag+'.png' for tag in views)
    revised=[e['id'] for e in manifest if (e.get('shapeStudy') or e.get('finishStudy','')).startswith(('Carriers/','Portraits/','Crests/'))]
    assert len(revised)==41
    for key in revised:
        files.extend('Carriers/Before/'+name for name in before[key])
if (base/'Portraits/index.html').exists():
    files.extend(['Portraits/lines.html','Portraits/index.html','Portraits/cameras.json','Portraits/Before/frames.json'])
    before=json.loads((base/'Portraits/Before/frames.json').read_text())
    views=json.loads((base/'Portraits/cameras.json').read_text())
    assert len(views)==50
    files.extend('Portraits/new-'+tag+'.png' for tag in views)
    files.extend('Portraits/old-'+tag+'.png' for tag,v in views.items() if v['source'].startswith(('studies/','profiles/','lines/')))
    for key in ('t72','t64','sk105','m1','m60a3','leopard1','leopard2','t55','t55_rebels','bmp1','bmp1_warsaw_pact','bmp2','marder','btr60','btr60_rebels','m2','m3','m113','saurer_4k4f','btr70'):
        files.extend('Portraits/Before/'+name for name in before[key])
        files.append('Orbit/previous/'+key+'.js')
if (base/'Crests/index.html').exists():
    files.extend(['Crests/index.html','Crests/cameras.json','Crests/exhibit.json','Crests/Before/frames.json'])
    before=json.loads((base/'Crests/Before/frames.json').read_text())
    views=json.loads((base/'Crests/cameras.json').read_text())
    assert len(views)==63 and len(before)==30
    for tag in views:
        files.extend('Crests/'+prefix+tag+'.png' for prefix in ('old-','new-'))
    for key,names in before.items():
        files.extend('Crests/Before/'+name for name in names)
        prior='Orbit/previous/'+key+'.js'
        if prior not in files:
            files.append(prior)
if (base/'Forms/index.html').exists():
    files.extend(['Forms/index.html','Forms/cameras.json','Forms/Before/frames.json'])
    files.extend('Forms/'+name+'.png' for name in ('radars','vehicles','props') if (base/'Forms'/(name+'.png')).is_file())
    before=json.loads((base/'Forms/Before/frames.json').read_text())
    views=json.loads((base/'Forms/cameras.json').read_text())
    assert len(views)==63 and len(before)==21
    for tag in views:
        files.extend('Forms/'+prefix+tag+'.png' for prefix in ('old-','new-'))
    for key,names in before.items():
        files.extend('Forms/Before/'+name for name in names)
        files.append('Forms/clay-'+key+'.png')
        prior='Orbit/previous/'+key+'.js'
        if prior not in files:files.append(prior)
if (base/'Enamel/index.html').exists():
    files.extend(['Enamel/index.html','Enamel/cameras.json','Enamel/Before/frames.json'])
    files.extend('Enamel/'+name+'.png' for name in ('osa-study','strela-study','props-study') if (base/'Enamel'/(name+'.png')).is_file())
    before=json.loads((base/'Enamel/Before/frames.json').read_text())
    views=json.loads((base/'Enamel/cameras.json').read_text())
    assert len(views)==34 and len(before)==9
    for tag in views:
        files.extend('Enamel/'+prefix+tag+'.png' for prefix in ('old-','new-'))
    for key,names in before.items():
        files.extend('Enamel/Before/'+name for name in names)
        files.append('Enamel/clay-'+key+'.png')
        prior='Orbit/previous/'+key+'.js'
        if prior not in files:files.append(prior)
if (base/'Glazing/index.html').exists():
    files.extend(['Glazing/index.html','Glazing/cameras.json','Glazing/windows.json','Glazing/Before/frames.json'])
    files.extend('Glazing/'+name+'.png' for name in ('osa-study','props-study') if (base/'Glazing'/(name+'.png')).is_file())
    before=json.loads((base/'Glazing/Before/frames.json').read_text())
    views=json.loads((base/'Glazing/cameras.json').read_text())
    assert len(views)==37 and len(before)==7
    for tag in views:
        files.extend('Glazing/'+prefix+tag+'.png' for prefix in ('old-','new-'))
    for key,names in before.items():
        files.extend('Glazing/Before/'+name for name in names)
        files.append('Glazing/clay-'+key+'.png')
        prior='Orbit/previous/'+key+'.js'
        if prior not in files:files.append(prior)
if (base/'Profile/index.html').exists():
    files.extend(['Profile/index.html','Profile/cameras.json','Profile/registration.json','Profile/Before/frames.json'])
    files.extend('Profile/'+name+'.png' for name in ('osa-study','props-study') if (base/'Profile'/(name+'.png')).is_file())
    before=json.loads((base/'Profile/Before/frames.json').read_text())
    views=json.loads((base/'Profile/cameras.json').read_text())
    assert len(views)==46 and len(before)==7
    for tag in views:
        files.extend('Profile/'+prefix+tag+'.png' for prefix in ('old-','new-'))
    for key,names in before.items():
        files.extend('Profile/Before/'+name for name in names)
        files.append('Profile/clay-'+key+'.png')
        prior='Orbit/previous/'+key+'.js'
        if prior not in files:files.append(prior)
if (base/'Motion/index.html').exists():
    files.extend(['Motion/index.html','Motion/verified.json'])
    files.extend(p.relative_to(base).as_posix() for pat in ('UE/gallery_*.png','kub_*.png')
                 for p in (base/'Motion').glob(pat))
    for p in (base/'Orbit/previous').glob('*.js'):
        old=p.relative_to(base).as_posix()
        if old not in files:files.append(old)
for row in manifest:
    key=row['id']
    files.extend([key+'.png',key+'.blend',key+'.glb','Original/'+key+'.png','Orbit/'+key+'.js'])
    assert len(row['frames'])==2
    files.extend('Detail/'+name for name in row['frames'])
if (base/'Studio/portable.html').is_file():
    if (base/'Studio/fleet.html').exists():
        files.extend(['Studio/fleet.html','Studio/verified.json'])
        files.extend(p.relative_to(base).as_posix() for p in (base/'Studio/UE').glob('gallery_*.png'))
    files.extend('Studio/'+f for f in ('index.html','mission.json','stage.json','clips.json','cameras.json'))
    files.extend('Studio/'+p.name for p in (base/'Studio').glob('*.png'))
    files.extend('Studio/'+q['file'] for q in json.loads((base/'Studio/mission.json').read_text()))
    for key in ('pu12m','kub_launcher','kub_transloader'):
        previous='Orbit/previous/'+key+'.js'
        if previous not in files:files.append(previous)
assert len(set(files))==len(files)
import sys
dest=(Path(sys.argv[1]) if len(sys.argv)>1 else base.parent)/'Pannonia-Motion-Fleet.zip'
with ZipFile(dest,'w') as z:
    for name in files:
        src=base/('Studio/portable.html' if name=='Studio/index.html' else name)
        assert src.is_file() and src.stat().st_size>0
        z.write(src,'Fleet/'+name,compress_type=ZIP_STORED if src.suffix in ('.png','.blend') else ZIP_DEFLATED,compresslevel=2)
with ZipFile(dest) as z:
    assert z.testzip() is None
print('Verified',len(files),'files in',dest.name,dest.stat().st_size)
