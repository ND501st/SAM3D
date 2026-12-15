"""Check every generated mesh, collision envelope, LOD, and material slice."""
import json
import struct
from pathlib import Path

import numpy as np
from PIL import Image

from pack import OUT, ROOT, SLICES


def inspect(key, expected, layers):
    source = OUT / (key + '.mesh')
    with source.open('rb') as f:
        magic, hulls, count = struct.unpack('<4sII', f.read(12))
        assert magic == b'PNM2' and count == 3 and hulls <= 128, key
        boxes = np.fromfile(f, '<f4', hulls*6).reshape(hulls, 6)
        assert np.isfinite(boxes).all() and (boxes[:,3:] > 0).all(), key
        triangles = []
        for level in range(count):
            n, m = struct.unpack('<II', f.read(8))
            v = np.fromfile(f, '<f4', n*12).reshape(n,12)
            tri = np.fromfile(f, '<u4', m*3).reshape(m,3)
            assert n and m and np.isfinite(v).all() and tri.max() < n, key
            assert (v[:,11] >= 0).all() and v[:,11].max() < layers, key
            if level == 0:
                assert m == expected['triangles'], key
                assert np.allclose(np.ptp(v[:,:3],axis=0),expected['size_m'],atol=.0011),key
                assert abs(float(v[:,2].min()))<.001, key
            assert m <= expected['triangles'], key
            triangles.append(m)
        assert not f.read(1), key
    return [hulls,*triangles]


def main():
    layers = len(list(SLICES.glob('G???_A.png')))
    for family,count,side in [('G',layers,256),('R',72,512)]:
        for index in range(count):
            for suffix in 'ANO':
                with Image.open(SLICES / f'{family}{index:03d}_{suffix}.png') as image:
                    assert image.size == (side,side)
                    image.verify()
    results = {}
    for family,folder in [('B','pannonia'),('P','pannonia-props')]:
        catalog = json.loads((ROOT/'art'/folder/'catalogue.json').read_text(encoding='utf8'))
        for item in catalog['models']:
            key = f"{family}{item['number']:03d}"
            results[key] = inspect(key,item,layers)
    assert results == json.loads((OUT/'meshes.json').read_text()) and len(results)==300
    print('Verified 300 mesh files, 900 LODs,', layers, 'shared mesh materials and 72 road materials.')
    print('Surface-only assets', [k for k,v in results.items() if not v[0]])
    dry = OUT.parent/'kesmark_range/plan.json'
    wet = OUT.parent/'kesmark_range-wet/plan.json'
    if wet.exists() and dry.exists():
        a,b = [json.loads(p.read_text(encoding='utf8')) for p in (dry,wet)]
        assert all(a[k] == b[k] for k in ['hosts','instances','openings','nodes'])
        assert len(a['roads']) == len(b['roads'])
        for x,y in zip(a['roads'],b['roads']):
            assert x['samples'] == y['samples'] and x['edges'] == y['edges']
            if x['asset'] != y['asset']:
                assert (x['asset'],y['asset']) == ('R019','R020')
        print('Wet and dry placement geometry matches.')


if __name__ == '__main__':
    main()
