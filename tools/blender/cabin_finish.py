"""Decorative floor and upholstery for the game. All interpolation and wear are art choices.
Uses Builder's existing body frame. No changes to layout, actor pivots or collision.
"""
from math import cos, exp, pi, sin, sqrt

from mathutils import Vector


def softened(section):
    """Keep feet and cap. Ease each intermediate shoulder between its straight folds."""
    result = list(section[:3])
    for i in range(3, len(section)):
        a, p, c = (Vector(section[j % len(section)]) for j in (i-1, i, i+1))
        r = min(.061, (a-p).length*.38, (c-p).length*.38)
        left = p + (a-p).normalized()*r
        right = p + (c-p).normalized()*r
        for j in range(6):
            t = j / 5
            result.append(tuple(left.lerp(p, t).lerp(p.lerp(right, t), t)))
    return result


def solid(b, mat, xs, ys, sample):
    """Make a closed patch from a grid of pairs of body-space points (inside, outside)."""
    def vert(p):
        x, y, z = p
        return b.bm.verts.new((y, -x, z))

    def face(*vs):
        b.bm.faces.new(vs).material_index = slot

    slot = b.mat(mat)
    prev = None
    for j, y in enumerate(ys):
        row = [tuple(vert(v) for v in sample(x, y)) for x in xs]
        if j == 0 or j == len(ys)-1:
            for a, c in zip(row, row[1:]):
                face(a[0], c[0], c[1], a[1])
        if prev is not None:
            for k in (0, -1):
                a, c = prev[k], row[k]
                face(a[0], c[0], c[1], a[1])
            for i in range(1, len(xs)):
                for k in (0, 1):
                    face(prev[i-1][k], prev[i][k], row[i][k], row[i-1][k])
        prev = row


def shoulder(b, section, start, end, lining=None):
    """Roll both exposed end rims into their end faces instead of cutting straight across."""
    sec = softened(section)
    idx = b.mat('Paint_Interior')
    span = min(end-start, .22)
    cx = (max(x for x, z in sec)+min(x for x, z in sec))*.5
    cz = (max(z for x, z in sec)+min(z for x, z in sec))*.5
    radius = min(.021, .084*span)
    rings = []
    for j in range(10):
        angle = min(j, 9-j)*pi/8
        shift = radius*(1-cos(angle))
        squeeze = .057*(1-sin(angle))
        y = start+shift if j < 5 else end-shift
        ring = []
        for k, (x, z) in enumerate(sec):
            side = x+(cx-x)*squeeze
            height = z+(cz-z)*squeeze
            if lining is not None:
                if k in (1, 2):
                    side = (1 if x > 0 else -1)*(lining(y)+.003)
                if k < 2:
                    height = z-.002
            ring.append(b.bm.verts.new((y, -side, height)))
        if rings:
            prev = rings[-1]
            for i in range(len(ring)):
                b.bm.faces.new((prev[i-1], prev[i], ring[i], ring[i-1])).material_index = idx
        rings.append(ring)
    for cap in (rings[0], rings[-1]):
        b.bm.faces.new(cap).material_index = idx


def pressed_floor(b, sp, base):
    """Continuous formed sheet. The earlier separate solids produced a vertical slot.
    Broad channels are artistic blends between the documented high and low areas.
    """
    step, channel = sp['forward_step'], sp['channel']
    x0, x1 = sp['x_from_m'], sp['x_to_m']
    y0, y1 = sp['y_from_m'], sp['y_to_m']
    left, right = sorted(x1-(x1-x0)*k for k in sp['ribbed_from_right'])
    ribs = sp['rib_y_m']
    bend = step['y_m']
    a, c = channel['x_from_m'], channel['x_to_m']
    span = c-a
    projections = [(left, .038), (right, .047)]

    def knots(low, high, features):
        pts = [low]
        for point in sorted(features):
            if pts[-1]+.003 < point < high-.003:
                pts.append(point)
        return pts+[high]

    def ease(t):
        t = max(0., min(1., t))
        return t*t*(3-2*t)

    def bead(t):
        return .5+.5*cos(pi*min(abs(t), 1.))

    def surface(x, y):
        # Ease the height change diagonally into the valley. Maintain a single low
        # datum through the transition, never add the step drop to the recess.
        down = ease((y-bend+.108)/.216) * ease((x-a+span*.68)/(span*1.36))
        groove = bead((x-(a+c)*.5)/(span*1.08))
        relief = max(.0, sp['z_top_m']-step['z_top_m'])
        drop = relief*down + channel['drop_m']*.46*groove*(1-down)
        crown = max(bead((x-centre)/r) for centre, r in projections)
        rib = max(bead((y-yi)/.04) for yi in ribs)
        taper = ease((x-left+.025)/.099)*ease((right+.019-x)/.11)
        z = sp['z_top_m']-drop+.011*crown+.012*rib*taper*(1-.74*groove)
        return (x, y, base), (x, y, z)

    # Closely spaced samples at the rolls, wide ones on the flats.
    sx = [cx+radius*k/3 for cx, radius in projections for k in range(-3, 4)]
    sx += [a+span*k/6 for k in range(-4, 11)] + [right-.09, right-.14, left+.071, c+.137]
    sy = [yi+.04*k/3 for yi in ribs for k in range(-3, 4)]
    sy += [bend+.018*k for k in range(-6, 7)]
    solid(b, 'Osa_Aisle', knots(x0, x1, sx), knots(y0, y1, sy), surface)





