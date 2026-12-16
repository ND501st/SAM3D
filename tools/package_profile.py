"""Package the current seven works as a self-contained review with prior 3D views."""
import json,sys
from pathlib import Path
from zipfile import ZipFile,ZIP_DEFLATED,ZIP_STORED
root=Path(__file__).resolve().parents[1]
base=root/'out/Fleet'
def read(name):
    return json.loads((base/name).read_text(encoding='utf-8-sig'))
frames=read('Profile/Before/frames.json')
manifest={e['id']:e for e in read('audit.json')}
assert len(frames)==7
views=read('Profile/cameras.json')
assert len(views)==46
names={k:manifest[k]['name'] for k in frames}
links={k:manifest[k]['profileStudy'] for k in frames}
files=['Profile/index.html','Profile/registration.json','Profile/Before/frames.json','Profile/cameras.json','Orbit/index.html','Orbit/paint.js']
files.extend('Profile/'+key+'-study.png' for key in ('osa','props'))
for tag in views:
    files.extend('Profile/'+prefix+tag+'.png' for prefix in ('old-','new-'))
for key,shots in frames.items():
    files.extend([key+'.glb',key+'.blend',key+'.png','Orbit/'+key+'.js','Orbit/previous/'+key+'.js','Profile/clay-'+key+'.png'])
    files.extend('Profile/Before/'+name for name in shots)
    files.extend('Detail/'+name for name in manifest[key]['frames'])
assert len(set(files))==len(files)
dest=Path(sys.argv[1])/'Pannonia-Profile-07.zip'
with ZipFile(dest,'x') as z:
    z.writestr('Fleet/index.html','<!doctype html><meta charset=utf-8><meta http-equiv="refresh" content="0;url=Profile/index.html"><a href="Profile/index.html">View studies</a>')
    z.writestr('Fleet/Orbit/list.js','const models='+json.dumps(names)+';const versions='+json.dumps(list(names))+';const studies='+json.dumps(links))
    z.write(root/'docs/scenery/PROFILE.md','Fleet/README.md')
    z.write(root/'docs/scenery/PROFILE_SOURCES.md','Fleet/CREDITS.md')
    for name in files:
        src=base/name
        assert src.stat().st_size>0
        z.write(src,'Fleet/'+name,compress_type=ZIP_STORED if src.suffix in ('.png','.blend') else ZIP_DEFLATED,compresslevel=2)
with ZipFile(dest) as z:
    assert z.testzip() is None
    print('Verified',len(z.namelist()),'files in',dest.name,dest.stat().st_size)
