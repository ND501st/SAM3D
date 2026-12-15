"""Small metre-space mesh builder for the Pannonia scenery props."""
import json
import math
from collections import defaultdict
from contextlib import contextmanager
from functools import lru_cache
from pathlib import Path
import struct
import numpy as np
from surfaces import SURFACES

ROOT = Path(__file__).resolve().parents[3]
ART = ROOT / 'art/pannonia-props'
TAU = math.tau
parts = {}
frame = (0, 0, 0, 1, 0)
group = 'Structure'


def start():
    parts.clear()
    section('Structure')


def section(name):
    global group
    group = name
    parts.setdefault(name, defaultdict(lambda: [[], []]))


def point(p):
    a, b, h, c, s = frame
    x, y, z = p
    return a + c * x - s * y, b + s * x + c * y, h + z


@contextmanager
def local(x=0, y=0, z=0, angle=0):
    """Right-handed frame. Looking at the front wall, +X is right and -Y is out."""
    global frame
    old = frame
    theta = math.atan2(old[4], old[3]) + math.radians(angle)
    frame = (*point((x, y, z)), math.cos(theta), math.sin(theta))
    try:
        yield
    finally:
        frame = old


def plus(a, b):
    return tuple(x + y for x, y in zip(a, b))


def diff(a, b):
    return tuple(x - y for x, y in zip(a, b))


def mul(a, t):
    return tuple(x * t for x in a)


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def cross(a, b):
    x, y, z = a
    u, v, w = b
    return y * w - z * v, z * u - x * w, x * v - y * u


def length(a):
    return math.sqrt(dot(a, a))


def unit(a):
    return mul(a, 1 / length(a))


@lru_cache(maxsize=2048)
def linear(code):
    return tuple(((int(code[i:i + 2], 16) / 255 + .055) / 1.055)**2.4 for i in (0, 2, 4))


def shade(mat, amount):
    return mat[0], mat[1], amount * (mat[2] if len(mat) > 2 else 1)


def face(verts, mat, uv=None):
    """Convex polygons with an independent planar metric projection per face."""
    vs = [point(v) for v in verts]
    n = unit(cross(diff(vs[1], vs[0]), diff(vs[2], vs[0])))
    if uv is None:
        u = unit(cross((0, 0, 1), n)) if abs(n[2]) < .9999 else (1, 0, 0)
        v = cross(n, u)
        uv = [(dot(p, u), dot(p, v)) for p in vs]
    name = mat[0]
    if name in ('oak','bark') and len(vs)==4:
        # Align the fibres with the length of each plank or pole.
        edge = max((diff(vs[(j+1)%4],vs[j]) for j in range(4)), key=length)
        u = unit(edge)
        v = cross(n,u)
        uv = [(dot(p,u),dot(p,v)) for p in vs]
    sx, sy = SURFACES[name][:2]
    rgb = linear(mat[1])
    amount = mat[2] if len(mat) > 2 else 1.
    buf, idx = parts[group][name]
    i = len(buf)
    for (x, y, z), (u, v) in zip(vs, uv):
        # Ground splash darkens lower edges. Keep this in COLOR_0, independent of tiling.
        fade = (1 - .24 * max(0, 1 - z / .19)) * amount
        buf.append((x, z, -y, n[0], n[2], -n[1], u / sx, -v / sy,
                    *[min(1., c * fade) for c in rgb], 1.))
    for k in range(1, len(vs) - 1):
        idx.extend((i, i + k, i + k + 1))


def prism(ring, offset, mat):
    """ring faces outwards, offset goes into the solid."""
    back = [plus(p, offset) for p in ring]
    face(ring, mat)
    face(back[::-1], mat)
    for i, a in enumerate(ring):
        face([a, back[i], back[(i + 1) % len(ring)], ring[(i + 1) % len(ring)]], mat)


def box(x, y, z, w, d, h, mat):
    assert min(w, d, h) > 0, (w, d, h)
    prism([(x + sx * w / 2, y + sy * d / 2, z + h / 2) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))], (0, 0, -h), mat)


def beam(a, b, width, mat, depth=None):
    normal = unit(diff(b, a))
    ref = (0, 0, 1) if abs(normal[2]) < .9999 else (0, 1, 0)
    along = mul(unit(cross(ref, normal)), width / 2)
    up = mul(unit(cross(normal, along)), (depth or width) / 2)
    prism([plus(b, plus(mul(along, s), mul(up, t))) for s, t in ((-1, -1), (1, -1), (1, 1), (-1, 1))], diff(a, b), mat)