def grid(n):
    return [2*i/n-1 for i in range(n+1)]


def rounded(x, y, w, h, radius):
    """Continuously map corners onto a round perimeter without splitting the patch."""
    u, v = x*w/2, y*h/2
    a, c = abs(u)-w/2+radius, abs(v)-h/2+radius
    if min(a, c) > 0:
        k = max(a, c)/sqrt(a*a+c*c)-1
        u += (1 if x > 0 else -1)*k*a
        v += (1 if y > 0 else -1)*k*c
    return u, v


def cushion(b, centre, u, v, out, size, radius, phase=0.):
    """A shallow crown, uneven compression, rolled shoulder and short seam gathers."""
    w, h, depth = size

    def surface(x, y):
        a, c = rounded(x, y, w, h, radius)
        point = centre + u*a + v*c
        crown = ((1-x*x)*(1-y*y))**.55
        pressure = exp(-((x-.16*cos(phase))**2*4 + (y+.13)**2*6))
        gather = sum(exp(-((x-x0+.13*y)/.053)**2-((y-y0)/.29)**2)
                     for x0, y0 in [(-.52,-.86), (.28,-.85), (.62,.92), (-.14,.87)])
        lip = max(abs(x), abs(y))
        dent = .0022*gather + .0017*exp(-((lip-.89)/.034)**2)
        roll = .009*(1-sqrt(max(0., 1-(max(lip-.89, 0.)/.11)**2)))
        fold = .003*sin(8*x+2*y+phase)*sin(6*y-3*x)*crown
        rise = .022*crown - .010*pressure - .010 - dent - roll + fold
        return point-out*depth, point+out*min(.002, rise)
    # A denser roll near the edge keeps the silhouette from looking cut out.
    def spacing(n):
        return [sin(t*pi/2) for t in grid(n)]
    solid(b, 'Osa_Pad', spacing(32), spacing(26), surface)


def pouch(b, centre, u, v, out, size, flap, tab=False):
    """Draped pouch with a gathered side, bound flap, and an optional curling tab."""
    w, h, depth = size
    dx, dy, fw, fh = flap

    def cloth(a, c):
        x, y = 2*a/w, 2*c/h
        tuck = exp(-((x+.78)/.18)**2-((y+.22)/.46)**2)
        along = (1-y*y)*(.004*sin(5*y+2*x)+.011*tuck)
        drop = -.011*(1-x*x)*(.6-.4*y)+.004*sin(5*x+1)*(.45-.55*y)
        pinch = .005*sin(14*x+3*y)*exp(-((y-.91)/.36)**2)
        folds = .004*sin(7*x+2*y+.3)+.003*sin(8*y-2*x)-.013*tuck+pinch
        return centre+u*(a+along)+v*(c+drop)+out*(depth/2-.006*(x*x+y*y)+folds)

    def body(x, y):
        a, c = rounded(x, y, w, h, .039)
        skin = cloth(a, c)
        return skin-out*(depth-.012), skin
    solid(b, 'Osa_Cloth', grid(18), grid(16), body)

    def lip(x, y):
        a, c = rounded(x, y, fw, fh, .024)
        return cloth(a+dx, c+dy)+out*(.006+.007*(1-y)/2+.002*sin(6*x+1.5*y))

    def cover(x, y):
        p = lip(x, y)
        return p-out*.005, p
    xs, ys = grid(16), grid(12)
    solid(b, 'Osa_Cloth', xs, ys, cover)
    border = ([lip(-1, y) for y in reversed(ys[1:])] + [lip(x, -1) for x in xs[:-1]]
              + [lip(1, y) for y in ys])
    b.tube(border, .0024, 'Osa_Binding', seg=6)
    if tab:
        def strap(x, y):
            t = (1-y)*.5
            a, c = dx+.016+.014*x+.009*sin(3*t), dy-fh/2+.012-.119*t
            p = cloth(a, c)+out*(.016+.005*sin(5*t)+.011*t**5)
            return p-out*.004, p
        solid(b, 'Vinyl_Brown', [-1., 0., 1.], grid(15), strap)


