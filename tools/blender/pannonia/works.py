"""Brick industrial exteriors at Csepely and Kesmark."""
import math
from mesh import box, beam, pipe, drum, prism, local, section, shade, TAU
from details import (sides, wall, sash, lamp, arch, door, gutter, gable, railing, ladder,
                     letters, grey, iron, ivory, tin, brick, cream, chalk, shadow, stone, teal, glass)

verdant = ('zinc', '49716a')
safety = ('enamel', 'e2a436')
soot = ('zinc', '484440')
buff = ('brick', 'f2d4b9')


def delivery(w, h, mat):
    door(0, 0, w, h, mat, True)
    for j in range(2):
        with local(y=-.163):
            sash((j - .5) * w * .48, h * .59, w * .401, h * .204, 4, 2, iron, False)
    box(0, -.236, h + .155, w + .875, .155, .202, iron)
    for t in (-1, 1):
        box(t * w * .39, -.188, h - .085, .139, .125, .57, iron)
        drum(t * (w / 2 + .245), -.606, 0, .103, 1.223, safety, 10)
        for z in (.27, .75):
            drum(t * (w / 2 + .245), -.606, z, .107, .212, iron, 10)


def works():
    # Four continuous roof monitors, glazed on the steep side.
    w, d = 36, 19
    for i, (x, y, a, b) in enumerate(sides(w, d)):
        with local(x, y, angle=a):
            section('Brick piers and spandrels')
            count = 8 if i % 2 == 0 else 4
            pitch = b / count
            holes = []
            for j in range(count):
                u = (j - (count - 1) / 2) * pitch
                load = (i in (0, 2) and j == 1) or (i % 2 and j == 2)
                holes.append((u, 0, 3.641, 4.477) if load else (u, 1.675, 3.438, 3.903))
            wall(b if i % 2 == 0 else b - .52, 0, 6.651, brick, holes, .26)
            for j in range(count + 1):
                u = (j / count - .5) * (b - .31)
                box(u, -.086, 3.216, .476, .295, 6.432, buff)
                box(u, -.101, .482, .643, .41, .964, grey)
                box(u, -.152, 6.221, .639, .38, .221, grey)
                drum(u, -.309, .122, .086, 6.182, tin, 8)
            box(0, -.063, 6.55, b + .111, .371, .246, grey)
            for j, (u, z, l, h) in enumerate(holes):
                if z == 0:
                    section('Steel loading bays')
                    with local(u, 0):
                        delivery(l, h, verdant)
                        box(0, -1.109, 5.224, l + .756, 2.312, .15, iron)
                        for t in (-1, 1):
                            beam((t * 1.82, -2.225, 5.253), (t * 1.82, 0, 6.135), .049, iron)
                        lamp(0, 4.934)
                        box(0, -.076, 5.854, .798, .174, .927, teal)
                        letters(str(i % 3 + 1), 5.556, .588, ivory, -.198)
                else:
                    section('Rolled steel windows')
                    sash(u, z, l, h, 6, 7, iron, frame=.066)
                    box(u, -.076, z - .036, l + .343, .279, .123, chalk)
                    box(u, -.037, z + h + .149, l + .353, .195, .241, grey)
                    box(u, -.05, .498, l + .35, .138, .996, stone)
                    box(u, -.037, 3.879, l, .117, .103, iron)
                    if j % 3 == 0:
                        # A propped-open hopper light.
                        for t in (-1, 1):
                            beam((u + t * .551, -.399, 3.21), (u + t * .551, -.039, 3.852), .054, iron)
                        box(u, -.39, 3.205, 1.168, .074, .069, iron)
                        prism([(u - .536, -.385, 3.219), (u + .536, -.385, 3.219),
                               (u + .536, -.04, 3.851), (u - .536, -.04, 3.851)], (0, .044, 0), glass)
            if i == 0:
                section('Factory lettering')
                with local(5.007, -.447, 0):
                    box(0, 0, 6.652, 14.418, .232, 1.964, shade(verdant, .8))
                    for t in (-1, 1):
                        box(0, -.122, 6.652 + t * .901, 14.339, .066, .077, ivory)
                    letters('CSEPELY', 6.037, 1.234, ivory, -.226)
    section('North light roof')
    for j in range(4):
        with local(-18 + j * 9, 0):
            # Continuous sloping seam roofs with individual raised battens.
            prism([(0, -9.751, 6.684), (8.089, -9.751, 9.934), (8.089, 9.751, 9.934),
                   (0, 9.751, 6.684)], (0, 0, -.186), ('zinc', '7f8787'))
            for k in range(31):
                y = (k - 15) * .642
                beam((0, y, 6.69), (8.099, y, 9.94), .056, tin, .058)
            box(8.057, 0, 9.93, .31, 19.63, .174, iron)
            for t in (-1, 1):
                with local(0, -t * d / 2):
                    prism([(0, 0, 6.621), (9, 0, 6.621), (8.075, 0, 9.845)][::t], (0, t * .199, 0), buff)
                    for k in range(4):
                        box(6.74, -t * .037, 7.46 + .227 * k, 1.377, .119, .113, iron)
            section('Clerestory glass')
            prism([(9, -9.521, 6.631), (9, 9.521, 6.631), (8.083, 9.521, 9.881),
                   (8.083, -9.521, 9.881)], (-.139, 0, 0), ('glass', '76898a'))
            for k in range(25):
                y = (k / 24 - .5) * 19.068
                beam((9.017, y, 6.62), (8.101, y, 9.888), .078, iron)
            for k in range(4):
                box(9.01 - .917 * k / 3, 0, 6.672 + 1.067 * k, .102, 19.257, .093, iron)
            section('North light roof')
    section('Extraction')
    for x in (-14, -5, 4, 13):
        drum(x, 5.933, 7.42, .622, 2.775, tin, 20)
        drum(x, 5.933, 10.173, .65, .384, iron, 20)
        drum(x, 5.933, 10.542, .946, .398, tin, 20, .27)


