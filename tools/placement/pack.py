"""Bake the Pannonia art into shared material slices, LODs and simple collision.
Run at the repository root with NumPy and Pillow. No map instances are authored here.
"""
import hashlib
import io
import json
from pathlib import Path
import struct

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'build/placement/runtime'
SLICES = OUT / 'slices'


def read_glb(path):
    with path.open('rb') as src:
        magic, version, length, n, kind = struct.unpack('<4sIII4s', src.read(20))
        if magic != b'glTF' or version != 2 or kind != b'JSON' or path.stat().st_size != length:
            raise ValueError(path)
        doc = json.loads(src.read(n))
        n, kind = struct.unpack('<I4s', src.read(8))
        assert kind == b'BIN\x00'
        block = src.read(n)

    def accessor(idx):
        a = doc['accessors'][idx]
        v = doc['bufferViews'][a['bufferView']]
        t = np.dtype({5121:'u1',5123:'<u2',5125:'<u4',5126:'<f4'}[a['componentType']])
        w = {'SCALAR':1, 'VEC2':2, 'VEC3':3, 'VEC4':4}[a['type']]
        values = np.ndarray((a['count'], w), t, block, v.get('byteOffset',0)+a.get('byteOffset',0),
                            (v.get('byteStride', w*t.itemsize), t.itemsize))
        if a.get('normalized'):
            return values.astype('f') / np.iinfo(t).max
        return values

    def texture(ref):
        if not ref:
            return None
        im = doc['images'][doc['textures'][ref['index']]['source']]
        view = doc['bufferViews'][im['bufferView']]
        start = view.get('byteOffset',0)
        return block[start:start+view['byteLength']]

    return doc, accessor, texture


def image(raw, default, width):
    if raw is None:
        return Image.new('RGBA',(width,width),default)
    with Image.open(io.BytesIO(raw)) as im:
        return im.convert('RGBA').resize((width,width), Image.Resampling.LANCZOS)


def save_slice(group, index, channels):
    for label, im in zip(('A','N','O'), channels):
        im.save(SLICES / f'{group}{index:03d}_{label}.png', compress_level=1)


def material(bank, m, texture):
    p = m['pbrMetallicRoughness']
    base, normal, orm = [texture(x) for x in (p.get('baseColorTexture'), m.get('normalTexture'),
                                             p.get('metallicRoughnessTexture'))]
    metal, rough = p.get('metallicFactor',1), p.get('roughnessFactor',1)
    key = tuple(hashlib.sha256(x or b'').digest() for x in (base,normal,orm)) + (metal,rough)
    if key not in bank:
        i = bank[key] = len(bank)
        ao, r, b, _ = image(orm,'white',256).split()
        if not m.get('occlusionTexture'):
            ao = Image.new('L',ao.size,255)
        packed = Image.merge('RGB',(ao,r.point(lambda x:x*rough),b.point(lambda x:x*metal)))
        save_slice('G',i,[image(base,'white',256),image(normal,(128,128,255,255),256),packed])
    return bank[key], p.get('baseColorFactor',[1,1,1,1])[:3]


def geometry(path, bank):
    doc, get, tex = read_glb(path)
    if any(set(n) & {'matrix','translation','rotation','scale'} for n in doc['nodes']):
        raise ValueError(f'Unbaked node transform in {path}')
    mats = [material(bank, m, tex) for m in doc['materials']]
    # Shared with M_PannoniaPowered. A bank reorder must never light e.g. plaster.
    for m,(index,_) in zip(doc['materials'],mats):
        expected={'PN_glass':16,'PNP_china':8}.get(m.get('name'))
        if expected is not None and expected!=index:
            raise ValueError(f"Unexpected lighting slice in {path}: {index} instead of {expected}")
    vertices, faces, start = [], [], 0
    for mesh in doc['meshes']:
        for part in mesh['primitives']:
            a = part['attributes']
            pos, norm = get(a['POSITION']), get(a['NORMAL'])
            colours = get(a['COLOR_0'])[:,:3] if 'COLOR_0' in a else np.ones_like(pos)
            uv = get(a['TEXCOORD_0']) if 'TEXCOORD_0' in a else np.zeros((len(pos),2))
            layer, factor = mats[part['material']]
            # glTF +Z points to the front. Unreal local +Y points to the
            # right of local +X. The reflection changes the index winding.
            vertices.append(np.column_stack((pos[:,[0,2,1]], norm[:,[0,2,1]], colours*factor,
                                             uv, np.full(len(pos), layer))))
            faces.append(get(part['indices']).reshape(-1,3)[:,[0,2,1]].astype('i') + start)
            start += len(pos)
    return np.vstack(vertices).astype('<f4'), np.vstack(faces)