def webbing(b, start, bend, end, side):
    """Twisted flat webbing with unequal slack and a fold under the gathered end."""
    def sample(x, y):
        t = .5*(y+1)
        p = start.lerp(bend, t).lerp(bend.lerp(end, t), t)
        wave = sin(pi*t)
        slack = .055 if side < 0 else .032
        p += Vector((side*.012*wave, -slack*wave+.008*sin(15*t)*wave, -.026*wave))
        tangent = (bend-start).lerp(end-bend, t).normalized()
        across = Vector((1, .3*sin(t*5+side), .16*cos(t*6))).normalized()
        normal = tangent.cross(across).normalized()
        p += across*(x*.014*(1-.22*exp(-((t-.1)/.07)**2)))
        p += normal*(.0015*x*x+.004*sin(t*24)*exp(-((t-.19)/.13)**2))
        return p-normal*.0014, p+normal*.0014
    solid(b, 'Osa_Cloth', grid(4), grid(20), sample)


def preserve_envelope(b):
    """Hold the November FBX pivot and extents. Only flex the last part of the new fabric.

    Limits are local mesh extrema from the previous art. Never scale the rigid seat frame.
    """
    limits = {'SM_CabSeat': [(0, min, -.5724708), (2, max, .4917627)],
              'SM_OperatorSeat': [(2, min, -.316385), (2, max, .724108)]}
    soft = {'Osa_Pad', 'Osa_Cloth', 'Osa_Binding', 'Vinyl_Brown'}
    verts = {v for f in b.bm.faces if b.materials[f.material_index] in soft for v in f.verts}
    for axis, extreme, target in limits[b.name]:
        edge = extreme(v.co[axis] for v in verts)
        if abs(target-edge) > .012:
            raise ValueError('Review the changed seat envelope before export')
        for v in verts:
            t = max(0., 1-abs(v.co[axis]-edge)/.035)
            v.co[axis] += (target-edge)*t*t*(3-2*t)


def plinth(b, trace, base, top):
    """One rounded deck with a return around the existing opening."""
    import bmesh
    x0, x1 = trace.DECK_X
    low, high = trace.DECK_AFT_Y, trace.DECK_FORE_Y
    a, c = trace.GAP_X
    cut = trace.GAP_AFT_Y
    contour = [(x0, low), (x1, low), (x1, high), (c, high),
               (c, cut), (a, cut), (a, high), (x0, high)]
    slot = b.mat('Paint_Interior')
    rings = [[b.bm.verts.new((y, -x, z)) for x, y in contour] for z in (base, top)]
    bottom, upper = rings
    faces = [b.bm.faces.new(bottom[::-1]), b.bm.faces.new(upper)]
    for i in range(len(contour)):
        faces.append(b.bm.faces.new((bottom[i-1], bottom[i], upper[i], upper[i-1])))
    for f in faces:
        f.material_index = slot
    b.bm.normal_update()
    selected = {e for v in upper for e in v.link_edges}
    bmesh.ops.bevel(b.bm, geom=list(selected), offset=.017, segments=4, profile=.54,
                    affect='EDGES', clamp_overlap=True, material=slot)


def gathered_lining(b):
    """One tied textile on a clear section of lining. Decorative interpretation of g082-b.
    Position and pleating are game art estimates. Keep the panel gathered.
    """
    centre = Vector((-.865, 2.92, 1.28))
    height = .902

    def cloth(x, y):
        t = .5*(1+y)
        tie = exp(-((t-.26)/.088)**2)
        u = .053*(1-.61*tie)*x+.006*sin(5*t)+.003*sin(6*x+8*t)*(1-tie)
        phase = x*11.8+2.3*t+1.26*sin(7*t+1.9*x)+.61*sin(3*x-3*t)
        v = (.012*sin(phase)+.004*sin(22*x-7*t)+.004*cos(11*t+2*x))*(1-.56*tie)
        z = height*t + (.012*sin(8*x)+.006*cos(3*x))*(1-t)**6
        p = centre + Vector((u, v, z))
        return p-Vector((0, .002, 0)), p+Vector((0, .002, 0))

    solid(b, 'Osa_Cloth', grid(32), grid(24), cloth)
    b.rounded_box(centre+Vector((.004, 0, .26*height)), (.056, .026, .026), .011,
                  'Osa_Binding', seg=4)
