"""Common construction details. Local front plane y=0, street y<0, grade z=0."""
import math
from mesh import box, beam, pipe, drum, prism, local, shade, diff, plus, mul, length
from random import Random

rng = Random(1985)
cream = ('render', 'fff1cf')
lime = ('render', 'fff9e5')
ochre = ('render', 'efb368')
sand = ('render', 'dcc696')
grey = ('cast', 'b3ada1')
stone = ('cast', '8b8375')
chalk = ('cast', 'e7ddc9')
coal = ('cast', '4e4a45')
dark = ('enamel', '302f2a')
iron = ('zinc', '474946')
tin = ('zinc', 'a6a7a1')
verdigris = ('zinc', '50837c')
tile = ('clay', 'ffebdc')
brick = ('brick', 'fff4de')
wood = ('board', '986038')
green = ('board', '376856')
teal = ('enamel', '266065')
red = ('enamel', 'ae4631')
ivory = ('enamel', 'ffecc6')
blue = ('enamel', '457888')
glass = ('glass', '405460')
shadow = ('cast', '211f1c')
panes = ['465961', '384c54', '46565b', '5b6e6e', '394344', '59676b']


def sides(w, d):
    return [(0, -d / 2, 0, w), (w / 2, 0, 90, d), (0, d / 2, 180, w), (-w / 2, 0, -90, d)]


def wall(width, bottom, top, m, holes, thick=.25):
    """Solid masonry between rectangular reveals (centre, sill height, width, height)."""
    left = -width / 2

    def fill(a, b, low, high):
        if b - a > .0001 and high - low > .0001:
            box((a + b) / 2, thick / 2, (low + high) / 2, b - a, thick, high - low, m)
    for x, z, w, h in sorted(holes):
        assert x - w / 2 >= left - 1e-5 and bottom <= z and z + h <= top, (x, z, w, h, width)
        fill(left, x - w / 2, bottom, top)
        fill(x - w / 2, x + w / 2, bottom, z)
        fill(x - w / 2, x + w / 2, z + h, top)
        left = x + w / 2
    assert left <= width / 2 + .0001
    fill(left, width / 2, bottom, top)


def casing(x, z, w, h, mat=cream, t=.09):
    for s in (-1, 1):
        box(x + s * (w + t) / 2, -.036, z + h / 2, t, .10, h, mat)
    box(x, -.046, z + h + t / 2, w + 2 * t, .12, t, mat)
    box(x, -.077, z - .04, w + .12 + 2 * t, .25, .08, chalk)


def sash(x, z, w, h, nx=2, ny=2, mat=ivory, recess=True, frame=.058, blinds=False):
    dep = .092 if recess else -.032
    with local(x, dep, z):
        # Opaque inner pane, split lights, transoms and jambs.
        box(0, .018, h / 2, w + .008, .04, h + .006, ('glass', rng.choice(panes)))
        for i in range(nx + 1):
            side = i in (0, nx)
            box((w - frame) * (i / nx - .5), -.045, h / 2, frame * (1 if side else .70), .09, h, mat)
        for i in range(ny + 1):
            box(0, -.049, frame / 2 + (h - frame) * i / ny, w, .085, frame * (1 if i in (0, ny) else .6), mat)
        if blinds:
            stop = rng.choice([.18, .44, .73])
            blind = rng.choice([sand, grey, chalk])
            box(0, -.104, h * (1 - stop / 2), w, .026, h * stop, blind)
            for j in range(int(h * stop / .09)):
                box(0, -.123, h - .09 * j - .043, w, .02, .015, shade(blind, .63))


def shutter(x, z, h, w=.42):
    box(x, -.117, z + h / 2, w, .06, h, green)
    for s in (-1, 1):
        box(x + s * (w - .054) / 2, -.158, z + h / 2, .051, .043, h, shade(green, .8))
    for j in range(15):
        box(x, -.166, z + h * (.08 + .84 * j / 14), w - .10, .055, .044, shade(green, 1.23))
    for level in (.034, .5, .966):
        box(x, -.165, z + h * level, w, .05, .067, green)


