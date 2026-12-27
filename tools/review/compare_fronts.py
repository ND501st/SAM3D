"""Pair front_study CSV output with one recorded day for Campaign Review."""
import argparse
import csv
import gzip
import json
import shutil
import tempfile
from pathlib import Path


def read_run(path, event):
    stations = {}
    effects = []
    plans = []
    with path.open(encoding="utf8", newline="") as source:
        for row in csv.reader(source):
            if row[0] == "front":
                sample = list(map(float, row[2:]))
                if len(sample) % 3 or not sample or int(row[1]) in stations:
                    raise ValueError("Invalid station sample")
                stations[int(row[1])] = sample
            elif row[0] == event:
                effects.append((float(row[1]), *row[2:6]))
            elif row[0] == "plan":
                plans.append(row[1:])
            else:
                raise ValueError(f"Unexpected record in {path} at {row[:2]}")
    return stations, sorted(effects), plans


def compare(actual, control):
    a, hits, plans = read_run(actual, "hit")
    b, withheld, reference = read_run(control, "withheld")
    if not a or not b:
        raise ValueError("Missing campaign stations")
    # A complete pair with no designated damage is also a useful check.
    # Its front and orders must match for the entire interval.
    if bool(hits) != bool(withheld) or (hits and hits[0] != withheld[0]):
        raise ValueError("The first damaging hit must match in both runs")
    first = hits[0][0] if hits else float("inf")
    if [p for p in plans if float(p[0]) < first] != [p for p in reference if float(p[0]) < first]:
        raise ValueError("Different plans before the first hit")
    if a.keys()!=b.keys():
        raise ValueError("Campaign intervals differ")
    rows = {}
    for hour in range(max(a) + 1):
        live, baseline = a[hour], b[hour]
        if len(live) != len(baseline) or (hour < first and live != baseline):
            raise ValueError(f"Unmatched front at hour {hour}")
        delta = [round(x-y, 3) for x, y in zip(live[::3], baseline[::3])]
        widest = max(range(len(delta)), key=lambda i: abs(delta[i]))
        points = [round(v) for j, v in enumerate(baseline) if j % 3]
        n = sum(t <= hour for t, *_ in hits)
        rows[hour] = ["comparison", hour*3600000, points, delta[widest], widest, n]
    return rows, a, hits


def attach(rows, actual, hits, chapter, dest):
    # Validate the entire recording before publishing a usable chapter.
    with tempfile.TemporaryDirectory(dir=dest.parent) as folder:
        checked = Path(folder) / "checked.gz"
        summary = write_chapter(rows, actual, hits, chapter, checked)
        with checked.open("rb") as source, dest.open("xb") as output:
            shutil.copyfileobj(source, output)
        print(summary)


def write_chapter(rows, actual, hits, chapter, dest):
    start = None
    frame = None
    last = None
    observed = []
    opener = gzip.open if chapter.suffix == ".gz" else open
    samples = []
    end = None
    with opener(chapter, "rb") as source, gzip.open(dest, "xb") as output:
        for line in source:
            if line.startswith(b'["m",'):
                start = json.loads(line)[6] / 3600000
            if line.startswith(b'["e",') and b"Interdiction hit" in line:
                e = json.loads(line)
                if e[4].startswith("Interdiction hit"):
                    observed.append((e[1], e[3]))
            if line.startswith(b'["f",'):
                frame = json.loads(line)[2]
            if line.startswith(b'["t",') and frame:
                time = json.loads(line)[1]
                h = round(time/3600000)
                if abs(time-3600000*h) > 2 or h not in rows:
                    raise ValueError(f"Missing paired hourly frame at {time}")
                point = [v for j, v in enumerate(actual[h]) if j % 3]
                if len(frame) != len(point) or any(abs(x-y) > 0.51 for x, y in zip(frame, point)):
                    raise ValueError(f"Recording differs from live stations at {h}")
                output.write((json.dumps(rows[h], separators=(",", ":"))+"\n").encode())
                samples.append(h)
                last = h
            if line.startswith(b'["end",'):
                end = json.loads(line)[1]
            output.write(line)
    if last is None or end != last*3600000:
        raise ValueError("Incomplete recording")
    if start is None or last <= start:
        raise ValueError("No paired recording interval")
    if samples != list(range(round(start), last+1)):
        raise ValueError("Missing or duplicate recording hours")
    expected = [(round(t*3600000), site) for t, _, _, site, _ in hits if start < t <= last]
    if len(expected) != len(observed) or any(
            abs(x-y) > 3 or a != b for (x, a), (y, b) in zip(sorted(expected), sorted(observed))):
        raise ValueError("Recorded strike events differ from measured damage")
    peak = max((rows[h] for h in range(round(start), last+1)), key=lambda r: abs(r[3]))
    return (f"{chapter.name}  {len(observed)} hits  peak {peak[3]:+.1f} m at H+{peak[1]//3600000}  "
          f"station {peak[4]+1}  final {rows[last][3]:+.1f} m")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("campaign", "control", "recording", "output"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    attach(*compare(args.campaign, args.control), args.recording, args.output)
