"""Bundle the complete animation review. Omit local photos, machine paths and editor logs."""
from pathlib import Path
from zipfile import ZipFile,ZIP_STORED,ZIP_DEFLATED
import sys,json
root=Path(__file__).resolve().parents[1]
base=root/'out/Fleet'
studio=base/'Studio'
dest=Path(sys.argv[1])/'Pannonia-Studio-70.zip'
items=json.loads((studio/'verified.json').read_text(encoding='utf8'))
models={r['id']:r['name'] for r in items}
stage=json.loads((studio/'stage.json').read_text(encoding='utf8'))
mission=json.loads((studio/'mission.json').read_text(encoding='utf8'))
assert len(models)==len(stage)==70 and len(mission)==18
revised=['pu12m','kub_launcher','kub_transloader']
links={k:('Studio/index.html#' if k in revised else 'Studio/fleet.html#')+k for k in models}
files=['Studio/'+name for name in ('clips.json','verified.json','stage.json','fleet.html','mission.json','cameras.json')]
files+=['Studio/'+f['file'] for f in mission]
files+=['Studio/'+f for r in items for f in r['views']]
files+=['Studio/'+p.name for p in studio.glob('*.png')]
files+=['Orbit/paint.js','Orbit/index.html']
files+=['Orbit/previous/'+k+'.js' for k in revised]
for key in models:files.extend([key+'.glb',key+'.blend','Orbit/'+key+'.js'])
assert len(files)==len(set(files))
def copy(z,file,entry):
    assert file.stat().st_size>0
    z.write(file,entry,compress_type=ZIP_STORED if file.suffix in ('.png','.blend') else ZIP_DEFLATED,compresslevel=2)
with ZipFile(dest,'x') as z:
    z.writestr('Fleet/index.html','<!doctype html><meta charset=utf-8><meta http-equiv="refresh" content="0;url=Studio/index.html"><a href="Studio/index.html">Open review</a>')
    z.writestr('Fleet/Orbit/list.js','const models='+json.dumps(models)+';const versions='+json.dumps(revised)+';const studies='+json.dumps(links))
    z.write(root/'docs/scenery/STUDIO.md','Fleet/README.md')
    portable=(studio/'portable.html').read_text(encoding='utf8')
    assert 'file:///' not in portable.lower()
    z.writestr('Fleet/Studio/index.html',portable)
    for f in files:copy(z,base/f,'Fleet/'+f)
with ZipFile(dest) as z:
    assert z.testzip() is None and len(z.namelist())==len(files)+4
    print(len(z.namelist()),'entries verified',dest.stat().st_size,'bytes')
