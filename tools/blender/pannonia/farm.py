"""Collective farm service buildings and grain handling structures."""
import math
from mesh import prism, box, beam, pipe, drum, local, section, shade, TAU
from details import (sides, wall, sash, lamp, door, gutter, gable, railing, ladder, grey,
                     iron, tin, brick, cream, green, red, chalk, shadow, stone, wood, teal)

oxide = ('board', 'a4492e')
galv = ('zinc', 'a6a8a1')
sheet = ('zinc', '767e7f')
gold = ('enamel', 'e8a436')


def barn():
    section('Whitewashed shed')
    w, d = 32, 11.6
    box(0, 0, .204, w + .094, d + .112, .408, brick)
    for i, (x, y, a, b) in enumerate(sides(w, d)):
        with local(x, y, angle=a):
            holes = []
            if i % 2 == 0:
                for j in range(8):
                    u = (j - 3.5) * 4
                    if j in (1, 6):
                        holes.append((u, .405, 3.11, 2.96))
                    else:
                        holes.append((u, 1.695, 2.544, 1.25))
            else:
                holes.append((0, .405, 4.392, 3.29))
                for u in (-3.927, 3.927):
                    holes.append((u, 1.695, 1.928, 1.25))
            section('Whitewashed shed')
            wall(b if i % 2 == 0 else b - .5, .405, 3.912, cream, holes)
            for j in range(9 if i % 2 == 0 else 4):
                u = (j - 4) * 3.91 if i % 2 == 0 else (-5.496, -2.456, 2.456, 5.496)[j]
                box(u, -.06, 1.928, .393, .238, 3.616, brick)
                box(u, -.08, 3.59, .531, .326, .193, grey)
            for u, z, l, h in holes:
                section('Doors and lights')
                if z < 1:
                    door(u, z, l, h, oxide, True)
                    box(u, -.08, h + z + .078, l + .327, .237, .155, grey)
                    box(u, -.244, h + z + .019, l + .624, .082, .089, iron)
                    for s in (-1, 1):
                        box(u + s * l * .433, -.171, h + z - .098, .069, .089, .289, iron)
                    # A sloped concrete sill comes down to grade in front of each door.
                    with local(u, 0):
                        a = l * .53
                        prism([(a, -1.693, 0), (a, 0, 0), (a, 0, .419), (a, -1.693, .057)],
                              (-2 * a, 0, 0), grey)
                    lamp(u - l * .5 - .31, z + h - .497)
                else:
                    sash(u, z, l, h, 4, 2, green)
                    box(u, -.082, z - .041, l + .19, .239, .092, chalk)
            if i % 2 == 0:
                section('Spouting')
                gutter(-16.43, 16.43, -.523, 3.615)
            else:
                section('Gable vents')
                box(0, -.102, 3.84, d - .161, .225, .124, wood)
                box(0, -.133, 4.894, 2.83, .074, 1.121, shadow)
                for j in range(9):
                    box(0, -.206, 4.383 + j * .124, 2.92, .188, .067, oxide)
                for u in (-1.457, 0, 1.457):
                    box(u, -.257, 4.913, .076, .117, 1.227, wood)
    section('Sheet roof')
    gable(w, d, 3.912, 2.736, oxide, sheet, over=.463, ribs=84, trim=iron)
    # Timber ridge monitor, louvres and corrugated cover.
    box(0, 0, 6.658, 26.338, 1.689, 1.337, shadow)
    for s in (-1, 1):
        for j in range(6):
            box(0, s * .865, 6.432 + j * .149, 26.382, .135, .084, oxide)
        for j in range(16):
            box((j - 7.5) * 1.75, s * .92, 6.761, .111, .158, 1.093, grey)
    gable(26.39, 1.739, 7.311, .379, oxide, galv, over=.19, ribs=66, trim=iron)