def pipe(a, b, r, mat, n=10, top=None):
    normal = unit(diff(b, a))
    ref = (0, 0, 1) if abs(normal[2]) < .99 else (0, 1, 0)
    u = unit(cross(normal, ref))
    v = cross(normal, u)
    circle = [plus(mul(u, math.cos(i * TAU / n)), mul(v, math.sin(i * TAU / n))) for i in range(n)]
    top = top if top else r
    base = [plus(a, mul(c, r)) for c in circle]
    cap = [plus(b, mul(c, top)) for c in circle]
    face(base[::-1], mat)
    face(cap, mat)
    step = TAU * (r + top) * .5 / n
    h = length(diff(a, b))
    for i in range(n):
        j = (i + 1) % n
        face([base[i], base[j], cap[j], cap[i]], mat,
             [(i * step, 0), ((i + 1) * step, 0), ((i + 1) * step, h), (i * step, h)])


def drum(x, y, z, r, h, mat, n=16, top=None):
    pipe((x, y, z), (x, y, z + h), r, mat, n, top)


def save(key):
    """Write self-contained GLB with editable named components and no external paths."""
    data = bytearray()
    gltf = {'asset': {'version': '2.0', 'generator': 'SAM3D Pannonia / scenery props'},
            'scene': 0, 'scenes': [{'name': key, 'nodes': [0]}],
            'nodes': [{'name': key, 'children': []}],
            'meshes': [], 'materials': [], 'accessors': [], 'bufferViews': [],
            'textures': [], 'images': []}

    def add(table, elem):
        gltf[table].append(elem)
        return len(gltf[table]) - 1

    def chunk(raw, **spec):
        data.extend(bytes(-len(data) % 4))
        idx = add('bufferViews', dict(buffer=0, byteOffset=len(data), byteLength=len(raw), **spec))
        data.extend(raw)
        return idx

    def texture(name, kind):
        stem = name + '_' + kind
        raw = (ART / f'textures/{stem}.png').read_bytes()
        src = add('images', dict(name=stem, bufferView=chunk(raw), mimeType='image/png'))
        return {'index': add('textures', dict(source=src))}

    @lru_cache(None)
    def material(name):
        attrs = dict(baseColorTexture=texture(name, 'Color'), metallicFactor=SURFACES[name][3],
                     metallicRoughnessTexture=texture(name, 'MR'))
        return add('materials', dict(name='PNP_' + name, pbrMetallicRoughness=attrs, normalTexture=texture(name, 'Normal')))

    bounds = []
    count = 0
    for label, prims in parts.items():
        batch = []
        for name, (verts, indices) in prims.items():
            array = np.array(verts, dtype='<f4')
            index = np.array(indices, dtype='<u4')
            triangles = array[index.reshape((-1, 3))]

            def area(t):
                return np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
            assert np.isfinite(array).all()
            assert np.all((area(triangles[:, :, :3]) * triangles[:, 0, 3:6]).sum(axis=1) > 1e-10), (key, label, name)
            assert np.all(np.abs(np.linalg.det(triangles[:, 1:, 6:8] - triangles[:, :1, 6:8])) > 1e-11), (key, label, name, 'UV')
            count += len(indices) // 3
            stream = chunk(array.tobytes(), target=34962, byteStride=48)
            attrs = {}
            for attr, off, dim in [('POSITION', 0, 3), ('NORMAL', 12, 3), ('TEXCOORD_0', 24, 2), ('COLOR_0', 32, 4)]:
                extras = {}
                if attr == 'POSITION':
                    extras = dict(min=array[:, :3].min(axis=0).tolist(), max=array[:, :3].max(axis=0).tolist())
                    bounds.extend((extras['min'], extras['max']))
                attrs[attr] = add('accessors', dict(bufferView=stream, byteOffset=off, count=len(verts),
                                                    componentType=5126, type=f'VEC{dim}', **extras))
            idx = add('accessors', dict(bufferView=chunk(index.tobytes(), target=34963), count=len(indices),
                                        componentType=5125, type='SCALAR'))
            batch.append(dict(attributes=attrs, indices=idx, material=material(name)))
        if batch:
            mesh = add('meshes', dict(name=label, primitives=batch))
            gltf['nodes'][0]['children'].append(add('nodes', dict(name=label, mesh=mesh)))
    assert abs(np.min(bounds, axis=0)[1]) < .0001, (key, 'base must sit on grade')
    data.extend(bytes(-len(data) % 4))
    gltf['buffers'] = [dict(byteLength=len(data))]
    meta = json.dumps(gltf, separators=(',', ':')).encode()
    meta += b' ' * (-len(meta) % 4)
    target = ART / 'models' / f'{key}.glb'
    target.parent.mkdir(exist_ok=True)
    with target.open('wb') as f:
        f.write(struct.pack('<4sIII4s', b'glTF', 2, len(meta) + len(data) + 28, len(meta), b'JSON'))
        f.write(meta)
        f.write(struct.pack('<I4s', len(data), b'BIN\0'))
        f.write(data)
    dims = np.ptp(bounds, axis=0)[[0, 2, 1]]
    print(key, count, 'triangles', np.round(dims, 2), flush=True)
    return {'model': target.relative_to(ART).as_posix(), 'triangles': count,
            'size_m': np.round(dims, 3).tolist(), 'parts': len(gltf['meshes'])}
