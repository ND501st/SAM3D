"""Reference placement pass. Emits a proposed rendering plan, never alters MapData."""
import cmath
import math
from collections import Counter
from geometry import Index, Rect, Network, branch_shape, match_ports, xy
from library import draw

PAVED = {"road", "main_road"}
DRIVES = PAVED | {"track"}


def angle(u):
    return round(math.degrees(cmath.phase(u)), 5)


def panels(half, gap, span):
    """Grow independent runs from both jambs, leaving the gap and corner residuals free."""
    pitch = span + .015
    count = math.floor((half-gap*.5+.015)/pitch)
    for side in (-1, 1):
        yield side, [side*(.5*gap + .5*span + pitch*i) for i in range(count)]


class Planner:
    def __init__(self, layout, lib, wet=False):
        self.layout, self.lib, self.wet = layout, lib, wet
        self.cfg = lib.config
        self.seed = layout.seed
        self.net = Network(layout.lines, self.cfg["corridor_buffer_m"])
        self.reserved = Index(16)
        self.reject = Counter()
        self.items, self.hosts, self.roads, self.nodes, self.openings = [], [], [], [], []
        self.towns = [z for z in layout.zones if z.kind in {"village", "town", "city"}]
        self.works = [z for z in layout.zones if z not in self.towns]

    def chance(self, key, tag, p):
        return draw(self.seed, key, tag) < p

    def on_bridge(self, p, extra=0):
        return any(abs(p-q) < length+extra for _, q, length in self.layout.bridges)

    @staticmethod
    def zone_at(p, zones):
        choices = [(abs(z.p-p)/z.radius, z.name, z) for z in zones if abs(z.p-p) <= z.radius+.01]
        return min(choices)[2] if choices else None

    def emit(self, key, asset, role, p, z, u, **more):
        cell = self.cfg["tile_m"]
        self.items.append(dict(key=key, asset=asset, role=role, xy=xy(p), height_m=round(z, 4),
                               yaw_deg=angle(u), tile=[math.floor(p.real/cell), math.floor(p.imag/cell)], **more))

    def free(self, rect, clearance=.15, except_line=None):
        if self.net.conflicts(rect, except_line):
            return "strip"
        if self.net.at_junction(rect.p, self.cfg["junction_clear_m"]+rect.radius()) or self.on_bridge(rect.p, rect.radius()):
            return "junction_or_bridge"
        for existing in self.reserved.around(rect.p, rect.radius()+clearance):
            if rect.overlaps(existing, clearance):
                return "overlap"
        return None

    def reserve(self, rect):
        self.reserved.insert(rect, rect.p, rect.p, rect.radius())

    def prop(self, key, asset, p, u, role, last_z=None):
        if not asset:
            self.reject["no_candidate"] += 1
            return None
        w, d, _ = self.lib.items[asset]["size"]
        rect = Rect(p, u, w, d)
        reason = self.free(rect, .005 if role == "panel" else .25)
        if not reason:
            sample = self.layout.probe(rect)
            if isinstance(sample, str):
                reason = sample
            else:
                z, delta = sample
                if delta > self.cfg["max_ground_delta_m"]:
                    reason = "grade"
                elif last_z is not None and abs(z-last_z) > self.cfg["max_panel_step_m"]:
                    reason = "step"
        if reason:
            self.reject[reason] += 1
            return None
        self.reserve(rect)
        self.emit(key, asset, role, p, z, u)
        return z

    def building(self, b):
        place = self.zone_at(b.p, self.works if b.part in ("industrial", "station") else self.towns)
        zone = {"farm":"farm", "station":"station", "industrial":"industrial"}.get(b.part)
        if not zone:
            if not place:
                return
            zone = place.kind
        if b.part=="industrial":
            if not place or place.kind not in ("factory","power_station","station"):
                return
            if place.kind=="station":
                zone="station"
        profile = self.cfg["profiles"][zone]
        street = self.net.nearby(b.p, profile["frontage_m"], DRIVES)
        # Preserve the host's long axis. Choose the facing end after the model is selected.
        target = street[0]-b.p if street else -1j*b.u
        facts = {"autumn"}
        if place:
            facts.add(place.name)
        if self.net.nearby(b.p, 85, {"rail"}):
            facts.add("rail")
        if self.net.nearby(b.p, 60, {"water"}):
            facts.add("water")
        slot = b.part
        if b.use in (1,2,3):
            slot, use = {1: ("retail","shopping_street"), 2: ("civic","parish"), 3: ("civic","town_hall")}[b.use]
            facts.add(use)
        if slot == "farm":
            slot = "farm_home" if abs(b.length-14) < .01 else "barn"
        if slot == "industrial":
            slot = "freight" if zone=="station" else ("hall" if place.kind == "factory" else "utility")
        if slot == "flats":
            # The source adapter has already removed the half-metre foundation.
            # Match scenery::FlatsFloors instead of stretching window rows.
            facts.add(f"storeys_{min(24, max(1, math.floor(b.top/2.8 + .5)))}")
            if b.top >= 27:
                facts.add("high_rise")
        size = [b.length, b.width, b.top]
        fit = self.lib.fit((self.seed,b.key), zone, slot, frozenset(facts), size, bays=3 if slot=="hall" else 1)
        record = dict(key=b.key, zone=zone, place=place.name if place else zone, slot=slot, facts=sorted(facts),
                      xy=xy(b.p), yaw_deg=angle(b.u), size=[round(s,4) for s in size], asset=None)
        self.hosts.append(record)
        if fit:
            asset, count, scale = fit
            record["asset"] = asset
            front = b.u if self.lib.items[asset]["axis"] == "+X" else -1j*b.u
            orient = b.u if (front.conjugate()*target).real >= 0 else -b.u
            for k in range(count):
                centre = b.p + orient*b.length*((k+.5)/count-.5)
                self.emit(f"{b.key}/skin/{k}", asset, "skin", centre, b.height, orient,
                          scale=[round(s,6) for s in scale])
            if asset in ("B073","B074","B075"):
                facts.add("livestock")
            if asset in ("B070","B090","B099"):
                facts.update(["workshop", "machinery"])
            if asset == "B091":
                facts.add("metal")
        else:
            self.reject["keep_proxy"] += 1
        return b, zone, profile, street, frozenset(facts)

    def frontage(self, b, zone, profile, street, facts):
        # Frontage is a local right/forward frame, with outward pointing at the street.
        if street and abs(street[0]-b.p) > 1:
            q, line = street
            outward = (q-b.p)/abs(q-b.p)
            if abs((outward*line.u.conjugate()).real) > .12:
                return
            end = abs(q-b.p)-line.width/2
        elif zone in ("farm", "industrial"):
            outward = -1j*b.u
            end = b.width/2+10
        else:
            return
        u = outward*1j
        building = Rect(b.p, b.u, b.length, b.width)
        start = building.half(outward) + .25
        gap = max(profile["gate_m"], profile["access_m"]+.6)
        if end-start < 3 or end-start > 30:
            return
        path = Rect(b.p + outward*(end+start)/2, outward, end-start, gap)
        if self.free(path, except_line=street[1].name if street else None):
            return
        # Probe in short sections so a long path's bounding circle cannot swallow its house.
        samples = []
        count = math.ceil(path.w/1.5)
        across = math.ceil(gap/.85)
        for j in range(count):
            p = b.p + outward*(start + path.w*(j+.5)/count)
            for k in range(across):
                q = p + u*gap*((k+.5)/across-.5)
                sample = self.layout.probe(Rect(q, outward, path.w/count, gap/across))
                if isinstance(sample, str) or sample[1] > .25:
                    return
                if k == across//2:
                    samples.append(sample[0])
        self.reserve(path)
        if street:
            feature = profile["access"]
            asset = self.lib.material("strip", feature, "path" if feature in ("meadow","footway") else "road")
            self.emit(b.key+"/access", asset, "access", path.p, samples[len(samples)//2], outward,
                      span_m=[round(path.w,4),profile["access_m"]], line=street[1].name,
                      u_repeat=round(path.w/10,5))
        if b.part == "flats" or not self.chance(b.key, "fence", profile["fence"]):
            return
        kit = self.lib.pick((self.seed,b.key), zone, "panel", facts)
        if not kit:
            return
        anchor = b.p + outward*min(start+5, end-2.2)
        total = 0
        # Allow a jamb tolerance on each side of the reserved drive. Touching the
        # drive exactly would fail the positive clearance test on both sides.
        for side, distances in panels(profile["half_lot_m"], gap+.03, self.lib.items[kit]["size"][0]):
            last_z = None
            for j, offset in enumerate(distances):
                last_z = self.prop(f"{b.key}/panel/{side}/{j}", kit, anchor + u*offset, u, "panel", last_z)
                if last_z is None:
                    break
                total += 1
        if total:
            self.openings.append(dict(host=b.key, xy=xy(anchor), yaw_deg=angle(u), clear_m=gap, panels=total))

    def dress(self, b, zone, profile, street, facts):
        # Props share a programme with the parent building. Avoid manufacturing
        # a public frontage behind a block that has no mapped street nearby.
        outward = -1j*b.u
        if street and abs(street[0]-b.p) > 1:
            outward = (street[0]-b.p)/abs(street[0]-b.p)
        span = Rect(b.p,b.u,b.length,b.width)
        for j, (slot, odds) in enumerate(profile["props"]):
            tag = f"{b.key}/{slot}/{j}"
            if (slot == "visitor" and not street) or not self.chance(tag, "density", odds):
                continue
            asset = self.lib.pick((self.seed,tag), zone, slot, facts)
            if not asset:
                continue
            radius = math.hypot(*self.lib.items[asset]["size"][:2])*.5
            face = outward
            if slot in ("rear","stock","harvest","garden","livestock"):
                face = -outward
            if slot in ("yard","goods","service"):
                face *= 1j if self.chance(tag,"side",.5) else -1j
            if slot == "platform":
                rail = self.net.nearby(b.p, 85, {"rail"})
                if not rail or abs(rail[0]-b.p) < 1:
                    continue
                face = (rail[0]-b.p)/abs(rail[0]-b.p)
            u = face*1j
            depth = span.half(face) + radius + (.9 if slot == "visitor" else 2.4)
            along = max(span.half(u)*.73, radius+3.4)
            for offset in (1,-1):
                side = offset if self.chance(tag,"flip",.5) else -offset
                p = b.p + face*depth + u*along*side
                if self.prop(tag, asset, p, u, slot) is not None:
                    break

    def junctions(self):
        for key, node in sorted(self.net.nodes.items()):
            roads = list(node["roads"].values())
            arms = node["arms"]
            feature = branch_shape(arms)
            if node["rail"]:
                s = roads[0]
                z = s.z0 + abs(node["p"]-s.a)/s.length*(s.z1-s.z0)
                if abs(z-node["rail_z"]) > .6:
                    continue
                feature = "level_crossing"
            if self.on_bridge(node["p"], 12):
                continue
            record = dict(xy=xy(node["p"]), node_key=list(key), roads=sorted(node["roads"]), kind=feature or "complex",
                          arms=len(arms), treatment="trim", asset=None)
            self.nodes.append(record)
            if not feature or any(s.kind != "road" or abs(s.width-6.5) > .05 for s in roads):
                continue
            asset = self.lib.material("node",feature)
            yaw = match_ports(self.lib.items[asset], arms)
            if yaw is None:
                continue
            if node["rail"] and abs((node["rail_axis"]*arms[0].conjugate()).real) > .087:
                continue
            record.update(asset=asset, yaw_deg=round(yaw,5), treatment="stamp")

    def approach_sign(self, tag, p, approach, width, zone, fact):
        # Viewed from an incoming lane, the sign is on the driver's right.
        asset = self.lib.pick(tag,zone,"sign",frozenset([fact]))
        if asset:
            right = approach*1j
            offset = width/2 + self.lib.items[asset]["size"][0]/2 + 1.45
            self.prop(tag,asset,p+right*offset,right,"sign")

    def signs(self):
        for n in self.nodes:
            if n["kind"] != "level_crossing" or len(n["roads"]) != 1 or n["arms"] != 2:
                continue
            name = n["roads"][0]
            if self.net.roads[name][0].kind not in PAVED:
                continue
            p = complex(*n["xy"])
            node = self.net.nodes[tuple(n["node_key"])]
            for arm in node["arms"]:
                found = self.net.nearby(p+arm*22, 1, PAVED)
                if found and found[1].name == name:
                    self.approach_sign(f"{name}/{xy(p)}/{angle(arm)}/rail",found[0],arm,
                                       found[1].width,"road","level_crossing")
        for city in self.towns:
            if city.name != "kesmark":
                continue
            for name, parts in self.net.roads.items():
                if parts[0].kind not in PAVED:
                    continue
                for s in parts:
                    if (abs(s.a-city.p) < city.radius) == (abs(s.b-city.p) < city.radius):
                        continue
                    # Only the inbound side carries the baked KESMARK lettering.
                    v = (city.p-s.a)*s.u.conjugate()
                    approach = s.u if abs(s.b-city.p) >= city.radius else -s.u
                    hit = s.a + s.u*v.real + approach*math.sqrt(max(0,city.radius**2-v.imag**2))
                    self.approach_sign(f"{name}/entry/{xy(hit)}",hit,approach,s.width,"town","kesmark_entry")

    def edge_bands(self, parts):
        # Decorate the existing verge. Split at crossings and settlement edges.
        bands = []
        for s in parts:
            p = s.rect.p
            if self.on_bridge(p, s.length/2+5) or self.net.at_junction(p, s.length/2+14):
                continue
            zone = self.zone_at(p, self.towns)
            if zone and zone.kind == "village":
                continue
            asset = self.lib.material("decal","kerb") if zone else self.lib.material("strip","swale")
            start, end = round(s.chain,4), round(s.chain+s.length,4)
            if bands and bands[-1]["asset"] == asset and bands[-1]["end_m"] == start:
                bands[-1]["end_m"] = end
            else:
                bands.append(dict(asset=asset,start_m=start,end_m=end))
        return bands

    def routes(self):
        wear = self.cfg["road_wear"]
        for name, parts in sorted(self.net.roads.items()):
            first = parts[0]
            kind = first.kind
            # A wet day changes only depressed tracks. Keep drier high ground
            # and the exact same source geometry and roadside transforms.
            hollow = self.wet and kind == "track" and any(
                a.z1 < a.z0 and b.z1 > b.z0 for a,b in zip(parts,parts[1:]))
            feature = "wet_track" if hollow else kind
            ribbon, detail = self.cfg["road_roles"][feature]
            source = self.net.sources[name]
            if source.startswith("street_"):
                town=self.zone_at(first.a,self.towns)
                if town:
                    # Keep adjoining clips of one street on the same surface.
                    district=draw(town.name,"paving")
                    finish=draw(town.name,source,"repair")
                    if town.kind=="village":
                        ribbon,detail=("lane","gravel" if district<.54 else "earth")
                    elif abs(town.p-first.a)<(380 if town.kind=="city" else 170):
                        ribbon,detail=("square","cobbles" if district<.32 else "setts")
                    elif finish<.19:
                        ribbon,detail=("slabs","concrete")
                    elif finish<.5:
                        detail="chipseal"
            elif source.startswith("yard_"):
                if source.endswith("_spur") and "csepely" not in source:
                    ribbon,detail=("screenings","gravel")
                elif source.endswith("_gate"):
                    ribbon,detail=("road","chipseal")
                else:
                    ribbon,detail=("slabs","concrete")
            # Retain the sampled Z profile, even on an elevated bridge. U never resets at vertices.
            coords = [xy(seg.a)+[round(seg.z0,4),round(seg.chain/10,5)] for seg in parts]
            end = parts[-1]
            coords.append(xy(end.b)+[round(end.z1,4),round((end.chain+end.length)/10,5)])
            self.roads.append(dict(line=name, source=self.net.sources[name], asset=self.lib.material("strip",ribbon),
                                   detail=self.lib.material("surface",detail), width_m=first.width,
                                   samples=coords, edges=self.edge_bands(parts) if kind in PAVED else []))
            for seg, dist, p, z in self.net.locations(name,wear["spacing_m"]):
                if self.on_bridge(p,12) or self.net.at_junction(p,self.cfg["junction_clear_m"]):
                    continue
                tag = f"{name}/wear/{dist:g}"
                if not self.chance(tag,"amount",wear["chance"]):
                    continue
                options = wear["paved" if kind in PAVED else "track"]
                mark = options[int(draw(self.seed,tag,"type")*len(options))]
                asset = self.lib.material("decal",mark)
                width = self.lib.items[asset]["size"][1]
                offset = min(seg.width*.2,(seg.width-width)/2-.12)
                if offset < 0:
                    continue
                side = 1 if self.chance(tag,"side",.5) else -1
                self.emit(tag,asset,"decal",p+seg.u*1j*offset*side,z,seg.u,line=name,chain_m=dist)
            if kind not in PAVED:
                continue
            for spacing in sorted({v[k] for v in self.cfg["profiles"].values()
                                   for k in ("lamp_m","pole_m") if v[k]}):
                for seg, dist, p, _ in self.net.locations(name,spacing):
                    town = self.zone_at(p, self.towns)
                    if not town:
                        continue
                    profile = self.cfg["profiles"][town.kind]
                    for role in ("lamp","pole"):
                        if profile[role+"_m"] != spacing:
                            continue
                        side = 1 if role=="pole" or int(dist/spacing)%2 else -1
                        tag = f"{name}/{role}/{dist:g}"
                        kit = self.lib.pick((self.seed,town.name,name),town.kind,role)
                        if role=="pole" and town.kind=="village" and self.chance(tag,"supply",.06):
                            kit="P054"
                        if kit:
                            d = seg.width/2 + 1.4 + self.lib.items[kit]["size"][1]/2
                            self.prop(tag,kit,p+seg.u*1j*side*d,seg.u*side,role)

    def build(self):
        from neighbourhoods import Neighbourhoods
        for a,b,w in self.layout.drives:
            if abs(b-a)>0:
                self.reserve(Rect((a+b)/2,(b-a)/abs(b-a),abs(b-a),w+1.))
        self.junctions()
        sites = [s for b in self.layout.hosts if (s := self.building(b))]
        self.signs()
        for site in sites:
            self.frontage(*site)
        districts=Neighbourhoods(self)
        districts.run(sites)
        self.routes()
        for site in sites:
            self.dress(*site)
        keys = [item["key"] for item in self.items]
        if len(set(keys)) != len(keys):
            raise ValueError("Duplicate placement ID")
        used = Counter(item["asset"] for item in self.items)
        for road in self.roads:
            used.update((road["asset"],road["detail"]))
            used.update(band["asset"] for band in road["edges"])
        used.update(n["asset"] for n in self.nodes if n["asset"])
        reasons = {}
        supplied = set()
        for h in self.hosts:
            supplied.update(self.lib.eligible("B",h["zone"],h["slot"],frozenset(h["facts"])))
        for k, row in self.lib.items.items():
            if used[k]:
                continue
            if k.startswith("B"):
                reasons[k] = ("No winning fit within the size limits" if k in supplied
                              else "No host with this use and evidence")
            elif k.startswith("R"):
                reasons[k] = "No compatible surface, marking or junction in this plan"
            else:
                reasons[k] = "No accepted position for this rule"
        return dict(version=self.cfg["version"], date=self.cfg["date"], map=self.layout.district,
                    seed=self.seed, wet=self.wet, tile_m=self.cfg["tile_m"], units="map metres, ASL, CCW from east",
                    unused=reasons, legacy="art/pannonia-roads/compatibility/T_MapRibbon.png",
                    quays=districts.quays,squares=districts.squares,
                    assets=self.lib.items, usage={k:used[k] for k in self.lib.items}, rejects=dict(self.reject),
                    hosts=self.hosts, roads=self.roads, nodes=self.nodes, openings=self.openings, instances=self.items)
