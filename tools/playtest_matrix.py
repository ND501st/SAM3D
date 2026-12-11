"""Run simcore's headless `playtest` over seats and wars, a few at a time, and tabulate its checks (docs/PLAYTEST_PLAN.md).

    python tools/playtest_matrix.py [--runs FILE] [--jobs 4] [--hours 12] [--out out/playtest] [--exe PATH]

Without --runs it plays every seat of both vehicles in every war from a new campaign (40 runs). A runs file names one run a
line: `<name> <new:adversary | campaign.json> <seat> [hours] [playtest flags...]` ('#' starts a comment). Each run's whole
report goes to <out>/<name>.txt; the table prints each check as PASS or FAIL per run, the reasons of the failures under it.
Exit code 0 when every run passed.
"""

import argparse
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WARS = ["rebels", "neutral", "warsaw_pact", "nato"]
SEATS = ["osa:commander", "osa:deputy_commander", "osa:senior_operator", "osa:operator", "osa:driver",
         "battery_commander", "squad_leader", "operator", "radio_operator", "driver"]
CHECK = re.compile(r"^\s*\[(PASS|FAIL)\] (\w+) (.*)$")


def default_runs(hours):
    return [(f"{w}_{s.replace(':', '_')}", [f"new:{w}", s, str(hours)]) for w in WARS for s in SEATS]


def read_runs(path, hours):
    runs = []
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        parts = line.split()
        if len(parts) < 3:
            raise SystemExit(f"{path}: a run needs a name, a campaign and a seat: {line}")
        args = parts[1:]
        if len(args) < 3 or args[2].startswith("--"):
            args.insert(2, str(hours))
        runs.append((parts[0], args))
    return runs


def parse_report(text):
    """The checks of one playtest report: {id: (passed, [reasons])}, in their order."""
    checks = {}
    current = None
    for line in text.splitlines():
        m = CHECK.match(line)
        if m:
            current = m.group(2)
            checks[current] = (m.group(1) == "PASS", [])
        elif current is not None and line.startswith("         ") and line.strip():
            checks[current][1].append(line.strip())
        elif not line.startswith(" "):
            current = None
    return checks


def table(results):
    """The matrix as text: a row a run, a column a check, then each failure's reasons."""
    ids = []
    for _, _, checks in results:
        for c in checks:
            if c not in ids:
                ids.append(c)
    width = max([len("run")] + [len(name) for name, _, _ in results])
    lines = ["run".ljust(width) + "  " + "  ".join(c.ljust(4) for c in ids) + "  exit"]
    for name, code, checks in results:
        cells = []
        for c in ids:
            cells.append(("ok" if checks[c][0] else "FAIL").ljust(4) if c in checks else "-".ljust(4))
        lines.append(name.ljust(width) + "  " + "  ".join(cells) + f"  {code}")
    for name, code, checks in results:
        for c, (passed, why) in checks.items():
            if not passed:
                lines.append(f"{name} {c}: " + ("; ".join(why) if why else "failed"))
        if not checks:
            lines.append(f"{name}: no checks (exit {code}: the campaign did not start?)")
    return "\n".join(lines)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--runs", help="a runs file (default: every seat in every war)")
    ap.add_argument("--jobs", type=int, default=4)
    ap.add_argument("--hours", type=float, default=12.0)
    ap.add_argument("--out", default=str(ROOT / "out" / "playtest"))
    ap.add_argument("--exe", default=str(ROOT / "simcore" / "build" / "Release" / "playtest.exe"))
    a = ap.parse_args()
    exe = Path(a.exe)
    if not exe.exists() and exe.with_suffix("").exists():
        exe = exe.with_suffix("")  # Mac and Linux builds
    if not exe.exists():
        raise SystemExit(f"no playtest at {a.exe}: build simcore first")
    hours = f"{a.hours:g}"
    runs = read_runs(a.runs, hours) if a.runs else default_runs(hours)
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)

    def play(run):
        name, args = run
        started = time.time()
        report = out / f"{name}.txt"
        with report.open("w", encoding="utf-8") as f:
            code = subprocess.call([str(exe), str(ROOT / "data")] + args, stdout=f, stderr=subprocess.STDOUT, cwd=ROOT)
        checks = parse_report(report.read_text(encoding="utf-8", errors="replace"))
        failed = sum(1 for p, _ in checks.values() if not p)
        print(f"{name}: exit {code}, {failed} failed, {time.time() - started:.0f} s", flush=True)
        return name, code, checks

    with ThreadPoolExecutor(max_workers=max(1, a.jobs)) as pool:
        results = list(pool.map(play, runs))
    text = table(results)
    (out / "matrix.txt").write_text(text + "\n", encoding="utf-8")
    print()
    print(text)
    return 0 if all(code == 0 for _, code, _ in results) else 1


if __name__ == "__main__":
    sys.exit(main())
