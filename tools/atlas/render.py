"""Build the offline Pannonia atlas from the simcore sample grid."""
import base64, io, json
import numpy as np
from PIL import Image, ImageFont, ImageDraw, ImageFilter
from pathlib import Path
from hydrography import river_plate
b = Path('out')
h, v, c, inside = np.fromfile(b / 'relief.bin', 'f').reshape(2560, 2640, 4).transpose(2, 0, 1)
p = json.loads(Path('data/maps/pannonia.json').read_text(encoding='utf8'))

def palette(s):
    return np.array([list(bytes.fromhex(a)) for a in s.split()], dtype='f')
rgb = palette('bea967 989b54 b6a459 9f7956 8d9b5c 99a561 a4a66b')[c.astype(int)]
l = palette('000000 355a42 658272 be8c75 87816b d7c09e 427899')
rgb[v != 0] = l[v[v != 0].astype(int)]

# Shade the terrain from the northwest.
dy, dx = np.gradient(h)
z = np.clip((dx + dy) * 0.013, -0.55, 0.6) + 1
# Show the same distinction as the material between surveyed local lots
# and broad field margins at map scale. Never shift water or buildings.
rng = np.random.default_rng(1985)
rows, cols = np.indices(v.shape, dtype=np.float32)
def bend():
    return np.asarray(Image.fromarray(rng.standard_normal((245,252)).astype('f')).resize(
        (v.shape[1],v.shape[0]), Image.Resampling.BICUBIC)) * 0.49
rr = np.clip(np.rint(rows + bend()).astype(int),0,v.shape[0]-1)
cc = np.clip(np.rint(cols + bend()).astype(int),0,v.shape[1]-1)
field = (v == 0) & (v[rr,cc] == 0) & ((abs(rows - 1120) > 160) | (abs(cols - 1440) > 160))
rgb[field] = rgb[rr[field],cc[field]]
margins = (v == 0) & ((c != np.roll(c,1,0)) | (c != np.roll(c,1,1)))
rgb[margins] = rgb[margins] * 0.70 + np.array([77,94,46]) * 0.30
del rr,cc,rows,cols
rgb = np.array(Image.fromarray(rgb.astype('uint8')).filter(ImageFilter.GaussianBlur(0.85)), dtype='f')
alpine = np.clip((h - 900) / 950, 0, 1)[:, :, None]
rgb = rgb * (1 - alpine) + np.array([184, 173, 156]) * alpine
rgb *= z[:, :, None]
rgb[inside == 0] = rgb[inside == 0] * 0.35 + [116, 119, 110]
im = Image.fromarray(np.clip(rgb, 0, 255).astype('uint8'))

def encode(pic):
    f = io.BytesIO()
    pic.save(f, 'JPEG', quality=89)
    return base64.b64encode(f.getvalue()).decode()
pts = [0, 98, 125, 180, 300, 550, 900, 1250, 1950, 2750]
pal = palette('7faca1 8db09b b7c48b cace91 d3bc83 c79a69 ae7752 8f6557 c9bbad fffafa')
def relief_image(h, shade):
    geo = np.stack([np.interp(h, pts, pal[:, i]) for i in range(3)], axis=2)
    geo *= shade[:, :, None]
    geo[inside == 0] *= 0.7

    # Draw 250 m contours in the elevation layer only.
    bands = np.floor(h / 250)
    contours = np.zeros(h.shape, dtype=bool)
    contours[1:] |= bands[1:] != bands[:-1]
    contours[:, 1:] |= bands[:, 1:] != bands[:, :-1]
    geo[contours] *= 0.76
    return Image.fromarray(np.clip(geo, 0, 255).astype('uint8'))

dem = relief_image(h, z)
# Optional comparison with a saved 125 m sample from the same map extent.
old_image = ''
old_heights = ''
baseline = b / 'start-relief.bin'
if baseline.exists():
    old = np.memmap(baseline, dtype='f', mode='r', shape=(2560, 2640, 4))[:, :, 0]
    oy, ox = np.gradient(old)
    old_image = encode(relief_image(old, 1 + np.clip((ox + oy) * 0.013, -0.55, 0.6)))
    old_heights = base64.b64encode(old[::2, ::2].round().astype('<u2').tobytes()).decode()

