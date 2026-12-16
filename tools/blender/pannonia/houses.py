"""Village exteriors on the Pannonian plain."""
import math
from mesh import box, pipe, beam, drum, prism, section, local, shade, TAU
from details import (sides, wall, door, lamp, sash, casing, stair, gutter, gable, shutter,
                     stack, arch, lime, tile, brick, green, chalk, grey, tin, iron, sand, cream, shadow, wood, ivory, ochre, red, verdigris)


def longhouse():
    # The porch runs inside the slope of the main roof. End gable faces +X.
    box(0, 0, .165, 15.36, 7.28, .33, brick)
    box(0, 0, .365, 15.42, 7.33, .075, grey)
    with local(y=.72):
        for i, (x, y, a, w) in enumerate(sides(15.2, 5.76)):
            with local(x, y, angle=a):
                holes = []
                if i == 0:
                    holes.extend([(u, .40, 1.06, 2.12) for u in (-3.45, 3.57)])
                xs = [[-5.65, -1.56, 1.56, 5.95], [-1.44, .92], [-5, 0, 5], [-.9, .9]][i]
                holes.extend((u, 1.01, .94, 1.42) for u in xs)
                section('Limewashed walls')
                wall(w if i % 2 == 0 else w - .5, .4, 3.16, lime, holes)
                section('Green joinery')
                for u, z, b, h in holes:
                    casing(u, z, b, h, cream)
                    if z > .7:
                        sash(u, z, b, h, 2, 3, green)
                        if i in (1, 2):
                            for s in (-1, 1):
                                shutter(u + s * .762, z, 1.42, .4)
                    else:
                        door(u, z, b, h)
                        lamp(u - .84, 2.33)
                if i == 1:
                    box(0, -.049, .67, w, .109, .11, green)
    section('Porch and stairs')
    with local(y=-3.44):
        box(0, 0, 3.01, 15.48, .25, .28, green)
        for j in range(7):
            x = (j - 3) * 2.46
            box(x, 0, 1.65, .255, .26, 2.56, lime)
            for z, r, h, mat in [(.56, .41, .32, grey), (.75, .4, .07, chalk), (.84, .34, .1, cream),
                                 (2.67, .32, .12, cream), (2.77, .40, .08, lime), (2.84, .54, .085, green)]:
                box(x, 0, z, r, r, h, mat)
            for s in (-1, 1):
                if 0 <= j + s <= 6:
                    beam((x, 0, 2.26), (x + s * .68, 0, 2.97), .115, green)
            if j in (0, 2, 3, 5):
                box(x + 1.23, 0, .709, 2.21, .20, .622, lime)
                box(x + 1.23, 0, 1.041, 2.21, .25, .072, green)
        with local(y=-.205):
            for x in (-3.69, 3.69):
                stair(x, .4, 1.76, 3)
    section('Street gable')
    for s in (-1, 1):
        with local(s * 7.6, 0, angle=s * 90):
            box(0, -.073, 3.064, 7.044, .18, .139, cream)
            box(0, -.097, 3.236, 6.37, .174, .055, green)
            for t in (-1, 1):
                prism([(0, -.106, 5.201), (t * 3.11, -.106, 3.222),
                       (t * 3.11, -.106, 3.361), (0, -.106, 5.34)][::t], (0, .08, 0), cream)
                box(t * .58, -.041, 4, .209, .09, .445, shadow)
                box(t * .58, -.102, 3.74, .325, .20, .085, cream)
            for r, mat, dep in [(.27, green, -.064), (.192, cream, -.095), (.094, green, -.115)]:
                pipe((0, dep, 4.62), (0, 0, 4.62), r, mat, 8)
    section('Clay roof and rainwater')
    gable(15.2, 7.2, 3.16, 2.5, lime, tile, .38, trim=green)
    for s in (-1, 1):
        with local(0, s * 3.6, angle=180 if s > 0 else 0):
            gutter(-7.791, 7.791, -.43, 2.79, down=s > 0)
    for x in (-3.66, 3.79):
        stack(x, .55, 4.89, 6.27)


