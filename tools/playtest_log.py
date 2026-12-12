"""Read a game's log (unreal/SAM3D/Saved/Logs/SAM3D.log) as a play test does (docs/PLAYTEST_PLAN.md section 6).

What the game said about the campaign and the battery's moves, in order, and how the game ended:

    python tools/playtest_log.py [SAM3D.log] [--all]

Prints each campaign or mission started (the seat, the war), the waits and what woke them (with the game time each ran),
the saves, the battery's orders and their read-backs and «готов» reports, the driver's «Стою!» (counted per stretch of
game time, to see a stop-and-go column), the fuel lines, and the end: a clean exit, or the log cut off (the game killed
or crashed). --all also prints every SAM3D line of a scenario event.
"""

import re
import sys
from pathlib import Path

STAMP = re.compile(r"^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d):\d+\]\[\s*\d+\](\w+): (.*)$")
SIM = re.compile(r"^\s*(\d+\.\d) s\s+(.*)$")

KEYS = [
    ("order", re.compile(r"К маршу!|К бою!|к маршу, понял|к бою, понял|к маршу готов|к бою готов|battery_order|Ориентировать машину")),
    ("fuel", re.compile(r"\bfuel\b|заправщик|Топлива")),
    ("halt", re.compile(r"Стою!")),
]


def read(path):
    """The log's lines as (wall stamp, category, text)."""
    out = []
    for raw in Path(path).read_text(encoding="utf-8", errors="replace").splitlines():
        m = STAMP.match(raw)
        if m:
            out.append((m.group(1), m.group(2), m.group(3)))
    return out


def summary(lines, show_all=False):
    """The play test's view of one log, as text lines."""
    said = []
    halts = []  # game seconds of each «Стою!»
    last_sim = None
    for wall, cat, text in lines:
        if cat == "LogSAM3D":
            sim = SIM.match(text)
            if sim:
                last_sim = float(sim.group(1))
                body = sim.group(2)
                if KEYS[2][1].search(body):
                    halts.append(last_sim)
                    continue
                for key, rx in KEYS[:2]:
                    if rx.search(body):
                        said.append(f"{wall}  {last_sim:9.1f} s  {key:5}  {' '.join(body.split())[:170]}")
                        break
                else:
                    if show_all:
                        said.append(f"{wall}  {last_sim:9.1f} s         {' '.join(body.split())[:170]}")
                continue
            if text.startswith(("Campaign", "Mission", "Helper", "Scenario")):
                said.append(f"{wall}  {'':11}  {'':5}  {text[:170]}")
    end = lines[-1] if lines else None
    clean = any(cat == "LogExit" for _, cat, _ in lines[-40:])
    out = said
    if halts:
        # «Стою!» per 10 game minutes: more than a few in one stretch is a stop-and-go column.
        buckets = {}
        for t in halts:
            buckets[int(t // 600)] = buckets.get(int(t // 600), 0) + 1
        worst = max(buckets.items(), key=lambda kv: kv[1])
        out.append(f"«Стою!» said {len(halts)} times; at most {worst[1]} in the 10 game minutes from {worst[0] * 600} s")
    if end:
        out.append(f"the last line: {end[0]} {end[1]}: {end[2][:120]}")
    out.append("the game exited cleanly" if clean else "THE LOG IS CUT OFF: no exit (the game was killed or crashed)")
    return out


def main(argv):
    path = next((a for a in argv[1:] if not a.startswith("--")), "unreal/SAM3D/Saved/Logs/SAM3D.log")
    for line in summary(read(path), "--all" in argv):
        print(line)


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    main(sys.argv)