def simplify(v, f, cells):
    # Preserve per-face colour, material, hard normals and UV seams. Only
    # merge spatial positions and remove collapsed and duplicate triangles.
    xyz = v[:,:3]
    unit = np.ptp(xyz,axis=0).max() / cells
    q = np.rint((xyz - xyz.min(0)) / unit).astype('i')
    k = (q[:,0]*(cells+1)+q[:,1])*(cells+1)+q[:,2]
    _, inv = np.unique(k,return_inverse=True)
    inv = inv.reshape(-1)
    tri = np.sort(inv[f],axis=1)
    keep = np.where((tri[:,0]!=tri[:,1]) & (tri[:,1]!=tri[:,2]))[0]
    if not len(keep):
        return v,f
    order = np.unique(tri[keep],axis=0,return_index=True)[1]
    ids,new = np.unique(f[keep[order]],return_inverse=True)
    reduced = v[ids].copy()
    n = np.bincount(inv)
    for i in range(3):
        reduced[:,i] = (np.bincount(inv, xyz[:,i])/n)[inv[ids]]
    return reduced, new.reshape(-1,3)


def boxes(v, f, key, name):
    # Occupied cells projected from the lower body. Independent spans leave
    # passageways and overhangs clear. Flat decals never acquire collision.
    xyz = v[:,:3]
    lo, hi = xyz.min(0), xyz.max(0)
    size = hi-lo
    if size[2] < .10 or any(s in name for s in ('spill','patch','decal','mat_')):
        return []
    if any(s in name for s in ('gate','archway','portal','carport','shelter','canopy','pergola','gantry','arcade','shed','rack','porch')):
        # Preserve openings, using spans of actual low components.
        tri = xyz[f]
        low = tri[tri[:,:,2].min(1) < min(size[2]*.15,.30)]
        mask = np.zeros((10,10),bool)
        for a in low:
            xy = ((a[:,:2]-lo[:2])/np.maximum(.001,size[:2])*9.99).astype(int)
            u,w = xy.min(0)
            x,y = xy.max(0)
            mask[u:x+1,w:y+1]=True
        out=[]
        while mask.any():
            i,j=np.argwhere(mask)[0]
            x,y=i+1,j+1
            while x<10 and mask[x,j]:x+=1
            while y<10 and mask[i:x,y].all():y+=1
            mask[i:x,j:y]=False
            out.append([*(lo[:2]+size[:2]*[(i+x)/20,(j+y)/20]),size[2]*.46,
                        *(size[:2]*[(x-i)/10,(y-j)/10]),size[2]*.92])
        return out
    if any(s in name for s in ('pole','sign','lamp','post_','flagstaff')):
        size[:2]=np.minimum(size[:2],.19)
    if key[0]=='B':
        size *= [.94,.94,.83]
    return [[*((lo[:2]+hi[:2])*.5),size[2]*.5,*size]]


def bake_models():
    bank = {}
    stats = {}
    for family, folder in [('P','pannonia-props'),('B','pannonia')]:
        root = ROOT/'art'/folder
        for a in json.loads((root/'catalogue.json').read_text(encoding='utf8'))['models']:
            key = family + f"{a['number']:03d}"
            v,f = geometry(root/a['model'],bank)
            assert np.isfinite(v).all() and len(f)==a['triangles'], key
            bounds = boxes(v,f,key,a['id'])
            lods = [(v,f),simplify(v,f,32),simplify(v,f,10)]
            with (OUT/(key+'.mesh')).open('wb') as dest:
                dest.write(struct.pack('<4sII',b'PNM2',len(bounds),len(lods)))
                dest.write(np.array(bounds,dtype='<f4').tobytes())
                for vertices, triangles in lods:
                    dest.write(struct.pack('<II',len(vertices),len(triangles)))
                    dest.write(vertices.astype('<f4').tobytes())
                    dest.write(triangles.astype('<u4').tobytes())
            stats[key] = [len(bounds)] + [len(t) for _,t in lods]
    print(len(bank),'shared mesh material slices')
    print('collision and triangle totals',np.sum(list(stats.values()),axis=0))
    (OUT/'meshes.json').write_text(json.dumps(stats,indent=1))


def bake_roads():
    root = ROOT/'art/pannonia-roads'
    for a in json.loads((root/'catalogue.json').read_text(encoding='utf8'))['materials']:
        def layer(name):
            return image((root/a['maps'][name]).read_bytes(),'white',512)
        packed = layer('ORM')
        packed.putalpha(layer('Height').getchannel('R'))
        save_slice('R',a['number']-1,[layer('BaseColor'),layer('NormalGL'),packed])


if __name__ == '__main__':
    SLICES.mkdir(exist_ok=True,parents=True)
    bake_models()
    bake_roads()