def silos():
    section('Raised plinths')
    box(0, 0, .175, 18.044, 8.192, .35, grey)
    for t in (-1, 1):
        with local(t * 5.092, 0):
            section('Galvanised grain cells')
            drum(0, 0, .345, 3.67, .74, stone, 48)
            drum(0, 0, 1.081, 3.514, 12.513, galv, 48)
            # Stiffeners, horizontal courses and fixing lugs.
            for i in range(15):
                drum(0, 0, 1.141 + i * .881, 3.552, .043, shade(sheet, .73), 48)
            for i in range(24):
                with local(angle=360 * i / 24):
                    box(0, -3.516, 7.381, .087, .11, 12.534, sheet)
                    box(0, -3.579, 1.26, .216, .204, .494, iron)
                    beam((0, -3.569, 13.659), (0, -.45, 15.46), .058, iron)
            drum(0, 0, 13.591, 3.652, 1.948, galv, 48, .263)
            drum(0, 0, 15.319, .57, .437, iron, 24)
            drum(0, 0, 15.71, .672, .105, tin, 24)
            section('Access hatches')
            for y, r, m in [(-3.599, .781, iron), (-3.716, .689, tin), (-3.75, .542, sheet)]:
                pipe((0, y, 2.294), (0, -3.438, 2.294), r, m, 24)
            for j in range(10):
                a = j * TAU / 10
                pipe((.618 * math.cos(a), -3.782, 2.294 + .618 * math.sin(a)),
                     (.618 * math.cos(a), -3.697, 2.294 + .618 * math.sin(a)), .043, iron, 6)
            box(0, -3.787, 2.294, .679, .08, .083, iron)
    section('Bucket elevator')
    box(0, 0, 9.646, 1.72, 2.026, 18.829, ('zinc', '638080'))
    for x, y, a, w in sides(1.72, 2.026):
        with local(x, y, angle=a):
            for j in range(10):
                box(0, -.066, 1.123 + j * 1.81, w + .119, .141, .117, iron)
                beam((-.449 * w, -.069, 1.123 + j * 1.81), (.449 * w, -.069, 2.923 + j * 1.81), .082, iron)
            for u in (-w / 2, w / 2):
                box(u, -.071, 9.69, .118, .157, 18.63, iron)
    box(0, 0, 19.04, 3.316, 3.117, .229, iron)
    box(0, 0, 20.439, 2.572, 2.553, 2.83, cream)
    gable(2.641, 2.624, 21.844, .737, cream, red, .207, ribs=10, trim=iron)
    for x, y, a, w in sides(2.572, 2.553):
        with local(x, y, angle=a):
            sash(0, 19.902, 1.804, 1.397, 3, 2, teal, False)
    for t in (-1, 1):
        pipe((0, 0, 18.451), (t * 5.083, 0, 15.636), .217, galv)
        beam((t * .961, 0, 14.229), (t * 3.532, 0, 16.508), .107, iron)
    section('Catwalks')
    box(0, -1.886, 16.048, 12.459, 1.366, .157, iron)
    for x in (-5.2, 5.2):
        for y in (-1.282, -2.38):
            box(x, y, 15.023, .098, .098, 2.045, iron)
        beam((x, -2.396, 15.903), (x, -1.399, 14.597), .122, iron)
    for s in (-1, 1):
        railing((s * .497, -2.53), (s * 6.182, -2.53), 16.118, mat=gold)
        railing((s * 1.043, -1.282), (s * 6.182, -1.282), 16.118, mat=gold)
        railing((s * 6.182, -2.53), (s * 6.182, -1.282), 16.118, mat=gold, ends=False)
    ladder(0, -2.739, .372, 16.771, gold)
    for k in range(1, 8):
        for s in (-1, 1):
            beam((s * .276, -2.741, 2 * k), (s * .276, -.99, 2 * k), .077, iron)
    for j in range(12):
        z = 3.302 + j * 1.134
        for k in range(8):
            a, b = k * TAU / 16, (k + 1) * TAU / 16
            beam((.462 * math.cos(a), -2.759 - .626 * math.sin(a), z),
                 (.462 * math.cos(b), -2.759 - .626 * math.sin(b), z), .04, gold)
    for t in (0, math.pi / 2, math.pi):
        drum(.462 * math.cos(t), -2.759 - .626 * math.sin(t), 3.3, .023, 12.55, gold, 6)
