"""Check Pannonian CAP orbit samples against the fixed national boundary."""
import argparse
import collections
import json
import math
from pathlib import Path


def boundary(points):
    # Bin polygon edges by northing in km. Aircraft telemetry uses metres.
    edges = collections.defaultdict(list)
    for a, b in zip(points, points[1:] + points[:1]):
        if a[1] == b[1]:
            continue
        low, high = sorted((math.floor(a[1]), math.floor(b[1])))
        for band in range(low, high + 1):
            edges[band].append((*a, *b))

    def inside(east, north):
        x, y = east / 1000, north / 1000
        return sum((v > y) != (b > y) and x < a + (u - a) * (y - b) / (v - b)
                   for a, b, u, v in edges[math.floor(y)]) % 2 == 1
    return inside


def audit(path, inside):
    tasks, orders = {}, {}
    total = outside = 0
    first = None
    with path.open('rb') as stream:
        for line in stream:
            if line[:4] not in (b'["s"', b'["j"', b'["a"') or b'"tail/' not in line[:36]:
                continue
            row = json.loads(line)
            kind, time, tail = row[:3]
            if kind == 's':
                tasks[tail] = row[8].startswith('CAP')
            elif kind == 'j':
                orders[tail] = row[3].startswith('On station')
            elif tasks.get(tail) and orders.get(tail):
                total += 1
                if not inside(row[3], row[4]):
                    outside += 1
                    if first is None:
                        first = [tail, time, row[3], row[4]]
    print(json.dumps(dict(run=path.name, cap_samples=total, outside=outside, first_exit=first)))
    return total > 0 and outside == 0


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs', nargs='+', type=Path)
    args = parser.parse_args()
    country = Path(__file__).resolve().parents[2] / 'data/maps/pannonia.json'
    test = boundary(json.loads(country.read_text(encoding='utf-8'))['outline']['points'])
    results = [audit(path, test) for path in args.logs]
    raise SystemExit(0 if all(results) else 1)