def kocka():
    box(0, 0, .29, 10.13, 10.13, .58, stone_base)
    box(0, 0, .565, 10.18, 10.18, .088, cream)
    for i, (x, y, a, w) in enumerate(sides(10, 10)):
        with local(x, y, angle=a):
            section('Roughcast shell')
            xs = [[-2.46, 2.46], [-2.83, 2.96], [-2.76, 0, 2.76], [-1.98, 1.98]][i]
            openings = [(u, 1.36, 2.27 if i == 0 else 1.74, 1.62) for u in xs]
            if i == 1:
                openings.append((0, .60, 1.25, 2.38))
            wall(w if i % 2 == 0 else w - .5, .6, 3.78, ochre, openings)
            box(0, -.036, 3.408, w, .085, .172, cream)
            box(0, -.029, 3.605, w, .072, .062, red)
            section('Street relief')
            for sign in (-1, 1):
                box(sign * 4.86, -.04, 1.97, .22, .09, 2.70, cream)
            for u, z, b, h in openings:
                if z > .9:
                    casing(u, z, b, h, cream, .157)
                    sash(u, z, b, h, 3, 1, wood, blinds=(i == 2 and u != 0) or (i == 0 and u > 0))
                    box(u, -.03, 2.55, b, .093, .06, wood)
                    for j in range(3):
                        box(u + b * (j - 1) / 3, -.038, 1., b / 3 - .064, .087, .29, cream)
                        box(u + b * (j - 1) / 3, -.092, 1., b / 3 - .15, .052, .19, ('render', 'c87343'))
                else:
                    casing(u, z, b, h)
                    door(u, z, b, h, wood)
                    stair(u, .60, 1.95, 4)
                    lamp(1., 2.61)
                    box(u, -.75, 3.162, 2.19, 1.52, .11, tin)
                    for s in (-1, 1):
                        box(s * .87, -1.226, 1.65, .049, .049, 3., iron)
                        beam((s * .87, -.035, 1.555), (s * .87, -1.45, 1.027), .06, iron)
            if i == 0:
                for z, sz in [(2.77, .245), (2.05, .44), (1.33, .245)]:
                    for k, m in ((1, cream), (.68, ('render', 'b55032')), (.37, ochre)):
                        r = k * sz
                        prism([(0, -.13 + k * .07, z - r), (r, -.13 + k * .07, z), (0, -.13 + k * .07, z + r),
                               (-r, -.13 + k * .07, z)], (0, .14, 0), m)
            section('Rainwater')
            gutter(-5.218, 5.218, -.45, 3.422, i % 2 == 0)
    section('Hipped roof')
    gable(10, 10, 3.78, 2.88, roof=shade(tile, .78), hip=True, over=.4, trim=wood)
    stack(-1.45, .94, 5.15, 6.635)
    # Small attic vents set into the plinth.
    for s in (-1, 1):
        for x in (-2.5, 2.5):
            box(x, s * 5.068, .3, .61, .038, .234, shadow)
            for j in range(6):
                box(x + (j - 2.5) * .096, s * 5.098, .3, .024, .026, .245, iron)


stone_base = ('cast', '8e7662')


