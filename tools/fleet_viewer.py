"""Prepare local WebGL review files from the checked GLBs. No server or external viewer needed."""
from pathlib import Path
import base64
import json
import struct
import zlib
from shutil import copyfile

root=Path(__file__).resolve().parents[1]
folder=root/'out/Fleet'
dst=folder/'Orbit'
dst.mkdir(exist_ok=True)
assets=json.loads((folder/'audit.json').read_text(encoding='utf8'))
def encode(data):
    return base64.b64encode(data).decode('ascii')

def pack(key,source,target):
    with (source/(key+'.glb')).open('rb') as f:
        header=f.read(20)
        doc=json.loads(f.read(int.from_bytes(header[12:16],'little')))
        f.read(8)
        buf=f.read()
    if source==folder:
        from fleet_web_motion import annotate
        annotate(root,key,doc,buf)
    # Compact the buffer without changing attribute or animation indices.
    storage=bytearray()
    needed={a['bufferView'] for a in doc['accessors']}
    for idx,view in enumerate(doc['bufferViews']):
        if idx not in needed:
            continue
        start=view.get('byteOffset',0)
        storage+=bytes((-len(storage))%4)
        view['byteOffset']=len(storage)
        storage+=buf[start:start+view['byteLength']]
    data={name:doc[name] for name in ('accessors','bufferViews','nodes','meshes','animations','materials')}
    with (target/(key+'.js')).open('w',encoding='utf8') as out:
        out.write('openFleet('+json.dumps(data,separators=(',',':'))+',"'+encode(zlib.compress(storage,3))+'")')

old=dst/'previous'
old.mkdir(exist_ok=True)
versions=[]
import sys
changed=set(sys.argv[1:])
for item in assets:
    key=item['id']
    rebuild=not changed or key in changed or not (dst/(key+'.js')).exists()
    if rebuild:pack(key,folder,dst)
    comparison=folder/'Studio/Before'
    if not (comparison/(key+'.glb')).is_file():
        comparison=folder/'Motion/Before'
    if not (comparison/(key+'.glb')).is_file():
        comparison=folder/'Profile/Before'
    if not (comparison/(key+'.glb')).is_file():
        comparison=folder/'Glazing/Before'
    if not (comparison/(key+'.glb')).is_file():
        comparison=folder/'Enamel/Before'
    if not (comparison/(key+'.glb')).is_file():
        comparison=folder/'Forms/Before'
    if not (comparison/(key+'.glb')).is_file():
        comparison=folder/'Crests/Before'
    if not (comparison/(key+'.glb')).is_file():
        comparison=folder/'Portraits/Before'
    if (comparison/(key+'.glb')).is_file():
        if rebuild or not (old/(key+'.js')).exists():pack(key,comparison,old)
        versions.append(key)
tiles=[encode((root/'build/placement/finish'/('T_Fleet'+key+'.png')).read_bytes()) for key in ('Coat','Masks','Grain')]
(dst/'paint.js').write_text('const tiles='+json.dumps(tiles),encoding='ascii')
(dst/'list.js').write_text('const models='+json.dumps({e['id']:e['name'] for e in assets})+';const versions='+json.dumps(versions)+';const studies='+json.dumps({x['id']:x.get('studioStudy') or x.get('motionStudy') or x.get('profileStudy') or x.get('glazingStudy') or x.get('enamelStudy') for x in assets if x.get('studioStudy') or x.get('motionStudy') or x.get('profileStudy') or x.get('glazingStudy') or x.get('enamelStudy')}),encoding='ascii')
copyfile(root/'tools/fleet_viewer.html',dst/'index.html')
print(len(assets),'interactive previews')
