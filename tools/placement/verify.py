"""Check all 372 selectors and audit generated placement plans. Standard library only."""
import argparse
import cmath
import json
import math
from collections import Counter, defaultdict
from pathlib import Path
from geometry import Index, Rect, Segment, Network, branch_shape, match_ports
from library import Library, ROOT
from planner import panels, Planner


def rectangle(item, size):
    return Rect(complex(*item["xy"]), cmath.rect(1, math.radians(item["yaw_deg"])), *size[:2])


def check_library(lib):
    for key, row in lib.items.items():
        prefix, slot = key[0], row["slot"]
        needs = frozenset(row["requires"].split())
        for zone in row["zones"].split():
            assert key in lib.eligible(prefix,zone,slot,needs), key
            for fact in needs:
                assert key not in lib.eligible(prefix,zone,slot,needs-{fact}), key
            if prefix == "R":
                assert lib.material(slot,row["requires"],zone) == key
                if slot == "node":
                    assert row["ports"] and all(edge in "NESW" and abs(offset)<1 for edge,offset in row["ports"])
            elif prefix == "B":
                # Every design must actually win a draw on a suitable test plot.
                # A rule can be eligible yet unreachable behind another variant.
                assert any(lib.fit(seed,zone,slot,needs,row["size"])[0] == key for seed in range(256)), key
                assert lib.fit(13,zone,slot,needs,[1,1,1]) is None
            else:
                assert any(lib.pick(seed,zone,slot,needs) == key for seed in range(256)), key
        assert key not in lib.eligible(prefix,"missing",slot,needs)
    assert lib.pick("a","village","sign",frozenset(["kesmark_entry"])) is None
    assert lib.pick("a","town","sign",frozenset(["kesmark_entry"])) == "P069"
    assert lib.material("node","cross","path") != lib.material("node","cross","road")
    assert "B028" not in lib.eligible("B","station","station",frozenset(["rail"]))
    assert "B005" not in lib.eligible("B","city","flats",frozenset(["storeys_7"]))
    original = lib.pick("abc","farm","stock")
    lib.pick("another","city","lamp")
    assert original == lib.pick("abc","farm","stock")
    print(f"All {len(lib.items)} assets won compatible test selections. Negative checks passed.")


def geometry_tests(lib):
    assert Rect(0j,1,5,2).overlaps(Rect(2j,1j,4,1))
    assert not Rect(0j,1,5,1).overlaps(Rect(1.1j,1,5,1))
    for _, positions in panels(11,3.8,2.7):
        assert len(positions)==3 and min(map(abs,positions))>=1.9+1.35
        assert max(map(abs,positions)) + 1.35 <= 11
    assert all(not p for _,p in panels(3,4,2))
    arms = [1,-1,1j]
    assert branch_shape(arms)=="tee"
    assert match_ports(lib.items["R030"],arms) is not None
    assert match_ports(lib.items["R030"],[1,-1,cmath.exp(.6j)]) is None
    assert match_ports(lib.items["R032"],arms) is None
    a = Segment("test","road",6.5,0j,10+0j,0,1,0)
    b = Segment("rail","rail",5,4-2j,4+2j,0,0,0)
    assert a.hit(b) == 4 and b.nearest(4+3j)==4+2j
    lines = [("west","road",6.5,[(-30,0,0),(0,0,0),(30,0,0)]),
             ("north","road",6.5,[(0,0,0),(0,40,0)])]
    net = Network(lines,lib.config["corridor_buffer_m"])
    assert net.conflicts(Rect(5j,1,2,2))
    assert not net.conflicts(Rect(20+8j,1,2,2))
    assert len(net.nodes)==1 and len(next(iter(net.nodes.values()))["arms"])==3
    class TestMap:
        seed, bridges, zones = 1, [], []
    data = TestMap()
    data.lines = lines
    plan = Planner(data,lib)
    plan.junctions()
    assert plan.nodes[0]["asset"]=="R030"
    data.lines = lines+[("rail","rail",5,[(25,-10,6),(25,10,6)])]
    plan = Planner(data,lib)
    plan.junctions()
    assert len(plan.nodes)==1, "Grade separation is not a level crossing"
    data.lines = [("road","road",6.5,[(-30,0,0),(30,0,0)]),
                  ("rail","rail",5,[(0,-10,0),(0,10,0)])]
    plan = Planner(data,lib)
    plan.junctions()
    assert plan.nodes[0]["asset"]=="R033"
    data.lines = [("clipped","road",6.5,[(-100,0,0),(-30,0,0)]),
                  ("clipped","road",6.5,[(30,0,0),(100,0,0)])]
    first = Planner(data,lib).net
    data.lines.reverse()
    assert len(first.roads)==2 and first.sources == Planner(data,lib).net.sources
    print("Geometry checks passed.")