def church():
    # Nave, lower vestry and a square west tower with an octagonal sheet-metal spire.
    section('Nave')
    box(0, 0, .36, 16.3, 8.32, .72, grey)
    box(0, 0, 4.059, 16, 8, 6.68, cream)
    for s in (-1, 1):
        with local(0, s * 4, angle=0 if s < 0 else 180):
            for x in (-6, -2, 2, 6):
                sash(x, 2.05, 1.42, 3.14, 3, 6, iron, False)
                casing(x, 2.05, 1.42, 3.14, lime, .18)
                arch(x, 5.20, .71, .19, lime)
            for x in (-7.79, -4, 0, 4, 7.79):
                box(x, -.092, 3.91, .44, .21, 6.48, lime)
                box(x, -.14, 6.62, .63, .327, .25, sand)
            box(0, -.17, 6.99, 16.4, .38, .29, lime)
            gutter(-8.2, 8.2, -.43, 7.01)
    with local(-9.4, 0):
        box(0, 0, 2.26, 3.1, 5.1, 4.52, ochre)
        for s in (-1, 1):
            with local(0, s * 2.55, angle=0 if s < 0 else 180):
                sash(0, 1.38, 1.21, 1.78, 2, 4, iron, False)
                casing(0, 1.38, 1.21, 1.78)
        with local(angle=90):
            gable(5.1, 3.1, 4.52, 1.96, roof=tile, hip=True)
    section('Nave roof')
    gable(16, 8, 7.4, 3.27, cream, tile)
    with local(9.02, 0):
        section('Bell tower')
        box(0, 0, 7.59, 4.67, 4.67, 15.18, ochre)
        for z, w, h, m in [(.35, 4.89, .7, grey), (6.99, 5, .29, cream), (9.03, 4.91, .26, lime),
                           (12.71, 4.88, .17, lime), (14.97, 4.99, .27, lime), (15.21, 5.23, .22, cream)]:
            box(0, 0, z, w, w, h, m)
        for index, (x, y, a, w) in enumerate(sides(4.67, 4.67)):
            with local(x, y, angle=a):
                for s in (-1, 1):
                    box(s * 2.1, -.046, 7.84, .37, .13, 14.48, lime)
                if index == 1:
                    door(0, .32, 2.06, 3.26, wood, True, False)
                    cas = (0, .32, 2.06, 3.26)
                    casing(*cas, lime, .29)
                    arch(0, 3.58, 1.03, .29, lime)
                    stair(0, .32, 3.06, 2)
                    for u in (-1.62, 1.62):
                        lamp(u, 2.72)
                if index != 3:
                    for z, r, m in [(5.85, .63, lime), (5.85, .48, iron), (5.85, .41, glass_blue)]:
                        pipe((0, -.15 + r * .15, z), (0, .0, z), r, m, 24)
                sill = 10.998 if index == 3 else 9.54
                box(0, -.04, (sill + 11.52) / 2, 1.25, .105, 11.52 - sill, shadow)
                for j in range(3 if index == 3 else 12):
                    box(0, -.125, sill + .08 + j * .156, 1.25, .146, .075, green)
                casing(0, sill, 1.25, 11.52 - sill, lime, .164)
                arch(0, 11.52, .625, .168, lime)
                for dep, r, m in [(-.169, .93, iron), (-.203, .812, ivory)]:
                    pipe((0, dep, 13.86), (0, -.04, 13.86), r, m, 32)
                for j in range(12):
                    t = TAU * j / 12
                    beam((.626 * math.cos(t), -.225, 13.86 + .626 * math.sin(t)),
                         (.762 * math.cos(t), -.225, 13.86 + .762 * math.sin(t)), .043, iron)
                beam((0, -.257, 13.86), (.44, -.257, 14.09), .07, iron)
                beam((0, -.259, 13.86), (-.53, -.259, 14.16), .055, iron)
        section('Copper spire')
        with local(angle=45):
            drum(0, 0, 15.27, 3.78, 1.18, verdigris, 4, 2.42)
        for z, r, h, t, m in [(16.33, 1.975, .52, 1.42, verdigris), (16.85, 1.42, .49, 1.46, verdigris),
                              (17.34, 1.61, .16, 1.60, iron), (17.5, 1.60, 4.98, .057, verdigris)]:
            drum(0, 0, z, r, h, m, 8, t)
        for j in range(8):
            beam((1.61 * math.cos(j * TAU / 8), 1.61 * math.sin(j * TAU / 8), 17.51), (0, 0, 22.59), .049, iron)
        drum(0, 0, 22.41, .193, .29, ('zinc', 'dca75a'))
        drum(0, 0, 22.5, .052, 1.55, iron)
        box(0, 0, 23.54, .09, .99, .084, iron)


glass_blue = ('glass', '506369')
