"""Read-only player-build checks. Portable mode deliberately omits installed art."""
import argparse
from collections import Counter
from datetime import datetime
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
INTERNAL = re.compile(r"\.(?:json|cpp|hpp|md)\b|\b(?:docs|tools|simcore|data)[/\\]", re.I)
CLOCK = re.compile(r"^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d:\d{3})\]")


def load(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def menu(data):
    issues = []
    entries = 0
    tutorials = 0
    for group in load(data / "scenarios/missions.json")["groups"]:
        for item in group["missions"]:
            entries += 1
            path = data / item["file"]
            scenario = load(path)
            for field in (item.get("title"), scenario.get("name"), scenario.get("description")):
                if INTERNAL.search(field or ""):
                    issues.append(f"{path.name} exposes a development filename")
            if item.get("tutorial"):
                tutorials += 1
                lesson = load(data / item["tutorial"])
                steps = lesson["steps"]
                for step in steps:
                    fields = [step.get(k, "") for k in ("chapter", "title", "why", "hint")]
                    fields.extend(step.get("lines", []))
                    if any(INTERNAL.search(value) for value in fields):
                        issues.append(f"{item['tutorial']} step {step.get('id')} exposes a development path")
                ids = [step.get("id") for step in steps]
                if not steps or not all(ids) or len(ids) != len(set(ids)):
                    issues.append(f"{item['tutorial']} needs nonempty, unique step IDs")
    if not entries or not tutorials:
        issues.append("Empty mission or lesson catalogue")
    return {"missions": entries, "tutorials": tutorials, "issues": issues}


def kind(path):
    if not path.is_file():
        return "absent"
    with path.open("rb") as stream:
        tag = stream.read(40)
    if tag.startswith(b"version https://git-lfs.github.com/spec"):
        return "pointer"
    if tag.startswith(b"\xc1\x83\x2a\x9e"):
        return "package"
    return "unknown header"


def installation(root):
    """Strict parity with a fully provisioned reference machine, including optional assets."""
    content = root / "unreal/SAM3D/Content"
    rows = load(root / "data/scenery/assets.json")["assets"]
    counts = Counter()
    issues = []
    for item in rows:
        package = item["unreal_path"].split(".", 1)[0]
        if not package.startswith("/Game/") or ".." in package:
            raise ValueError("Unexpected package path for " + item["id"])
        status = kind(content / (package[6:] + ".uasset"))
        counts[status] += 1
        if status != "package":
            issues.append(f"{item['id']} ({status})")
    if not rows:
        issues.append("Empty asset register")
    return {"headers": dict(counts), "issues": issues}


def play_art(root):
    """Check the imported flight, character and terrain packages in this checkout."""
    content = root / "unreal/SAM3D/Content"
    registry = root / "tools/sketchfab/models.json"
    # A staged player only contains runtime files. Use this checkout's register there.
    models = load(registry if registry.is_file() else ROOT / "tools/sketchfab/models.json")["models"]
    packages = [f"ThirdParty/Sketchfab/{m['id']}/{m['mesh_name']}" for m in models if m.get("models")]
    issues = [] if packages else ["No aircraft entries"]
    packages.extend(["ThirdParty/Ground/MI_SimGround", "SAM3D/Vehicles/M_FlightPaint"])
    for seat in ("driver", "operator", "senior_operator", "commander", "deputy_commander"):
        packages.extend(f"SAM3D/Crew/SM_Crew_{part}_{seat}" for part in ("Head", "Torso"))
    for name in packages:
        status = kind(content / (name + ".uasset"))
        if status != "package":
            issues.append(f"{name} ({status})")
    return {"checked": len(packages), "issues": issues}


def timings(lines):
    """Elapsed from map-load log to first positive simulated event, never input latency."""
    samples = []
    pending = None
    overflows = 0
    materials = 0
    for line in lines:
        overflows += int("[VSM] Non-Nanite Marking Job Queue overflow" in line)
        materials += int("missing usage flag Nanite" in line)
        stamp = CLOCK.match(line)
        if not stamp:
            continue
        if "Browse Started Browse:" in line or "LogExit: Exiting" in line:
            pending = None
        level = re.search(r"LogLoad: Took [0-9.]+ seconds to LoadMap\(([^)?]+)", line)
        if level:
            pending = datetime.strptime(stamp[1], "%Y.%m.%d-%H.%M.%S:%f")
            samples.append({"level": level[1], "post_load_s": None})
        elif pending is not None:
            event = re.search(r"LogSAM3D:\s+([0-9.]+) s\s+event\b", line)
            if event and float(event[1]) > 0:
                now = datetime.strptime(stamp[1], "%Y.%m.%d-%H.%M.%S:%f")
                if now >= pending:
                    samples[-1]["post_load_s"] = round((now - pending).total_seconds(), 3)
                pending = None
    return {"loads": samples, "shadow_overflow_lines": overflows,
            "material_warning_lines": materials}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--portable", action="store_true", help="Content only, no art or engine")
    mode.add_argument("--installed", action="store_true", help="Require all registered package headers")
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--log", type=Path, help="Also summarize a local Unreal log")
    args = parser.parse_args()
    report = {"menu": menu(args.root / "data")}
    failed = bool(report["menu"]["issues"])
    if args.installed:
        report["art"] = installation(args.root)
        report["play_art"] = play_art(args.root)
        failed = failed or bool(report["art"]["issues"] or report["play_art"]["issues"])
    else:
        report["art"] = "not checked (portable mode)"
    if args.log:
        with args.log.open(encoding="utf-8-sig", errors="replace") as stream:
            report["diagnostics"] = timings(stream)
    print(json.dumps(report, indent=2))
    return int(failed)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, KeyError, ValueError) as exc:
        sys.exit(f"Could not inspect build: {exc}")