def door(x, z, w, h, mat=green, double=False, recess=True):
    count = 2 if double else 1
    dep = .09 if recess else -.04
    with local(x, dep, z):
        box(0, 0, h / 2, w + .01, .06, h, shadow)
        for j in range(count):
            a = w / count
            c = -w / 2 + a * (j + .5)
            box(c, -.052, h / 2, a - .022, .06, h - .038, mat)
            for s in (-1, 1):
                box(c + s * (a - .11) / 2, -.094, h / 2, .09, .04, h - .06, shade(mat, .85))
            for level in (.075, .38, .934):
                box(c, -.103, h * level, a - .12, .04, .1, mat)
            if h < 2.7:
                with local(c, -.096, h * .427):
                    sash(0, 0, a - .24, h * .455, 2, 2, mat, False, .04)
            else:
                beam((c - .42 * a, -.105, .22 * h), (c + .42 * a, -.105, .86 * h), .075, mat, .12)
                for level in (.21, .81):
                    box(c, -.141, h * level, a * .92, .032, .073, iron)
        pos = -.09 if double else w / 2 - .14
        box(pos, -.14, 1.025, .048, .075, .21, iron)
        box(pos - .052, -.2, 1.055, .155, .047, .038, tin)


def arch(x, z, r, band, mat=cream, fan=True, segments=15):
    """Spring line z with a glazed fanlight and individual voussoirs."""
    def pt(a, rad, y):
        return (x + rad * math.cos(a), y, z + rad * math.sin(a))
    if fan:
        ring = [pt(math.pi * i / segments, r, -.045) for i in range(segments + 1)]
        prism(ring, (0, .11, 0), glass)
        for j in range(1, 8):
            beam((x, -.084, z), pt(j * math.pi / 8, r, -.084), .04, ivory)
        box(x, -.079, z, 2 * r, .098, .066, ivory)
    for i in range(segments):
        a, b = math.pi * (i + .024) / segments, math.pi * (i + .976) / segments
        key = i == segments // 2
        out = r + band * (1.32 if key else 1.)
        v = -.16 if key else -.11
        prism([pt(a, r, v), pt(a, out, v), pt(b, out, v), pt(b, r, v)], (0, .16, 0), shade(mat, 1 - .04 * (i % 2)))


def stair(x, z, w, count):
    for i in range(count):
        h = z * (count - i) / count
        box(x, -.245 - .295 * i, (h - .029) / 2, w - .003 * i, .51, h - .029, grey)
        box(x, -.26 - .295 * i, h - .023, w + .055, .535, .046, chalk)


def lamp(x, z):
    box(x, -.067, z, .155, .15, .29, iron)
    pipe((x, 0, z + .085), (x, -.38, z + .085), .028, iron)
    drum(x, -.34, z - .058, .18, .145, iron, 12, .041)
    drum(x, -.34, z - .167, .075, .11, ivory, 10)


def gutter(x0, x1, y, z, down=True):
    pipe((x0, y, z), (x1, y, z), .071, tin)
    if down:
        for x in (x0 + .35, x1 - .35):
            pipe((x, y, z), (x, -.105, z - .34), .057, tin)
            pipe((x, -.105, z - .34), (x, -.105, .3), .057, tin)
            pipe((x, -.105, .3), (x, -.26, .16), .057, tin)
            for i in range(int(z / 2) + 1):
                if i * 2 + .5 < z - .34:
                    drum(x, -.105, i * 2 + .5, .068, .05, iron, 10)


def stack(x, y, bottom, top):
    box(x, y, (top + bottom) / 2, .55, .53, top - bottom, brick)
    for z, w, m in [(bottom + .1, .65, iron), (top - .23, .61, brick), (top - .08, .70, grey)]:
        box(x, y, z, w, w, .107, m)
    for i in (-.138, .138):
        drum(x + i, y, top - .06, .104, .25, ('cast', 'a46345'))
        drum(x + i, y, top + .191, .082, .003, shadow)


def ridge(a, b, mat):
    # Lapped ridge caps.
    delta = diff(b, a)
    n = max(1, round(length(delta) / .345))
    for i in range(n):
        pipe(plus(a, mul(delta, i / n)), plus(a, mul(delta, (i + 1.05) / n)), .113, shade(mat, 1.1), 8, .094)


