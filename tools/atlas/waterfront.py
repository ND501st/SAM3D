"""Build the offline waterfront field guide from live plans and Unreal captures."""
import csv
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "out"
# A later reaches capture supersedes only the matched current cameras.
SHOTS = OUT / "reaches/shots"
if not (SHOTS / "river.png").exists():
    SHOTS = OUT / "waterfront/shots"
DISTRICTS = ["kesmark_range", "kesmark_dombas", "kesmark_rava_dam", "kesmark_south", "kesmark_range-wet"]


def read(path):
    return json.loads(path.read_text(encoding="utf8"))


def report():
    previous = OUT / "waterfront/previous.json"
    baseline = read(previous)["usage"] if previous.exists() else None
    counts = {}
    for name in DISTRICTS:
        plan = read(ROOT / "build/placement" / name / "plan.json")
        counts[name] = plan["usage"]
        if name == DISTRICTS[0]:
            assets, ports = plan["assets"], plan["quays"]
            squares = len(plan["squares"])
            buildings = sum(a["role"] in ("infill","dock") and a["asset"].startswith("B") for a in plan["instances"])
        else:
            local = {q["key"]: q["mode"] for q in plan["quays"]}
            for p in ports:
                if p["key"] in local and local[p["key"]] != p["mode"]:
                    raise ValueError(f'{name} has a different freight type for {p["key"]}')
        del plan
    rows = []
    for code, item in sorted(assets.items()):
        uses = [count[code] for count in counts.values()]
        before = baseline[code] if baseline is not None else None
        rows.append([code, item["title"], item["slot"], item["zones"], item["requires"],
                     before, *uses])
    with (OUT / "Pannonia-Asset-Audit.csv").open("w", encoding="utf-8-sig", newline="") as fp:
        out = csv.writer(fp)
        out.writerow(["Key", "Asset", "Use", "Zones", "Conditions", "Previous dry Kesmark", *DISTRICTS])
        out.writerows(rows)
    for label, col in (("previous",5),("dry",6),("all layouts",None)):
        print(label, [sum(r[0][0]==c and bool(r[col] if col else any(r[6:])) for r in rows) for c in "BPR"])
    print("Unplaced models", ", ".join(r[0]+" "+r[1] for r in rows if r[0][0]!="R" and not any(r[6:])))
    views = []
    def add(filename, heading, note, compare=None):
        src = SHOTS / (filename+".png")
        if not src.exists():
            raise FileNotFoundError(src)
        old = OUT / "urban/shots" / (str(compare)+".png")
        views.append([filename,heading,note,old.relative_to(OUT).as_posix() if compare and old.is_file() else ""])
    notes = {
        "cargo": ("General freight", "Twin portal cranes serve the warehouse and cold store. A marked lane runs between the buildings."),
        "timber": ("Timber landing", "A sawmill, strapped boards and a loaded lighter mark the timber trade."),
        "bulk": ("Aggregate wharf", "Open bins separate the stockpiles. The centre aisle stays clear for vehicles entering from the bank."),
    }
    for i, q in enumerate(ports):
        label, note = notes[q["mode"]]
        add(f'port_{i:02d}_{q["mode"]}', q["place"].title()+" / "+label, note)
        if i==0:
            add("quayside","Along the waterline","Mooring lines, rubbing timbers, ladders and cargo hatches seen from the river.")
            add("port_access","Road to the quay","A graded ramp connects the raised working apron to a gravel spur on the inland side.")
    add("square","Kesmark / Market day","Stalls face one another across a paved court. The street remains open beside the market.")
    add("cafe","Kesmark / Shopping street","A small confectioner’s café fills a measured gap along the street.")
    add("market","Kesmark / Old centre","Paving, shop fronts and adjoining plots define the street edge.","market")
    add("estate","Capital / Housing estate","Shared approaches and planted courts between apartment buildings.","estate")
    add("gardens","Vrbice / Back gardens","House axes set the boundaries of the garden plots behind the street.")
    add("vrbice","Vrbice / Village plan","Compare the sequence of houses and yards along the main road.","vrbice")
    add("station","Kesmark / Station","Freight and passenger areas meet the access road at the station.","station")
    add("sugar","Sugar works","Loading surfaces and service buildings break up the factory parcel.","sugar")
    add("works","Csepely / Factory yards","Separate loading areas follow the orientation of the workshops.","works")
    add("river","River corridor","Gaps in the bank planting keep the crossing and its approaches clear.","road_open")
    payload = dict(views=views, rows=rows, ports=len(ports), squares=squares, buildings=buildings)
    template = Path(__file__).with_suffix(".html").read_text(encoding="utf8")
    (OUT / "Pannonia-Waterfront.html").write_text(template.replace("__DATA__",json.dumps(payload).replace("<","\\u003c")),encoding="utf8")


if __name__ == "__main__":
    report()
