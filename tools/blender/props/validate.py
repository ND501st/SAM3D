"""Check the exact prop count, glTF payloads and shape uniqueness independently of Blender."""
from collections import Counter
from hashlib import sha256
from pathlib import Path
import json
import struct
import numpy as np

ART = Path(__file__).resolve().parents[3] / 'art/pannonia-props'


def geometry(path, textures):
    glb = path.read_bytes()
    magic, version, size, length, kind = struct.unpack_from('<4sIII4s', glb)
    assert (magic, version, size, kind) == (b'glTF', 2, len(glb), b'JSON')
    meta = json.loads(glb[20:20 + length])
    binary = memoryview(glb)[28 + length:]
    assert struct.unpack_from('<I4s', glb, 20 + length) == (len(binary), b'BIN\0')
    assert meta['buffers'] == [{'byteLength': len(binary)}]
    for im in meta['images']:
        block = meta['bufferViews'][im['bufferView']]
        start = block['byteOffset']
        assert sha256(binary[start:start+block['byteLength']]).digest() == textures[im['name']]
    assert len(meta['images']) == 3 * len(meta['materials'])
    assert meta['nodes'][0]['name'] == path.stem
    assert len(meta['nodes'][0]['children']) == len(meta['meshes'])
    groups = []
    for mesh in meta['meshes']:
        for prim in mesh['primitives']:
            assert set(prim['attributes']) == {'POSITION','TEXCOORD_0','NORMAL','COLOR_0'}
            acc = meta['accessors'][prim['attributes']['POSITION']]
            view = meta['bufferViews'][acc['bufferView']]
            assert view['byteStride'] == 48
            v = np.frombuffer(binary, '<f4', 12*acc['count'], view['byteOffset']).reshape((-1,12))
            idx = meta['accessors'][prim['indices']]
            faces = np.frombuffer(binary, '<u4', idx['count'],
                                  meta['bufferViews'][idx['bufferView']]['byteOffset']).reshape((-1,3))
            assert np.isfinite(v).all() and np.max(faces) < len(v)
            assert np.allclose(np.linalg.norm(v[:,3:6],axis=1), 1)
            assert v[:,8:].max() <= 1 and v[:,8:].min() >= 0
            groups.append(v[faces,:3])
    triangles = np.concatenate(groups)
    bounds = triangles.reshape((-1,3))
    assert abs(bounds[:,1].min()) < .0001
    # Sort vertices within triangles and sort triangles. Ignore paint, UVs, object names and draw order.
    quantized = np.rint(triangles * 10000).astype('<i4')
    order = np.lexsort(quantized.transpose(2,0,1))
    ordered = np.take_along_axis(quantized, order[:,:,None], axis=1).reshape((-1,9))
    canonical = ordered[np.lexsort(ordered.T)]
    fingerprint = sha256(canonical.tobytes()).hexdigest()
    return fingerprint, len(triangles), np.ptp(bounds, axis=0)[[0,2,1]], len(meta['meshes'])


def main():
    entries = json.loads((ART/'catalogue.json').read_text(encoding='utf-8'))['models']
    assert [m['number'] for m in entries] == list(range(1,201))
    assert Counter(m['category'] for m in entries) == {c:20 for c in json.loads((ART/'catalogue.json').read_text(encoding='utf8'))['groups']}
    assert {p.name for p in (ART/'models').glob('*.glb')} == {m['id']+'.glb' for m in entries}
    textures = {p.stem:sha256(p.read_bytes()).digest() for p in (ART/'textures').glob('*.png')}
    assert len(textures) == 36
    shapes = {}
    for model in entries:
        key = model['id']
        assert model['model'] == f'models/{key}.glb'
        shape, count, dims, parts = geometry(ART/model['model'], textures)
        assert shape not in shapes, (key, shapes.get(shape))
        shapes[shape] = key
        assert count == model['triangles'] and parts == model['parts']
        assert np.allclose(dims,model['size_m'],atol=.001), key
    print(len(shapes), 'distinct meshes,', sum(m['triangles'] for m in entries), 'triangles,',
          sum(m['parts'] for m in entries), 'components,', len(textures), 'texture maps')


if __name__ == '__main__':
    main()
