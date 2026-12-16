"""A portable subset of the project with all animation sources and no runtime binaries."""
from pathlib import Path
import json,sys
from zipfile import ZipFile,ZIP_DEFLATED,ZIP_STORED
root=Path(__file__).resolve().parents[1]
base=root/'out/Fleet'
rows=json.loads((base/'Motion/verified.json').read_text(encoding='utf8'))
names={r['id']:r['name'] for r in rows}
assert len(names)==70
compare=['kub_launcher','kub_transloader']
links={k:'Motion/index.html#'+k for k in names}
files=['Motion/index.html','Motion/verified.json','Orbit/paint.js','Orbit/index.html']
for k in names:
    files.extend([k+'.glb',k+'.blend','Orbit/'+k+'.js'])
for row in rows:
    files.extend('Motion/'+file for file in row['views'])
for k in compare:
    files.append('Orbit/previous/'+k+'.js')
    for view in ('side','front','rear','top'):
        for rev in ('old','new'):
            files.extend(f'Motion/{k}-{rev}-{view}-{mode}.png' for mode in (0,2))
assert len(set(files))==len(files)
dest=Path(sys.argv[1])/'Pannonia-Motion-70.zip'
with ZipFile(dest,'x') as z:
    z.writestr('Fleet/index.html','<!doctype html><meta charset=utf-8><meta http-equiv="refresh" content="0;url=Motion/index.html"><a href="Motion/index.html">Open review</a>')
    z.writestr('Fleet/Orbit/list.js','const models='+json.dumps(names)+';const versions='+json.dumps(compare)+';const studies='+json.dumps(links))
    z.write(root/'docs/scenery/MOTION.md','Fleet/README.md')
    for entry in files:
        file=base/entry
        assert file.stat().st_size>0
        z.write(file,'Fleet/'+entry,compress_type=ZIP_STORED if file.suffix in ('.png','.blend') else ZIP_DEFLATED,compresslevel=2)
with ZipFile(dest) as z:
    assert z.testzip() is None and len(z.namelist())==len(files)+3
    print('Verified',len(z.namelist()),'entries.',dest.stat().st_size,'bytes')
