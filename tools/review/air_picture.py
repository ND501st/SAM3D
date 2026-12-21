"""Check the reporting chain in a Pannonian .samlog without consulting objective positions."""
import json
import statistics
import sys
from collections import Counter
from pathlib import Path


def audit(path):
    seen = {}
    fixes = set()
    sectors = {}
    counts = Counter()
    watches = Counter()
    delays = []
    first = None
    flights = set()
    for line in path.open(encoding="utf-8"):
        if not line.startswith('["k",'):
            continue
        a = json.loads(line)
        _, when, side, _, subject, _, _, _, source, observed, state = a[:11]
        if side != "own":
            continue
        key = (source, observed, subject)
        if state == "Radar plot":
            fixes.add((source, observed, subject.split("/member/")[0]))
        elif state == "Sighting":
            seen[key] = when
        elif state == "Board update" and a[7].startswith("Track "):
            assert when >= observed, a
            sectors[key] = when
        elif state == "Warning report" and a[18]:
            assert key in sectors and observed <= sectors[key] < when, a
            channel = a[16].split("\n")[0].split(" · ")[0]
            counts[channel] += 1
            if channel == "Ground sighting":
                assert key in seen and "search only" in a[16], a
                watches[a[16].split(" · ")[1].split(" at ")[0]] += 1
                delays.append((when-observed)//1000)
            elif "/p18/" in source:
                assert key in fixes, a
                counts["P-18"] += 1
                if first is None:
                    first = source, subject, observed, sectors[key], when
            if subject.startswith("raid/"):
                flights.add(subject)
    assert first and delays and flights, path
    print(path.name, "HQ updates", dict(counts), len(flights), "distinct flights")
    print("First P-18 (ms)", first, "Ground observers", dict(watches),
          "age in seconds (min, median, max)", min(delays), statistics.median(delays), max(delays))


if __name__ == "__main__":
    for arg in sys.argv[1:]:
        audit(Path(arg))
