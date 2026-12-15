"""Map-frame geometry. Complex numbers store (east, north). Local +X is u."""
import cmath
import math
from collections import defaultdict
from dataclasses import dataclass


def xy(p):
    return [round(p.real, 4), round(p.imag, 4)]


def cross(a, b):
    return (a.conjugate()*b).imag


def bins(a, b, pad, step):
    for x in range(math.floor((min(a.real, b.real)-pad)/step),
                   math.floor((max(a.real, b.real)+pad)/step)+1):
        for y in range(math.floor((min(a.imag, b.imag)-pad)/step),
                       math.floor((max(a.imag, b.imag)+pad)/step)+1):
            yield x, y


class Index:
    def __init__(self, step):
        self.step = step
        self.grid = defaultdict(list)

    def insert(self, item, a, b, pad):
        for tile in bins(a, b, pad, self.step):
            self.grid[tile].append(item)

    def around(self, p, r):
        seen = set()
        for tile in bins(p, p, r, self.step):
            for obj in self.grid.get(tile, ()):
                if id(obj) not in seen:
                    seen.add(id(obj))
                    yield obj


@dataclass
class Rect:
    p: complex
    u: complex
    w: float
    d: float

    def radius(self):
        return .5 * math.hypot(self.w, self.d)

    def half(self, axis):
        v = self.u.conjugate() * axis
        return .5 * (self.w*abs(v.real) + self.d*abs(v.imag))

    def overlaps(self, other, margin=0):
        delta = self.p - other.p
        if abs(delta) > self.radius() + other.radius() + margin:
            return False
        for axis in (self.u, self.u*1j, other.u, other.u*1j):
            if abs((delta * axis.conjugate()).real) >= self.half(axis) + other.half(axis) + margin - 1e-6:
                return False
        return True


@dataclass
class Segment:
    name: str
    kind: str
    width: float
    a: complex
    b: complex
    z0: float
    z1: float
    chain: float

    def __post_init__(self):
        self.length = abs(self.b-self.a)
        self.u = (self.b-self.a)/self.length
        self.rect = Rect((self.a+self.b)/2, self.u, self.length, self.width)

    def nearest(self, p):
        t = min(self.length, max(0, ((p-self.a)*self.u.conjugate()).real))
        return self.a + self.u*t

    def hit(self, other):
        det = cross(self.u, other.u)
        if abs(det) < 1e-7:
            return None
        delta = other.a - self.a
        t, s = cross(delta, other.u)/det, cross(delta, self.u)/det
        if -1e-5 <= t <= self.length+1e-5 and -1e-5 <= s <= other.length+1e-5:
            return self.a + t*self.u
        return None


def branch_shape(arms):
    """Choose a topological family. Heading and width get a second test before stamping."""
    if len(arms) == 4:
        return "cross"
    if len(arms) == 3:
        opposed = any((a*b.conjugate()).real < -.94 for a in arms for b in arms)
        return "tee" if opposed else "fork"
    if len(arms) == 2:
        return "straight" if (arms[0]*arms[1].conjugate()).real < -.98 else "bend"
    return None


def match_ports(item, arms, tolerance_deg=5):
    """Match one centreline per central port. Offset tiles need full offset geometry."""
    ports = item["ports"]
    if len(arms) != len(ports) or not arms or any(offset for _, offset in ports):
        return None
    compass = dict(N=1j, E=1, S=-1j, W=-1)
    template = [compass[side] for side, _ in ports]
    for arm in arms:
        rotation = arm/template[0]
        rest = list(arms)
        for u in template:
            closest = min(rest, key=lambda v: abs(v-rotation*u))
            if abs(closest-rotation*u) > 2*math.sin(math.radians(tolerance_deg)/2):
                break
            rest.remove(closest)
        else:
            return math.degrees(cmath.phase(rotation))
    return None


class Network:
    def __init__(self, lines, buffers):
        self.index = Index(64)
        self.roads = {}
        self.sources = {}
        self.buffers = buffers
        self.nodes = {}
        self.keepouts = Index(32)
        for source, kind, width, pts in sorted(lines, key=lambda line: (line[1] not in ("rail", "water"), line[0], line[3][0])):
            # Country strips can be clipped into multiple detail areas. Keep the
            # original ID for lookup, and give each piece a stable geographic key.
            base = "field" if source.startswith("farm_track_") else source
            name = f"{base}@{round(pts[0][0]*100)},{round(pts[0][1]*100)}:{round(pts[-1][0]*100)},{round(pts[-1][1]*100)}"
            chain, parts = 0.0, []
            for a, b in zip(pts, pts[1:]):
                x, y = complex(*a[:2]), complex(*b[:2])
                if abs(x-y) < .001:
                    continue
                seg = Segment(name, kind, width, x, y, a[2], b[2], chain)
                parts.append(seg)
                chain += seg.length
                if kind not in ("water", "rail"):
                    self.intersections(seg)
                self.index.insert(seg, x, y, width/2 + buffers[kind])
            if kind not in ("water", "rail") and parts:
                if name in self.roads:
                    raise ValueError(f"Duplicate road strip {name}")
                self.roads[name] = parts
                self.sources[name] = source
        for key, node in self.nodes.items():
            self.keepouts.insert(key, node["p"], node["p"], 0)

    def intersections(self, seg):
        # A long or densely sampled line can touch the same node more than once.
        for other in self.index.around(seg.rect.p, seg.length/2):
            if other.name == seg.name or other.kind == "water":
                continue
            p = seg.hit(other)
            if p is None:
                continue
            key = tuple(round(c, 2) for c in (p.real, p.imag))
            node = self.nodes.setdefault(key, {"p": p, "roads": {}, "arms": [], "rail": False})
            for part in (seg, other):
                if part.kind == "rail":
                    node["rail"] = True
                    node["rail_axis"] = part.u
                    node["rail_z"] = part.z0 + abs(p-part.a)/part.length*(part.z1-part.z0)
                    continue
                node["roads"][part.name] = part
                for end in (part.a, part.b):
                    if abs(end-p) > .01:
                        arm = (end-p)/abs(end-p)
                        if all(abs(v-arm) > .01 for v in node["arms"]):
                            node["arms"].append(arm)

    def nearby(self, p, radius, kinds):
        choices = []
        for s in self.index.around(p, radius):
            if s.kind in kinds:
                q = s.nearest(p)
                if abs(q-p) <= radius:
                    choices.append((abs(q-p), s.name, s.chain, q, s))
        return min(choices, key=lambda v: v[:3])[3:] if choices else None

    def at_junction(self, p, radius):
        return any(abs(p-self.nodes[k]["p"]) < radius for k in self.keepouts.around(p, radius))

    def conflicts(self, rect, except_line=None):
        for seg in self.index.around(rect.p, rect.radius()):
            if except_line != seg.name and rect.overlaps(seg.rect, self.buffers[seg.kind]):
                return True
        return False

    def locations(self, name, spacing):
        d = spacing*.5
        for s in self.roads[name]:
            while d < s.chain+s.length:
                along = d-s.chain
                yield s, d, s.a+along*s.u, s.z0+along/s.length*(s.z1-s.z0)
                d += spacing
