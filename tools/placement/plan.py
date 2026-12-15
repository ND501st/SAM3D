"""Build the Pannonia placement plan from the generated district and the three art catalogues."""
import argparse
import json
from collections import Counter
from pathlib import Path
from library import Library, ROOT
from layout import Layout
from planner import Planner


def generate(district, wet=False, adapter_path=None):
    library = Library()
    with Layout(district, adapter_path) as layout:
        return Planner(layout, library, wet).build()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--district", default="kesmark_range", choices=sorted(
        p.stem for p in (ROOT/"data/maps").glob("kesmark*.json")))
    parser.add_argument("--wet", action="store_true", help="use the wet two-rut track variant")
    parser.add_argument("--adapter", type=Path, help="precompiled layout adapter")
    parser.add_argument("--out", type=Path, help="output directory")
    args = parser.parse_args()
    plan = generate(args.district, args.wet, args.adapter)
    target = args.out or ROOT/"build/placement"/(args.district+("-wet" if args.wet else ""))
    target.mkdir(parents=True, exist_ok=True)
    from native import export
    export(plan, target)
    content = json.dumps(plan, ensure_ascii=False, allow_nan=False, separators=(",", ":"))
    (target/"plan.json").write_text(content+"\n", encoding="utf8")
    template = Path(__file__).with_name("review.html").read_text(encoding="utf8")
    review = template.replace("__PLAN__", content.replace("<", "\\u003c"))
    (target/"review.html").write_text(review, encoding="utf8")
    print("Hosts",len(plan["hosts"]),"roads",len(plan["roads"]),"nodes",len(plan["nodes"]),
          "openings",len(plan["openings"]),"distinct assets used",sum(bool(n) for n in plan["usage"].values()))
    print("Instances",dict(Counter(a["role"] for a in plan["instances"])))
    print("Skipped candidates",plan["rejects"])
    print(target)


if __name__ == "__main__":
    main()
