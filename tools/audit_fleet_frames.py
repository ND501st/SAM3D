"""Bind editor stills to asset IDs only after checking the actual gallery render log."""
import json
import re
import hashlib
import sys
from pathlib import Path
import numpy as np
from PIL import Image

root=Path(__file__).resolve().parents[1]
folder=root/'out/Fleet/Detail'
log=Path(sys.argv[1]) if len(sys.argv)>1 else root/'unreal/SAM3D/Saved/Logs/SAM3D.log'
text=log.read_text(encoding='utf8',errors='replace')
expected=set(json.loads((root/'docs/scenery/fleet_photos.json').read_text(encoding='utf8'))['assets'])
mapping={}
hashes=set()
assert 'Model gallery: done' in text,'Gallery still running or log missing'
for line in text.splitlines():
    if 'M_FieldFinish' in line and ('Failed to compile' in line or 'Error:' in line):
        raise ValueError(line)
    match=re.search(r'LogSAM3D: FleetReview (\d+) (\S+) (\S+) (\S+)',line)
    if not match:
        continue
    first,key,mesh,material=match.groups()
    assert key in expected and key not in mapping,key
    # FName replaces a trailing numeric suffix when generating a unique object name.
    stem=re.sub(r'\_\d+$','',key)
    assert re.fullmatch('SM_Pannonia_fleet_'+re.escape(stem)+r'_\d+',mesh) and material=='M_FieldFinish',line
    mapping[key]=[]
    for i in range(int(first),int(first)+2):
        path=folder/f'gallery_{i:02d}.png'
        with Image.open(path) as im:
            pixels=np.asarray(im.convert('RGB'))
        assert pixels.shape[1]>=800 and pixels.shape[0]>=450,path
        digest=hashlib.sha256(pixels).digest()
        assert digest not in hashes,path
        hashes.add(digest)
        h,w=pixels.shape[:2]
        centre=pixels[h//4:-h//4,w//4:-w//4]
        assert np.std(centre.astype('f').mean(axis=2))>2,path
        mapping[key].append(path.name)
assert set(mapping)==expected,expected-set(mapping)
(folder/'frames.json').write_text(json.dumps(mapping,indent=2),encoding='utf8')
print(len(mapping),'fleet meshes with the field material and',len(hashes),'distinct editor captures')
