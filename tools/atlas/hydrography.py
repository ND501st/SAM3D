"""Draw Pannonia's two drainage systems and their longitudinal profiles."""
import numpy as np
from PIL import Image, ImageDraw, ImageFont


def river_plate(country, relief):
    w, h = relief.size
    sea, west, ink, paper = '#154f85', '#006b63', '#103536', '#faf3dc'
    surface = Image.blend(relief, Image.new('RGB', (w, h), paper), .30)
    draw = ImageDraw.Draw(surface)

    def font(size, face='segoeui'):
        return ImageFont.truetype(f'C:/Windows/Fonts/{face}.ttf', size)

    def point(e, n):
        return (e + 180) * 8, (140 - n) * 8

    def label(x, y, text, color, size=34, face='georgiaz'):
        draw.text((x, y), text, font=font(size, face), fill=color,
                  stroke_width=5, stroke_fill=paper, anchor='mm')

    def along(line):
        return np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]

    outline = [point(*a) for a in country['outline']['points']]
    draw.line(outline + outline[:1], ink, 5, joint='curve')
    western = {'lenta', 'vrana', 'siro', 'siro_outlet', 'orlava', 'jedla'}
    rivers = {r['id']: r for r in country['rivers']}
    total = 0
    for key, r in rivers.items():
        color = west if key in western else sea
        line = np.array([point(*a) for a in r['points']])
        d = along(line)
        total += d[-1] / 8
        pts = list(map(tuple, line))
        width = 6 + int(r['width_m'] / 10)
        draw.line(pts, paper, width + 4, joint='curve')
        draw.line(pts, color, width, joint='curve')
        for v in np.arange(min(105, d[-1] * .45), d[-1] - 30, 183):
            x, y = [np.interp(v, d, col) for col in line.T]
            i = np.searchsorted(d, v)
            dx, dy = (line[i] - line[i - 1]) / (d[i] - d[i - 1])
            for length, fill in [(23, paper), (16, color)]:
                arrow = [(x + length * (u*dx - k*dy), y + length * (u*dy + k*dx))
                         for u, k in [(1, 0), (-.85, .75), (-.5, 0), (-.85, -.75)]]
                draw.polygon(arrow, fill)
        for i in (0, -1):
            x, y = line[i]
            draw.ellipse((x-11, y-11, x+11, y+11), paper if i == 0 else color,
                         color if i == 0 else paper, 4)
    for lake in country['lakes']:
        draw.polygon([point(*a) for a in lake['points']], west if 'siro' in lake['id'] else sea)
    locations = {
        'jasna': (46, 66), 'bystrica': (73, 54), 'rava': (10, -26), 'lenta': (-139, -60), 'tisava': (68, 32),
        'bela': (-39, 78), 'vrana': (-129, 41), 'siro': (-98, 37),
        'radna': (35, 112), 'cerna': (75, 81), 'orlava': (-76, -49),
        'dubna': (-15, -116), 'vesna': (61, -62), 'mala': (112, 42),
        'siro_outlet': (-76, -32), 'hajna': (-99, 83), 'vysoka': (79, 128),
        'jedla': (-49, -80), 'dubovy': (-48, -108), 'javor': (96, -67), 'krivy': (11, 99)
    }
    for key, (e, n) in locations.items():
        label(*point(e, n), rivers[key]['name'], west if key in western else sea,
              46 if key in ('rava', 'lenta', 'tisava') else 36)
    label(*point(-60, 3), 'Lake Siro', west, 32)
    label(*point(36, 125), 'Reservoir', sea, 30)
    for town in country['settlements']:
        if town['kind'] == 'capital' or town['id'] == 'kesmark':
            x, y = point(town['east_km'], town['north_km'])
            draw.ellipse((x-12, y-12, x+12, y+12), ink, paper, 3)
            label(x + (114 if town['kind'] == 'capital' else -100), y, town['name'], ink, 31, 'segoeuib')
    sheet = Image.new('RGB', (w + 844, h), ink)
    sheet.paste(surface)
    pen = ImageDraw.Draw(sheet)

    def text(y, string, size=34, tone=paper, face='segoeui', x=w+70, anchor='lm'):
        pen.text((x, y), string, fill=tone, font=font(size, face), anchor=anchor)

    gold, sky, mint = '#e6c98a', '#91cdf8', '#75dfc1'
    text(103, 'PANNONIA     /     HYDROGRAPHY', 34, gold, 'segoeuib')
    text(246, 'River basins', 105, paper, 'georgia')
    text(363, f'{len(rivers)} watercourses    ·    {total:,.0f} km', 43)
    text(478, 'Arrows follow the flow. Open circles mark')
    text(530, 'upstream ends and solid circles mark')
    text(582, 'river mouths. North is up.')
    for key, y, color, title, note, route in [
        ('rava', 750, sky, 'Rava', 'The northern inflow drops below the dam.',
         'The Tisava joins first, then the Vesna.'),
        ('lenta', 1490, mint, 'Lenta', 'Lake Siro drains through the Orlava',
         'into the Lenta and out to the southwest.')
    ]:
        r = rivers[key]
        d = along(r['points'])
        z = np.asarray(r['stage_m'])
        text(y, title, 69, color, 'georgiab')
        text(y, f'{d[-1]:.1f} km', 41, color, x=w+768, anchor='rm')
        text(y+100, note)
        text(y+151, route)
        xx = w + 78 + d / d[-1] * 680
        yy = y + 280 + 233 * (z[0] - z) / (z[0] - z[-1])
        pts = list(zip(xx, yy))
        pen.polygon(pts + [(xx[-1], y+532), (xx[0], y+532)], '#235556')
        pen.line(pts, color, 7, joint='curve')
        text(y+236, f'{z[0]:g} m', 33, color, 'segoeuib')
        text(y+575, f'{z[-1]:g} m', 33, color, 'segoeuib', w+768, 'rm')
    text(2202, 'Profiles use separate elevation scales.', 32, gold)
    pen.line((w+70, 2325, w+470, 2325), paper, 7)
    text(2325, '50 km', 35, x=w+510)
    text(2450, '125 m relief sample    /    250 m contours', 32)
    sheet.save('out/Pannonia-Rivers.png')