def gable(w, d, z, rise, wallmat=cream, roof=tile, over=.33, hip=False, ribs=0, trim=wood):
    """Eaves at z, ridge along x. Sloping planes carry UVs in roof space."""
    a, b = w / 2 + over, d / 2 + over
    end = max(a - b, 0) if hip else a
    peak = z + rise
    z0 = z - over * rise / (d / 2)
    if not hip:
        for sign in (-1, 1):
            with local(sign * (w / 2 - .003), 0, angle=sign * 90):
                prism([(-d / 2, 0, z - .075), (d / 2, 0, z - .075), (0, 0, peak - .075)], (0, .16, 0), wallmat)
    for s in (1, -1):
        with local(angle=0 if s == 1 else 180):
            ring = [(-a, -b, z0), (a, -b, z0), (end, 0, peak)]
            if end > 0:
                ring.append((-end, 0, peak))
            prism(ring, (0, 0, -.126), roof)
            box(0, -b + .038, z0 - .105, 2 * a, .085, .18, trim)
            if ribs:
                for i in range(ribs + 1):
                    xx = -a + 2 * a * i / ribs
                    beam((xx, -b, z0 + .01), (xx, 0, peak + .01), .036, shade(roof, 1.3), .043)
        if hip:
            with local(angle=s * 90):
                prism([(-b, -a, z0), (b, -a, z0), (0, -end, peak)], (0, 0, -.126), roof)
                box(0, -a + .038, z0 - .1, 2 * b, .085, .18, trim)
        for t in (-1, 1):
            p, q = (s * a, t * b, z0), (s * end, 0, peak)
            if hip:
                ridge(p, q, roof)
            else:
                # Miter the ends at the ridge to avoid overlapping flat faces.
                with local(s * (a + .056), 0, angle=s * 90):
                    prism([(0, 0, peak - .205), (t * b, 0, z0 - .205),
                           (t * b, 0, z0 + .022), (0, 0, peak + .022)][::t], (0, .11, 0), trim)
    if end > 0:
        if roof[0] == 'clay':
            ridge((-end, 0, peak), (end, 0, peak), roof)
        else:
            box(0, 0, peak, 2 * end, .255, .106, roof)


def railing(a, b, z, height=1.04, spacing=1.55, mat=iron, ends=True):
    dx, dy = b[0] - a[0], b[1] - a[1]
    n = max(1, math.ceil(math.hypot(dx, dy) / spacing))
    for j in (range(n + 1) if ends else range(1, n)):
        x, y = a[0] + dx * j / n, a[1] + dy * j / n
        box(x, y, z + height / 2, .041, .041, height, mat)
    for dz in (.49, 1):
        beam((*a, z + height * dz), (*b, z + height * dz), .045, mat)


def ladder(x, y, z, h, mat=iron):
    for s in (-1, 1):
        box(x + s * .267, y, z + h / 2, .052, .064, h, mat)
        for j in range(int(h / 2)):
            box(x + s * .267, y + .125, z + .37 + j * 2, .046, .28, .055, mat)
    for j in range(int(h / .305)):
        box(x, y, z + .15 + j * .305, .54, .04, .038, mat)


# Raised metal sign letters drawn on a five by seven grid, no font dependency.
GLYPHS = {
    'A': ('0026', '2636', '3650', '1242'),
    'B': ('0006', '0646', '4655', '5554', '5443', '4303', '4352', '5251', '5140', '4000'),
    'C': ('5616', '1605', '0501', '0110', '1050'),
    'E': ('5606', '0600', '0050', '0343'),
    'L': ('0600', '0050'),
    'P': ('0006', '0646', '4655', '5554', '5443', '4303'),
    'S': ('5616', '1605', '0504', '0413', '1343', '4352', '5251', '5140', '4000'),
    'Y': ('0623', '4623', '2320'),
    '1': ('0516', '1610', '0020'),
    '2': ('0516', '1646', '4655', '5554', '5400', '0050'),
    '3': ('0646', '4655', '5554', '5443', '4323', '4352', '5251', '5140', '4000'),
}


def letters(word, z, height, mat=ivory, y=-.18):
    k = height / 6
    for i, ch in enumerate(word):
        x = (i - (len(word) - 1) * .5) * k * 7.9 - k * 2.5
        # Rounded ends. Shallow relief between strokes keeps the raised sign legible.
        joints = set()
        for j, code in enumerate(GLYPHS[ch]):
            a, b, c, d = [k * int(v) for v in code]
            dep = y - .004 * k * j
            beam((x + a, dep, z + b), (x + c, dep, z + d), k * .94, mat)
            joints.update([(x + a, z + b), (x + c, z + d)])
        for px, pz in sorted(joints):
            pipe((px, y + k * .39, pz), (px, y - k * .525, pz), k * .47, mat, 10)
