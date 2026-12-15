"""Pair the live reaches capture with the earlier waterfront run. No server needed."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "out"
HERE = OUT / "reaches/shots"
THEN = OUT / "waterfront/shots"


def build():
    plan = json.loads((ROOT/"build/placement/kesmark_range/plan.json").read_text(encoding="utf8"))
    groups = []
    images = []
    def group(label):
        groups.append([label,len(images)])

    def shot(key,label,caption):
        now = HERE/(key+".png")
        old = THEN/now.name
        if not now.is_file():
            raise FileNotFoundError(now)
        def rel(entry):
            return entry.relative_to(OUT).as_posix()
        def costs(image):
            file = image.with_suffix(".cost.json")
            if not image.is_file() or not file.is_file():
                return None
            frame = json.loads(file.read_text(encoding="utf8"))
            if frame["view"] != key or frame["samples"] < 1:
                raise ValueError(file)
            return frame
        images.append([key,label,caption,rel(now),rel(old) if old.is_file() else "",costs(now),costs(old)])

    group("River")
    shot("river","The bridge reach","The water follows the same surveyed levels. Compare the reflections, the shallows and the width of each bank.")
    shot("low_water","At channel level","Current moves in the direction of each reach. The shallows slow the ripples near shore.")
    shot("mudflat","The waterline","Gravel, silt and damp grass vary along the bank. These new cameras have no earlier capture.")
    shot("quayside","A view from the channel","A near-water view of the lighter, mooring lines and crane reflections.")
    group("Ports")
    for i,q in enumerate(plan["quays"]):
        caption={"cargo":"Two cranes, the cold store and the river warehouse share a clear central access lane.",
                 "bulk":"Gravel and other aggregates are separated in the open storage bays.",
                 "timber":"The sawmill shares the river landing with a warehouse and stacked timber."}[q["mode"]]
        shot(f'port_{i:02d}_{q["mode"]}',q["place"].title()+" · "+q["mode"],caption)
    shot("port_access","The capital landing","The central ramp leads inland from the raised deck. The bank stays fixed at both sides of the landing.")
    group("Streets")
    shot("market","Kesmark · streets","Older setts meet chip seal and repaired slabs. Stock of paving changes by neighbourhood.")
    shot("square","Kesmark · open market","Inspect the paving between stalls and the line of trees along the perimeter.")
    shot("cafe","Kesmark · café terrace","A close view of individual slab wear, joints and the weathered ground beyond the paving.")
    shot("estate","Capital · estate","Concrete, flags and asphalt vary between housing blocks. Patches of turf soften the edges of worn lots.")
    shot("gardens","Vrbice · back plots","View across the house lines, fences and soil beds behind the village road.")
    shot("vrbice","Vrbice · village plan","Village road surfaces vary by settlement. Compare the yards next to the main road.")
    group("Works")
    shot("works","Csepely · engineering","The new fitting shops use the original engineering hall model. The assembly range faces a loading court.")
    shot("sugar","Kesmark · sugar works","Separate receiving and processing buildings surround the haul road.")
    shot("loom","Zelezna · textile works","The production ranges run parallel with a service spur leading across the yard.")
    shot("casting","Novy Most · foundry","The taller works buildings leave space for a stock court and loading access.")
    shot("station","Kesmark · station","The freight side uses separate loading surfaces and retained service access.")
    now_keys = {f.stem for f in HERE.glob("*.png")}
    assert len(images)==len(now_keys) and now_keys=={item[0] for item in images}
    payload = {"groups":groups,"images":images}
    doc = Path(__file__).with_suffix(".html").read_text(encoding="utf8")
    (OUT/"Pannonia-Reaches.html").write_text(doc.replace("__DATA__",json.dumps(payload).replace("<","\\u003c")), encoding="utf8")
    print(len(images),"images,",sum(bool(i[4]) for i in images),"before/after pairs")


if __name__=="__main__":
    build()