k = json.loads(Path('data/maps/kesmark_range.json').read_text(encoding='utf8'))
dat = {i: p[i] for i in ['settlements', 'outline', 'rivers', 'lakes', 'roads', 'railways']}
original = b / 'start-pannonia.json'
if baseline.exists() and original.exists():
    previous = json.loads(original.read_text(encoding='utf8'))
    dat['previous'] = {k: previous[k] for k in ('rivers', 'lakes', 'roads', 'railways')}
row, col = np.unravel_index(np.argmax(h * inside), h.shape)
dat['summit'] = [(int(col) + 0.5) / 8 - 180, 140 - (int(row) + 0.5) / 8, round(float(h[row, col]))]
if (b / 'tunnels.json').exists():
    dat['tunnels'] = json.loads((b / 'tunnels.json').read_text())
dat['drainage'] = json.loads((b / 'drainage.json').read_text())
dat['summits'] = []
# Search windows in km. Track the actual summit as the drainage changes.
for name, west, south, east, north in [
    ('Javor Range', 44, 65, 69, 82),
    ('Kralovo massif', 46, 43, 77, 59),
    ('Bela Range', -120, 32, -44, 78),
    ('Cerna Gora', -60, -78, -12, -30),
    ('Vesna Divide', 60, -86, 107, -30),
    ('Siro Karst', -124, -33, -95, 12),
    ('Orlava Hills', -100, -113, -52, -72),
    ('Hradec Hills', -47, 78, 9, 101),
]:
    left, top = 8 * (west + 180), 8 * (140 - north)
    window = h[top:8 * (140 - south), left:8 * (east + 180)]
    r, col = np.unravel_index(window.argmax(), window.shape)
    dat['summits'].append(dict(name=name, east_km=(left + int(col) + 0.5) / 8 - 180,
                               north_km=140 - (top + int(r) + 0.5) / 8, height=round(float(window[r, col]))))
dat['civic'] = [i for i in k['sites'] if i['id'].startswith('place_')]
ht = base64.b64encode(h[::2, ::2].round().astype('<u2').tobytes()).decode()
doc = Path(__file__).with_name('template.html').read_text(encoding='utf8').replace('BASELINEGRID', old_heights).replace('BASELINEJPEG', old_image).replace('MAPDATA', json.dumps(dat)).replace('HEIGHTS', ht).replace('COVERIMAGE', encode(im)).replace('RELIEFIMAGE', encode(dem))
Path('out/Pannonia.html').write_text(doc, encoding='utf8')

# The printable plate adds labels to the same land-cover raster.
d = ImageDraw.Draw(im, 'RGBA')

def pt(x, y):
    return (int((x + 180) * 8), int((140 - y) * 8))
for k, col, w in [('roads', (255, 241, 194, 200), 3), ('rivers', (42, 106, 148, 250), 6)]:
    for f in p[k]:
        d.line([pt(*a) for a in f['points']], col, w if f.get('width_m', 50) >= 45 else 2, joint='curve')
print('height', h[inside > 0].min(), h[inside > 0].max())
q = [pt(*a) for a in p['outline']['points']]
d.line(q + q[:1], (253, 245, 207, 210), 3)

def font(s, bold=True):
    return ImageFont.truetype('C:/Windows/Fonts/segoeui' + ('b' if bold else '') + '.ttf', s)
ink = '#192e2b'
ivory = '#f6f2df'
for f in p['settlements']:
    if f['id'].startswith('place_') or f['kind'] == 'village':
        x, y = pt(f['east_km'], f['north_km'])
        d.ellipse((x - 5, y - 5, x + 5, y + 5), ivory, ink, 2)
        continue
    x, y = pt(f['east_km'], f['north_km'])
    d.ellipse((x - 9, y - 9, x + 9, y + 9), ink, ivory, 3)
    d.text((x + 18, y), f['name'], font=font(30), fill=ivory, stroke_width=3, stroke_fill=ink, anchor='lm')