def audit(plan, lib):
    assert plan["date"] == lib.config["date"] and plan["assets"] == lib.items
    hosts = {h["key"]:h for h in plan["hosts"]}
    assert len(hosts)==len(plan["hosts"])
    solid = Index(16)
    props = Index(16)
    segments = {}
    usage = Counter()
    panels_by_host = defaultdict(list)
    fitted = defaultdict(list)
    keys = set()
    for road in plan["roads"]:
        samples = road["samples"]
        assert samples[0][3]==0 and road["line"] not in segments
        segments[road["line"]] = samples
        usage.update([road["asset"],road["detail"]])
        for a,b in zip(samples,samples[1:]):
            assert abs(math.dist(a[:2],b[:2])-10*(b[3]-a[3])) < .001
        previous = 0
        for band in road["edges"]:
            assert previous <= band["start_m"] < band["end_m"] <= samples[-1][3]*10+.001
            previous = band["end_m"]
            usage[band["asset"]] += 1
    for n in plan["nodes"]:
        assert set(n["roads"])<=segments.keys()
        if n["asset"]:
            usage[n["asset"]] += 1
            assert n["arms"]==len(lib.items[n["asset"]]["ports"])
    quays={q["key"]:q for q in plan.get("quays",[])}
    assert len(quays)==len(plan.get("quays",[]))
    for q in quays.values():
        assert q["mode"] in ("timber","cargo","bulk") and abs(q["deck"]-q["stage"]-1.45)<.001
        assert all(q is r or math.dist(q["xy"],r["xy"])>=3399.99 for r in quays.values())
    underlays=Index(24)
    for a in plan["instances"]:
        k = a["key"]
        assert k not in keys and a["asset"] in lib.items
        keys.add(k)
        cfg = lib.items[a["asset"]]
        usage[a["asset"]] += 1
        assert all(math.isfinite(v) for v in a["xy"]+[a["height_m"],a["yaw_deg"]])
        if a["role"] == "skin":
            parent = k.split("/skin/")[0]
            assert a["asset"]==hosts[parent]["asset"]
            host = hosts[parent]
            assert a["asset"] in lib.eligible("B",host["zone"],host["slot"],frozenset(host["facts"]))
            fitted[parent].append(a)
            continue
        if "line" in a:
            assert a["line"] in segments
        if a["role"]=="decal":
            assert 0<=a["chain_m"]<=segments[a["line"]][-1][3]*10+.001
            continue
        rect = rectangle(a, a.get("span_m",cfg["size"]))
        if a["role"] in ("ground","border","port_drive"):
            assert a["asset"].startswith("R") and min(a["span_m"])>0
            if a["role"]=="ground":
                underlays.insert(rect,rect.p,rect.p,rect.radius())
            continue
        if a["role"] in ("infill","dock"):
            assert a["asset"] in lib.eligible(a["asset"][0],a["zone"],cfg["slot"],frozenset(a["facts"])), k
            if a["role"]=="dock":
                q=quays[a["quay"]]
                local=(rect.p-complex(*q["xy"]))*cmath.rect(1,-q["angle"])
                assert abs(local.real)-rect.w/2>=4.999 and abs(local.real)+rect.w/2<56
                assert local.imag-rect.d/2>=6.999 and local.imag+rect.d/2<38
                assert abs(a["height_m"]-q["deck"]-.015)<.001
        if a["asset"].startswith("P"):
            props.insert(rect,rect.p,rect.p,rect.radius())
        if a["role"]=="panel":
            panels_by_host[k.split("/panel/")[0]].append(rect)
        for other in solid.around(rect.p,rect.radius()):
            assert not rect.overlaps(other), f"Overlap at {k}"
        solid.insert(rect,rect.p,rect.p,rect.radius())
    for q in quays.values():
        assert any(i["asset"]=="B089" and i.get("quay")==q["key"] for i in plan["instances"])
        assert q["key"]+"/drive" in keys
    for item in plan["instances"]:
        if item["role"]=="infill":
            footprint=rectangle(item,lib.items[item["asset"]]["size"])
            assert any(footprint.overlaps(s) for s in underlays.around(footprint.p,1.)),item["key"]
    for k,h in hosts.items():
        assert bool(h["asset"])==bool(fitted[k])
        for a in fitted[k]:
            size = [v*s for v,s in zip(lib.items[h["asset"]]["size"],a["scale"])]
            size[0] *= len(fitted[k])
            assert math.dist(size,h["size"]) < .001
    assert len(plan["openings"])==len(panels_by_host)
    for gate in plan["openings"]:
        row = panels_by_host[gate["host"]]
        assert gate["host"] in hosts and len(row)==gate["panels"]
        opening = rectangle(gate,[gate["clear_m"],1.0])
        assert all(not p.overlaps(opening) for p in props.around(opening.p,opening.radius()))
    assert plan["usage"] == {k:usage[k] for k in lib.items}
    assert set(plan["unused"]) == set(lib.items)-set(usage)
    assert (ROOT/plan["legacy"]).is_file()
    print(f"{plan['map']}: {len(usage)} active, {len(keys)} unique instances, "
          f"{len(panels_by_host)} open entrances, {len(segments)} continuous strips")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("plans",nargs="*",type=Path)
    args = parser.parse_args()
    library = Library()
    check_library(library)
    geometry_tests(library)
    for path in args.plans or [ROOT/"build/placement/kesmark_range/plan.json"]:
        audit(json.loads(path.read_text(encoding="utf8")),library)
