"""Original repeating architectural surfaces. Pillow and NumPy, no asset downloads.

Texture coordinates in the source geometry are in metres, +v points up the wall.
Maps use the glTF convention (+Y normal maps, G roughness, B metallic).
"""
from pathlib import Path
import numpy as np
from PIL import Image

# Tile size in metres, pixels per side, metallic multiplier.
SURFACES = {
    "render": (3.8, 3.8, 1024, 0),
    "brick": (2.6, 2.4, 1024, 0),
    "clay": (2.16, 2.04, 1024, 0),
    "cast": (3.6, 3.6, 1024, 0),
    "board": (1.5, 2.6, 512, 0),
    "zinc": (2.4, 3.2, 512, .63),
    "glass": (1., 1., 256, .13),
    "enamel": (1., 1., 256, .22),
    "ashlar": (3.36, 2.40, 1024, 0),
    "slate": (2.24, 2.10, 1024, 0),
    "ribbed": (2., 3., 512, .45),
    "shiplap": (2.8, 2.24, 512, 0),
}


def maps(name):
    sx, sy, size, _ = SURFACES[name]
    rng = np.random.default_rng(1985 + list(SURFACES).index(name))
    y, x = (np.indices((size, size), dtype=np.float32) + .5) / size

    def smooth(t):
        f = np.clip(t, 0., 1.)
        return f * f * (3. - 2. * f)

    def noise(u, v=None):
        v = v or u
        a = rng.standard_normal((v, u), dtype=np.float32)
        px, py = x * u, y * v
        i, j = px.astype(int), py.astype(int)
        tx, ty = smooth(px - i), smooth(py - j)
        return ((a[j, i] * (1 - tx) + a[j, (i + 1) % u] * tx) * (1 - ty)
                + (a[(j + 1) % v, i] * (1 - tx) + a[(j + 1) % v, (i + 1) % u] * tx) * ty)

    dust = rng.standard_normal((size, size), dtype=np.float32)
    grit = noise(size // 3) * .65 + dust * .48
    cloud = noise(4) * .39 + noise(9) * .3 + noise(24) * .21 + noise(58) * .15 + noise(130) * .1
    drips = noise(38, 3) * .47 + noise(112, 5) * .3 + noise(240, 15) * .21
    stain = smooth((cloud + drips * .23 + grit * .08 - .48) * 2.2)
    # Height in mm. Pale neutral albedos are tinted by the model's linear vertex colours.
    h = .35 * grit + .6 * cloud
    lum = .905 + .049 * cloud + .029 * grit - .086 * stain
    color = (1., 1., 1.)
    rough = .77 + .055 * grit - .06 * cloud
    if name == 'brick':
        # Fired brick stretchers, recessed lime pointing and slightly eroded arrises.
        v = y * 32 + .026 * noise(10, 17) + .018 * grit
        row = np.floor(v).astype(int)
        u = x * 10 + (row % 2) * .5 + .012 * noise(22, 12) + .005 * grit
        tile = rng.standard_normal((32, 10))[row % 32, np.floor(u).astype(int) % 10]
        d = np.minimum((.5 - abs(u % 1 - .5)) * 260, (.5 - abs(v % 1 - .5)) * 75)
        m = smooth((d - 3.6) / 4.2)
        h = 5.4 * m + .85 * cloud + .64 * grit + tile * m * .65
        face = (1 + tile * .098 + .063 * cloud + .046 * grit - .14 * stain - .16 * (1 - m))
        joint = .71 + .06 * grit + .044 * cloud
        color = np.stack([joint * (1 - m) * k + m * face * (c + tile * t) for k, c, t in
                          [(1., .69, .006), (.94, .365, .024), (.84, .235, .014)]], axis=-1)
        lum = 1 + .033 * drips
    elif name == 'clay':
        # The bottom edge of each overlapping beaver-tail tile is a shallow arc.
        v = y * 12 + grit * .004
        row = np.floor(v)
        u = x * 12 + .5 * (row % 2) + grit * .002
        drop = .26 * (1 - np.sqrt(np.maximum(0, 1 - (u % 1 * 2 - 1)**2)))
        row += (v % 1 > 1 - drop)
        u = x * 12 + .5 * (row % 2) + .004 * grit
        t = rng.standard_normal((12, 12))[row.astype(int) % 12, np.floor(u).astype(int) % 12]
        side = (.5 - abs(u % 1 - .5)) * 180
        edge = (1 - v % 1 - drop) % 1
        seam = smooth(side / 5) * smooth(edge * 23)
        h = 10 * seam + (v - row) * 7 + .32 * grit + t * .64 + .7 * np.cos(u * np.pi * 2)
        lum = (1 + .054 * t + .065 * cloud + .036 * grit - .14 * stain + .035 * drips)
        lum *= (.42 + .58 * seam) * (.56 + .44 * smooth((1 - edge) * 5))
        color = np.stack([.735 + t * .012, .399 + t * .022, .266 + t * .018], axis=-1)
        rough -= .07
    elif name in ('ashlar', 'slate'):
        stone = name == 'ashlar'
        nx, ny = (6, 8) if stone else (9, 12)
        v = y * ny + (.012 if stone else .005) * grit
        j = np.floor(v).astype(int)
        u = x * nx + (j % 2) * .5 + (.008 if stone else .003) * grit
        index = rng.standard_normal((ny, nx))[j % ny, np.floor(u).astype(int) % nx]
        du, dv = (.5 - abs(u % 1 - .5)) * sx / nx, (.5 - abs(v % 1 - .5)) * sy / ny
        bevel = smooth((np.minimum(du, dv) - .002) / (.013 if stone else .005))
        h = (4.2 * bevel + .55 * grit + .93 * cloud + .75 * index)
        if stone:
            lum = (.68 + .07 * index + .037 * grit + .085 * cloud - stain * .07) * (.75 + .25 * bevel)
            color = (1., .938, .846)
        else:
            h += (v % 1) * 5
            lum = (.516 + .043 * index + .042 * cloud + .034 * drips + .025 * grit)
            lum *= (.51 + .49 * bevel) * (.74 + .26 * smooth((v % 1) * 5))
            color = (.83, .947, 1.)
            rough -= .21
    elif name == 'ribbed':
        wave = np.cos(x * np.pi * 40)
        patina = smooth((.35 * grit + cloud + .63 * drips - .87) * 3)
        lum = .79 + .066 * wave + .051 * cloud + .034 * grit - .16 * patina
        h = 8.8 * wave + .11 * grit + .6 * cloud
        rough = .51 + .081 * drips + .19 * patina
        color = np.stack([1 - .06 * patina, 1 - .36 * patina, 1 - .51 * patina], axis=-1)
    elif name == 'shiplap':
        v = y * 14 + .009 * grit
        grain = noise(5, 146) * .51 + noise(15, 397) * .33 + .14 * grit
        t = rng.standard_normal(14)[np.floor(v).astype(int) % 14]
        seam = smooth((v % 1) * 7)
        h = (v % 1) * 8 + grain * .62 + seam * 1.7
        lum = (.84 + .077 * grain + .061 * t + .052 * cloud - .093 * stain) * (.56 + .44 * seam)
    elif name == 'render':
        # Flaking lime and sand aggregate.
        pits = smooth((noise(50) * .52 + cloud + grit * .22 - 1.05) * 4.)
        lum -= .15 * pits + .03 * drips
        h += .38 * noise(160) - 1.2 * pits
    elif name == 'cast':
        pinholes = smooth((noise(size // 3) + grit * .27 - 1.57) * 2.5)
        h += .31 * noise(122) - 1.55 * pinholes + .25 * drips
        lum -= .235 * pinholes + .056 * drips + .07 * stain + .043
        rough += .05
    elif name == 'board':
        grain = noise(98, 5) * .4 + noise(250, 11) * .45 + noise(490, 24) * .2
        u = x * 10 + .003 * grain
        joint = 1 - smooth((.5 - abs(u % 1 - .5)) * 40)
        check = smooth((grain + .43 * cloud - .78) * 5)
        h = .41 * grain + .12 * grit - 2.8 * joint - .5 * check
        lum = .85 + .079 * grain + .044 * cloud - .3 * joint - .16 * check
        rough = .61 + .08 * grain
    elif name in ('enamel', 'zinc'):
        worn = smooth((.28 * grit + cloud + .34 * drips - .84) * 4)
        k = .45 if name == 'enamel' else 1
        h = k * (.09 * grit + .5 * cloud + .16 * drips - worn * .4)
        lum = .91 + k * (.066 * cloud + .018 * grit - .04 * drips - .2 * worn)
        rough = .41 + k * (.1 * drips + .06 * cloud + .2 * worn)
        color = np.stack([1 - worn * .08, 1 - worn * .3, 1 - worn * .45], axis=-1)
    elif name == 'glass':
        h = .003 * grit + .18 * cloud
        lum = .69 + .115 * drips + .04 * cloud + .17 * (1 - y)
        rough = .25 + .025 * grit + .044 * drips

    def slope(axis, span):
        return (np.roll(h, -1, axis) - np.roll(h, 1, axis)) * size / (span * 2000)
    n = np.stack([-slope(1, sx), slope(0, sy), np.ones_like(x)], axis=-1)
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    # Store the roughness in green and the metallic mask in blue as glTF expects.
    return {'Color': lum[:, :, None] * color, 'Normal': n * .5 + .5,
            'MR': np.stack([np.ones_like(x), rough, np.ones_like(x)], axis=-1)}


def build(folder):
    folder = Path(folder)
    folder.mkdir(exist_ok=True, parents=True)
    for name in SURFACES:
        print('Baking', name, flush=True)
        for kind, rgb in maps(name).items():
            # Quantize slight noise to keep embedded bitmaps portable.
            step = 1 if kind == 'Normal' else 2
            pix = np.clip(np.round(rgb * (255 / step)) * step, 0, 255).astype('uint8')
            Image.fromarray(pix).save(folder / f'{name}_{kind}.png', compress_level=4)


if __name__ == '__main__':
    build(Path(__file__).resolve().parents[3] / 'art/pannonia/textures')