page = Image.new('RGB', (2640, 2810), ink)
page.paste(im, (0, 150))
a = ImageDraw.Draw(page)
a.text((56, 74), 'Pannonia', font=ImageFont.truetype('C:/Windows/Fonts/georgiab.ttf', 82), fill=ivory, anchor='lm')
a.text((2580, 78), 'LAND COVER   /   SHADED RELIEF                     125 m samples      •      North up', font=font(32), fill=ivory, anchor='rm')
for i, (name, color) in enumerate(zip(['Fields', 'Forest', 'Wetland', 'Settlements', 'Water'], ['#bea967', '#355a42', '#658272', '#be8c75', '#427899'])):
    x = 52 + 330 * i
    a.rectangle((x, 2745, x + 43, 2776), fill=color)
    a.text((x + 62, 2760), name, font=font(31), anchor='lm', fill=ivory)
a.line((2150, 2760, 2550, 2760), ivory, 5)
a.text((2125, 2760), '50 km', font=font(30), anchor='rm', fill=ivory)
page.save('out/Pannonia-Relief.png')

# Relief plate. The light blue tracing is the drainage tree that steered the
# bake. Named rivers use a darker stroke and remain readable above those lines.
def terrain_plate():
    sheet = Image.new('RGB', (2640, 2820), ink)
    body = dem.copy()
    brush = ImageDraw.Draw(body, 'RGBA')
    for branch in dat['drainage']:
        brush.line([pt(*pair) for pair in branch], (32, 95, 112, 128), 2, joint='curve')
    for lake in p['lakes']:
        brush.polygon([pt(*pair) for pair in lake['points']], '#417796')
    for river in p['rivers']:
        brush.line([pt(*pair) for pair in river['points']], '#265d7a',
                   max(3, min(8, round(river['width_m'] / 25))), joint='curve')
    brush.line(q + q[:1], ink, 7, joint='curve')
    brush.line(q + q[:1], ivory, 3, joint='curve')
    for town in dat['settlements']:
        x, y = pt(town['east_km'], town['north_km'])
        small = town['id'].startswith('place_') or town['kind'] == 'village'
        r = 4 if small else 9
        brush.ellipse((x-r, y-r, x+r, y+r), ink, ivory, 2)
        if not small:
            brush.text((x+17, y), town['name'], font=font(29), fill=ivory,
                       stroke_width=3, stroke_fill=ink, anchor='lm')
    serif = ImageFont.truetype('C:/Windows/Fonts/georgiaz.ttf', 34)
    for peak in dat['summits']:
        x, y = pt(peak['east_km'], peak['north_km'])
        brush.polygon([(x, y-16), (x-14, y+10), (x+14, y+10)], ink)
        brush.polygon([(x, y-10), (x-9, y+7), (x+9, y+7)], '#ffeaad')
        left = peak['name'] in ('Vesna Divide', 'Orlava Hills')
        tx, anchor = (x-23, 'rm') if left else (x+23, 'lm')
        brush.text((tx, y-12), peak['name'], font=serif, fill='#ffedc1',
                   stroke_width=4, stroke_fill=ink, anchor=anchor)
        brush.text((tx, y+26), "{:,} m".format(peak['height']), font=font(27),
                   fill=ivory, stroke_width=3, stroke_fill=ink, anchor=anchor)
    sheet.paste(body, (0, 140))
    pen = ImageDraw.Draw(sheet)
    pen.text((58, 68), 'Pannonia', font=ImageFont.truetype('C:/Windows/Fonts/georgiab.ttf', 80),
             fill=ivory, anchor='lm')
    pen.text((2580, 70), 'INTERIOR RANGES AND RIVER BASINS      /      250 m contours     •     North up',
             font=font(31), fill=ivory, anchor='rm')
    pen.text((55, 2760), 'Elevation', font=font(30), fill=ivory, anchor='lm')
    for i, zval in enumerate([100, 250, 500, 1000, 1500, 2000, 2750]):
        col = tuple(int(np.interp(zval, pts, pal[:, j])) for j in range(3))
        sx = 255 + 206*i
        pen.rectangle((sx, 2741, sx+47, 2779), fill=col)
        pen.text((sx+58, 2760), f'{zval:,} m', font=font(27), fill=ivory, anchor='lm')
    pen.line((2150, 2760, 2550, 2760), ivory, 5)
    pen.text((2125, 2760), '50 km', font=font(30), fill=ivory, anchor='rm')
    sheet.save('out/Pannonia-Interior.png')

terrain_plate()
river_plate(p, dem)
