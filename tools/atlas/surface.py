"""Export the generated elevation grid for offline 3D comparison."""
import base64
import io
import json
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

out = Path('out')


def encoded(path):
    # The two channels together carry metres in sixteenth-metre steps.
    samples = np.memmap(path, dtype='f', mode='r', shape=(2560, 2640, 4))
    values = np.rint(np.clip(samples[:, :, 0] * 16, 0, 65535)).astype('uint16')
    data = np.zeros((*values.shape, 3), dtype='uint8')
    data[:, :, 0] = values >> 8
    data[:, :, 1] = values & 255
    # The third byte is independent of altitude. Broaden small waterways to
    # map-symbol width to keep them visible at the 125 m sampling interval.
    source = Path('data/maps/pannonia.json') if path.name == 'relief.bin' else out / 'start-pannonia.json'
    if source.exists() and path.name in ('relief.bin', 'start-relief.bin'):
        country = json.loads(source.read_text(encoding='utf8'))
        overlay = Image.new('L', (values.shape[1], values.shape[0]))
        draw = ImageDraw.Draw(overlay)
        def points(feature):
            return [((e + 180) * 8, (140 - n) * 8) for e, n in feature['points']]
        for lake in country['lakes']:
            draw.polygon(points(lake), fill=255)
        for river in country['rivers']:
            draw.line(points(river), fill=255, width=3 if river['width_m'] >= 45 else 2, joint='curve')
        data[:, :, 2] = np.asarray(overlay)
    buffer = io.BytesIO()
    Image.fromarray(data).save(buffer, 'PNG', compress_level=2)
    return base64.b64encode(buffer.getvalue()).decode()


# Name, east and north in km, viewport width in km, starting yaw in radians.
places = [
    ('Javor pass', 56, 61, 44, 0.15),
    ('Kralovo massif', 59, 50, 40, -0.3),
    ('Western meanders', -133, -30, 66, 0.45),
    ('Bela loops', -18, 56, 79, -0.19),
    ('Rava gorge', 50, 113, 29, -0.18),
    ('Vysoka headwaters', 67, 119, 21, 0.55),
    ('Siro outflow', -81, -8, 37, 0.3),
    ('Three rivers', 30, -45, 26, -0.25),
    ('Southwest pass', -66, -17, 52, 0.2),
    ('Cerna Gora', -38, -51, 61, -0.4),
    ('Bela Range', -85, 59, 77, -0.3),
    ('Vesna Divide', 87, -51, 66, 0.5),
    ('Orlava Hills', -80, -86, 49, -0.4),
    ('Siro Karst', -107, -12, 57, -0.65),
    ('Hradec Hills', -31, 90, 50, -0.2),
    ('Kesmark', 0, 0, 40, 0),
    ('Rava Plain', 20, -45, 69, 0.4),
    ('Northern divide', 71, 117, 36, 0.1),
    ('Pannonia', -15, -20, 300, 0),
]
template = Path(__file__).with_name('terrain.html').read_text(encoding='utf8')
baseline = out / 'start-relief.bin'
page = template.replace('VIEWPOINTS', json.dumps(places)).replace(
    'OLDGRIDPNG', encoded(baseline) if baseline.exists() else ''
).replace('NEWGRIDPNG', encoded(out / 'relief.bin'))
(out / 'Pannonia-3D.html').write_text(page, encoding='utf8')
