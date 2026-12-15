"""A market street frontage and a five-floor concrete panel walk-up."""
from mesh import box, beam, drum, prism, local, section, shade
from details import (sides, wall, sash, casing, lamp, stair, door, arch, gutter, stack,
                     gable, letters, rng, grey, iron, ivory, teal, tin, tile, cream, green, coal, chalk, lime, stone, blue, shadow)


def awning(x, z, w):
    with local(x, 0, z):
        for j in range(13):
            a = w * (j / 13 - .5)
            b = a + w / 13
            m = ('render', 'b13f2e') if j % 2 == 0 else cream
            prism([(a, -1.29, -.5), (b, -1.29, -.5), (b, -.08, 0), (a, -.08, 0)], (0, 0, -.032), m)
            box((a + b) / 2, -1.29, -.595, b - a, .031, .18, m)
        for s in (-1, 1):
            beam((s * w * .47, -1.27, -.54), (s * w * .47, -.05, -1.05), .039, iron)


def market():
    straw = ('render', 'eed099')
    box(0, 0, .124, 18.18, 10.66, .248, stone)
    for i, (x, y, a, w) in enumerate(sides(18, 10.5)):
        with local(x, y, angle=a):
            xs = [-6.98, -3.49, 0, 3.49, 6.98] if i % 2 == 0 else [-3.16, 0, 3.16]
            section('Street level')
            apertures = []
            for u in xs:
                if i == 0:
                    apertures.append((u, .25 if u == 0 else .48, 1.99 if u == 0 else 2.73,
                                      2.37 if u == 0 else 2.53))
                elif i == 2 and u == 0:
                    apertures.append((u, .25, 2.42, 3.18))
                else:
                    apertures.append((u, .86, 1.52, 2.06))
            wall(w if i % 2 == 0 else w - .5, .24, 3.84, cream, apertures)
            for u, z, b, h in apertures:
                casing(u, z, b, h, teal if i == 0 else straw, .108)
                if z == .25:
                    door(u, z, b, h, teal, True)
                    stair(u, z, b + .48, 2)
                    if i == 0:
                        arch(u, z + h, b / 2, .146, teal)
                        for s in (-1, 1):
                            lamp(s * 1.43, 2.68)
                elif i == 0:
                    sash(u, z, b, h, 3, 1, teal, frame=.092)
                    box(u, -.017, 2.36, b, .091, .097, teal)
                    box(u, -.046, .342, b + .25, .14, .213, teal)
                    awning(u, 3.264, b + .24)
                else:
                    sash(u, z, b, h, 2, 3, green)
            section('String courses and quoins')
            for t in (-1, 1):
                for j in range(10):
                    box(t * (w / 2 - .186), -.065, .408 + .354 * j, .565 if j % 2 else .441, .157, .326, straw)
                box(t * (w / 2 - .194), -.077, 5.922, .375, .162, 3.66, cream)
            for height, breadth, d, m in [(3.758, .16, .19, straw), (3.899, .124, .248, cream),
                                          (4.08, .214, .184, lime), (4.737, .084, .133, cream),
                                          (7.435, .126, .119, cream), (7.714, .2, .235, cream),
                                          (7.89, .182, .313, lime)]:
                box(0, -d / 2 + .01, height, w + 2 * d - .016, d, breadth, m)
            count = int(w / .413)
            for j in range(count):
                box(w * ((j + .5) / count - .5), -.068, 7.562, .181, .206, .159, chalk)
            section('Upper rooms')
            wall(w if i % 2 == 0 else w - .5, 3.84, 8, straw, [(u, 4.86, 1.38, 1.982) for u in xs])
            for u in xs:
                sash(u, 4.86, 1.38, 1.982, 2, 3, green)
                casing(u, 4.86, 1.38, 1.982, lime, .143)
                box(u, -.084, 7.038, 1.825, .237, .135, cream)
                box(u, -.113, 7.134, 1.979, .282, .064, lime)
                for s in (-1, 1):
                    box(u + s * .632, -.097, 4.576, .146, .22, .314, cream)
                box(u, -.101, 4.815, 1.892, .362, .129, chalk)
                if i == 0 and u == 0:
                    prism([(-1.272, -.22, 7.17), (1.272, -.22, 7.17), (0, -.22, 7.61)], (0, .22, 0), cream)
            section('Rainwater')
            gutter(-w / 2 - .245, w / 2 + .245, -.413, 7.766, False)
            if i in (0, 2):
                for t in (-1, 1):
                    drum(t * (w / 2 - .127), -.309, .05, .067, 7.74, tin)
            if i == 0:
                section('Enamel sign')
                box(0, -.36, 4.11, 2.95, .23, .853, teal)
                for j in (-1, 1):
                    box(0, -.476, 4.11 + j * .37, 2.86, .038, .036, ivory)
                letters('ABC', 3.863, .488, ivory, -.515)
    section('Hipped roof and dormers')
    gable(18, 10.5, 8, 3.61, roof=shade(tile, .68), hip=True, over=.355)
    for x in (-3.085, 0, 3.085):
        with local(x, -3.85, 8.68):
            box(0, .83, .59, 1.437, 1.666, 1.18, cream)
            sash(0, .19, .903, .827, 2, 2, green, False)
            casing(0, .19, .903, .827)
            with local(0, .83, angle=90):
                gable(1.705, 1.437, 1.18, .533, cream, shade(tile, .63), over=.112)
    for s in (-1, 1):
        stack(4.2 * s, .66, 10.107, 12.11)