def boiler():
    # Coal-fired sugar works. Arched lights, crane door, pipe rack and a freestanding stack.
    with local(-2.9, 0):
        section('Boiler house')
        box(0, 0, .336, 20.142, 11.211, .672, stone)
        box(0, 0, 5.361, 20, 11, 9.378, buff)
        for i, (x, y, a, b) in enumerate(sides(20, 11)):
            with local(x, y, angle=a):
                section('Bands and piers')
                n = 5 if i % 2 == 0 else 3
                for j in range(n + 1):
                    u = (j / n - .5) * (b - .303)
                    box(u, -.147, 4.886, .47, .406, 9.768, brick)
                    box(u, -.222, 9.567, .728, .498, .456, grey)
                    box(u, -.188, .733, .729, .456, 1.466, grey)
                for z in (1.581, 8.133, 9.778):
                    box(0, -.068, z, b + .142, .212, .158, chalk)
                section('Arched lights')
                for j in range(n):
                    u = (j - (n - 1) / 2) * b / n
                    if i == 0 and j == 2:
                        with local(u, -.233):
                            delivery(3.168, 4.045, ('board', '753b29'))
                            lamp(0, 4.745)
                        sash(u, 5.685, 2.236, 2.457, 4, 4, iron, False)
                    else:
                        sash(u, 1.909, 2.236, 6.238, 4, 9, iron, False)
                        box(u, -.133, 1.824, 2.623, .344, .211, chalk)
                        box(u, -.133, 4.722, 2.26, .178, .145, iron)
                    with local(0, -.148):
                        arch(u, 8.124, 1.118, .238, chalk)
                        for t in (-1, 1):
                            box(u + t * 1.226, -.008, 5.003, .211, .137, 6.242, shade(brick, .83))
                if i % 2 == 0:
                    gutter(-10.348, 10.348, -.465, 9.793)
                else:
                    box(0, -.075, 9.918, 10.707, .271, .143, cream)
                    for r, dep, m in ((.865, -.141, grey), (.675, -.196, shadow)):
                        pipe((0, dep, 11.38), (0, 0, 11.38), r, m, 20)
                    for k in range(-2, 3):
                        box(0, -.214, 11.38 + k * .222, 1.31 - .148 * abs(k), .108, .064, iron)
        section('Standing seam roof')
        gable(20, 11, 10.05, 3.045, brick, verdant, .414, ribs=40, trim=iron)
        for u in (-6.06, -2.09, 1.98, 6.12):
            drum(u, 0, 12.51, .523, 1.455, iron, 16)
            drum(u, 0, 13.954, .742, .449, tin, 16, .334)
    section('Chimney')
    with local(10.94, 1.387):
        drum(0, 0, 0, 2.513, 1.332, grey, 16)
        drum(0, 0, 1.32, 2.255, 4.333, brick, 24, 2.008)
        drum(0, 0, 5.643, 2.214, .376, chalk, 24)
        drum(0, 0, 6.013, 1.923, 24.348, brick, 36, 1.199)
        for j in range(14):
            z = 6.681 + j * 1.766
            r = 1.92 - (z - 6.013) * .0298
            drum(0, 0, z, r + .057, .093, iron, 36)
        for j in range(3):
            z = 21.622 + j * 3.038
            r = 1.944 - (z - 6.013) * .0298
            drum(0, 0, z, r, 1.382, cream, 36, r - .041)
        drum(0, 0, 30.055, 1.37, .331, iron, 36)
        drum(0, 0, 30.373, 1.247, .523, shade(brick, .55), 36)
        drum(0, 0, 30.891, 1.36, .172, soot, 36)
        drum(0, 0, 31.062, 1.19, .013, shadow, 36)
        for z, r in ((19.132, 2.116), (28.371, 1.893)):
            drum(0, 0, z, r, .133, iron, 32)
            for i in range(20):
                a, b = TAU * i / 20, TAU * (i + 1) / 20
                x, y = r * math.cos(a), r * math.sin(a)
                drum(x, y, z, .031, 1.12, iron, 6)
                for k in (.58, 1.085):
                    beam((x, y, z + k), (r * math.cos(b), r * math.sin(b), z + k), .041, iron)
                if i % 2 == 0:
                    beam((x, y, z), (x * .58, y * .58, z - .783), .073, iron)
        pipe((-2, 0, 3.344), (-4.691, 0, 3.344), 1.215, iron, 24)
    section('Service deck')
    box(7.845, -2.216, 5.203, 1.475, 7.212, .178, iron)
    railing((8.515, -5.781), (8.515, 1.329), 5.289, mat=safety)
    ladder(7.799, -5.992, .098, 6.212, safety)
    for k in range(4):
        y = -5.118 + k * 1.776
        beam((8.497, y, 5.129), (7, y, 3.631), .139, iron)
    section('Steam pipes')
    for k in range(2):
        y = -6.18 - .631 * k
        z = 3.226 + .31 * k
        pipe((1.664, y, z), (10.986, y, z), .217, tin, 16)
        for j in range(8):
            x = 2.079 + 1.191 * j
            pipe((x, y, z), (x + .132, y, z), .292, iron, 12)
        pipe((1.66, y - .167, z), (1.66, -5.42, z), .216, tin, 16)
        pipe((10.85, y - .193, z), (10.85, .539, z), .216, tin, 16)
    for x in (2.503, 6.328, 10.257):
        box(x, -6.432, 1.515, .216, .282, 3.03, iron)
        box(x, -6.462, 2.986, .193, 1.433, .168, iron)
