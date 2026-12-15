"""Join placement rules to the shipped catalogues. No hand-entered bounding boxes."""
import csv
import json
import math
import struct
from collections import defaultdict
from functools import lru_cache
from hashlib import blake2b
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
RECIPES = ROOT / "data/scenery/recipes/pannonia"
SOURCES = {"B": ("pannonia", 100), "P": ("pannonia-props", 200), "R": ("pannonia-roads", 72)}


def draw(*tokens):
    """A keyed draw. Adding or removing a sibling never advances a random stream."""
    key = json.dumps(tokens, ensure_ascii=True, separators=(",", ":")).encode()
    return int.from_bytes(blake2b(key, digest_size=8).digest(), "big") / (1 << 64)


def model_bounds(path, size):
    # Local X right, Y back, Z up. The GLBs use X right, Y up, Z forward.
    with path.open("rb") as fh:
        if fh.read(4) != b"glTF":
            raise ValueError(f"{path.name}: missing GLB payload. Fetch its Git LFS object.")
        fh.seek(12)
        length, kind = struct.unpack("<I4s", fh.read(8))
        if kind != b"JSON":
            raise ValueError(path)
        doc = json.loads(fh.read(length))
    if any(set(node) & {"matrix", "rotation", "translation", "scale"} for node in doc["nodes"]):
        raise ValueError(f"{path.name}: bake transforms before using accessor bounds")
    positions = [doc["accessors"][p["attributes"]["POSITION"]]
                 for mesh in doc["meshes"] for p in mesh["primitives"]]
    lo = [min(a["min"][i] for a in positions) for i in (0, 2, 1)]
    hi = [max(a["max"][i] for a in positions) for i in (0, 2, 1)]
    if abs(lo[2]) > .001 or any(abs(u - v - d) > .001 for u, v, d in zip(hi, lo, size)):
        raise ValueError(f"{path.name}: grade or dimensions disagree with catalogue")
    return [round((hi[0]+lo[0]) / 2, 6), round(-(hi[1]+lo[1]) / 2, 6)]


class Library:
    def __init__(self, directory=RECIPES):
        self.config = json.loads((directory / "profiles.json").read_text(encoding="utf8"))
        self.items = {}
        self.pools = defaultdict(list)
        with (directory / "assets.csv").open(encoding="utf8") as f:
            rows = list(csv.DictReader(f))
        rules = {r["key"]: r for r in rows}
        if len(rules) != len(rows):
            raise ValueError("Duplicate asset key")
        zones = set(self.config["profiles"]) | {"road", "path"}
        for prefix, (name, count) in SOURCES.items():
            base = ROOT / "art" / name
            manifest = json.loads((base / "catalogue.json").read_text(encoding="utf8"))
            assets = manifest["materials" if prefix == "R" else "models"]
            if sorted(m["number"] for m in assets) != list(range(1, count+1)):
                raise ValueError(f"Incomplete or renumbered catalogue: {name}")
            for m in assets:
                key = f"{prefix}{m['number']:03d}"
                r = rules.pop(key, None)
                if not r or (r["id"], r["title"]) != (m["id"], m["title"]):
                    raise ValueError(f"Missing or stale rule for {key}")
                if not r["zones"] or not set(r["zones"].split()) <= zones or not r["slot"]:
                    raise ValueError(f"Invalid habitat: {key}")
                a = self.items[key] = dict(r)
                a["source"] = str(base.relative_to(ROOT).as_posix())
                if prefix == "R":
                    if m["period"] != self.config["date"] or not r["requires"]:
                        raise ValueError(f"Missing period or material selector: {key}")
                    for path in m["maps"].values():
                        with (base / path).open("rb") as fh:
                            if fh.read(8) != b"\x89PNG\r\n\x1a\n":
                                raise ValueError(f"Missing PNG payload: {path}")
                    a.update(maps=m["maps"], size=m["metres"], repeat=m["repeat"], ports=m["ports"])
                else:
                    if r["axis"] not in ("+X", "-Y"):
                        raise ValueError(f"Unrecognized front axis: {key}")
                    a.update(size=m["size_m"], model=m["model"], triangles=m["triangles"],
                             centre_xy=model_bounds(base / m["model"], m["size_m"]))
                for z in r["zones"].split():
                    self.pools[prefix, z, r["slot"]].append(key)
        if rules:
            raise ValueError(f"Orphan rules {list(rules)}")

    @lru_cache(maxsize=4096)
    def eligible(self, prefix, zone, slot, facts=frozenset()):
        return tuple(k for k in self.pools.get((prefix, zone, slot), ())
                     if set(self.items[k]["requires"].split()) <= facts)

    def material(self, slot, feature, zone="road"):
        keys = self.eligible("R", zone, slot, frozenset([feature]))
        if len(keys) != 1:
            raise ValueError(f"Expected one material for {zone} {slot} {feature}: {keys}")
        return keys[0]

    def fit(self, seed, zone, slot, facts, size, *, bays=1):
        """Fit the exact host extents. A repeated hall can fill a large factory box."""
        limits = self.config["fit"]
        scored = []
        for k in self.eligible("B", zone, slot, facts):
            dims = self.items[k]["size"]
            for count in range(1, bays+1):
                scale = [size[0]/count/dims[0], size[1]/dims[1], size[2]/dims[2]]
                if any(not low <= s <= high for low, s, high in
                       zip(limits["min_scale"], scale, limits["max_scale"])):
                    continue
                if max(scale)/min(scale) > limits["max_distortion"]:
                    continue
                # Vary comparable legal fits while keeping the catalogue's hard limits.
                variety = .21 if slot in ("house","retail","flats") else .055
                cost = sum(math.log(s)**2 for s in scale) + variety * draw(seed, k, count)
                scored.append((cost, k, count, scale))
        return min(scored)[1:] if scored else None

    def pick(self, seed, zone, slot, facts=frozenset()):
        return max(self.eligible("P", zone, slot, facts), key=lambda k: draw(seed, k), default=None)