def balcony(x, z, paint):
    with local(x, 0, z):
        box(0, -.827, .015, 3.781, 1.696, .163, grey)
        box(0, -1.658, .026, 3.815, .102, .194, chalk)
        for s in (-1, 1):
            box(s * 1.84, -.807, .512, .099, 1.567, 1.019, chalk)
            box(s * 1.845, -1.582, .605, .064, .086, 1.176, iron)
        for i in range(3):
            box((i - 1) * 1.183, -1.604, .563, 1.142, .069, .756, paint)
        for i in range(4):
            box((i - 1.5) * 1.183, -1.563, .622, .048, .069, 1.169, iron)
        box(0, -1.571, 1.191, 3.82, .081, .057, iron)
        for j in range(16):
            box((j - 7.5) * .221, -1.577, 1.064, .021, .024, .231, iron)


def flats():
    # Five levels at the map's 2.8 m storey height. Two stairwells, twelve 3.4 m bays.
    warm = ('cast', 'e8dfcb')
    apricot = ('cast', 'd18059')
    petrol = ('cast', '478080')
    w, d = 40.8, 11.32
    box(0, 0, .239, w + .12, d + .12, .478, stone)
    box(0, 0, 7.463, w - .12, d - .12, 14.004, coal)
    for i, (x, y, a, width) in enumerate(sides(w, d)):
        with local(x, y, angle=a):
            for k in range(5):
                z = .477 + 2.8 * k
                section('Concrete panels')
                if i % 2:
                    for j in range(3):
                        xj = (j - 1) * d / 3
                        box(xj, -.011, z + 1.4, d / 3 - .031, .15, 2.767, petrol if j == 1 else warm)
                        if j == 1:
                            with local(xj, -.093, z):
                                sash(0, .951, 1.44, 1.39, 2, 1, ivory, False, blinds=k == 2)
                                box(0, -.077, .9, 1.63, .228, .094, chalk)
                    continue
                for j in range(12):
                    u = (j - 5.5) * 3.4
                    landing = (j % 6 == 2 and i == 0)
                    projecting = j % 6 in (0, 4) if i == 0 else j % 6 in (1, 4)
                    paint = apricot if j < 6 else petrol
                    with local(u, -.012, z):
                        section('Concrete panels')
                        box(0, 0, 1.4, 3.369, .148, 2.77, paint if landing else shade(warm, rng.uniform(.84, 1.08)))
                        with local(y=-.085):
                            if projecting:
                                section('Balconies')
                                sash(-.738, .155, .912, 2.189, 1, 2, ivory, False)
                                sash(.547, .832, 1.59, 1.515, 2, 1, ivory, False)
                                balcony(0, 0, paint if k % 3 else chalk)
                                if k == 4:
                                    box(0, -.834, 2.746, 3.77, 1.69, .141, warm)
                            elif landing:
                                section('Stairwells')
                                if k == 0:
                                    stair(0, .477, 3.06, 3)
                                    sash(0, .006, 2.139, 2.32, 4, 2, teal, False, .082)
                                    for t in (-1, 1):
                                        box(t * .197, -.157, 1.062, .043, .086, .477, tin)
                                    box(0, -1., 2.537, 3.324, 2.037, .151, chalk)
                                    box(1.36, -.047, 1.923, .423, .097, .502, blue)
                                    letters(str(1 + j // 6), 1.797, .24, ivory, -.126)
                                else:
                                    sash(0, .159, 1.83, 2.329, 3, 4, ivory, False)
                            else:
                                section('Windows')
                                sash(0, .853, 2.163, 1.509, 3, 1, ivory, False, blinds=rng.random() < .26)
                                box(0, -.076, .831, 2.31, .223, .076, chalk)
    section('Flat roof and flues')
    box(0, 0, 14.48, w + .32, d + .39, .201, grey)
    box(0, 0, 14.605, w - .09, d - .09, .103, iron)
    for x, y, a, width in sides(w, d):
        with local(x, y, angle=a):
            box(0, 0, 14.756, width + .16, .188, .439, warm)
            box(0, 0, 14.997, width + .28, .273, .084, tin)
    for j in range(2):
        x = -11.9 + j * 20.4
        box(x, -1.06, 15.561, 3.381, 3.818, 1.901, warm)
        box(x, -1.06, 16.594, 3.65, 4.123, .17, tin)
        for side in (-1, 1):
            box(x, -1.06 + side * 1.914, 15.786, 2.249, .101, .742, iron)
            for k in range(5):
                box(x, -1.06 + side * 1.98, 15.5 + k * .145, 2.253, .051, .054, grey)
        # Roof television aerials.
        drum(x + .5, .46, 16.58, .038, 2.43, tin)
        for k in range(2):
            box(x + .51, .46, 18.26 + k * .55, 1.69, .041, .041, iron)
            for p in range(6):
                box(x - .265 + .3 * p, .46, 18.276 + k * .55, .025, 1.107 - .12 * p, .022, tin)
    for u in (-18, -9, -4, 2, 12, 18):
        box(u, 2.331, 15.249, 1.25, .736, 1.216, grey)
        box(u, 2.331, 15.879, 1.27, .75, .149, shadow)
        box(u, 2.331, 16.02, 1.511, .989, .136, chalk)
