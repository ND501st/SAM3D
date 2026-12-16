"""Check all seven subject pairs against their engine bindings independently of the rest of the fleet."""
import hashlib,json,re,sys
from pathlib import Path
import numpy as np
from PIL import Image

folder=Path(sys.argv[1])
text=Path(sys.argv[2]).read_text(encoding='utf8',errors='replace')
expected=json.loads((folder.parent/'Before/frames.json').read_text(encoding='utf-8-sig'))
assert len(expected)==7
seen=set()
for key,names in expected.items():
    hit=re.findall(r'LogSAM3D: FleetReview (\d+) '+re.escape(key)+r' SM_Pannonia_fleet_'+re.escape(key)+r'_\d+ M_FieldFinish',text)
    assert len(hit)==1,(key,hit)
    assert names==[f'gallery_{int(hit[0])+j:02d}.png' for j in range(2)]
    for name in names:
        with Image.open(folder/name) as image, Image.open(folder.parent/'Before'/name) as before:
            assert image.size==before.size==(1600,900)
            pixels=np.asarray(image.convert('RGB'))
            assert pixels[224:676,400:1200].std()>2
            delta=abs(pixels.astype('i2')-np.asarray(before.convert('RGB'))).max(2)
            assert np.count_nonzero(delta>5)>100,name
            seen.add(hashlib.sha256(pixels).digest())
    print(key,'verified')
assert len(seen)==14
print('14 unique captures with the field material and visible changes')
