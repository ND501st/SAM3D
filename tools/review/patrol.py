"""Check Pannonian CAP orbit samples and optionally controller vectors against the national boundary."""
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


def audit(path, inside, vectors=False):
    tasks, orders = {}, {}
    total = outside = issued = routes = 0
    violations = []
    first = None
    with path.open('rb') as stream:
        for line in stream:
            if vectors and line.startswith(b'["e",') and (b'"Projected intercept"' in line or b'"Last reported area"' in line):
                event = json.loads(line)
                if event[3].startswith('tail/') and event[4] in ('Projected intercept', 'Last reported area'):
                    issued += 1
                    if not inside(*event[7:9]):
                        violations.append([event[3], event[1], event[4], *event[7:9]])
                continue
            if line[:4] not in (b'["s"', b'["j"', b'["a"') or b'"tail/' not in line[:36]:
                continue
            row = json.loads(line)
            kind, time, tail = row[:3]
            if kind == 's':
                tasks[tail] = row[8].startswith('CAP')
            elif kind == 'j':
                orders[tail] = row[3].startswith('On station')
                if vectors and row[3].startswith('Intercept') and row[5]:
                    routes += 1
                    goal = row[5][-1][:2]
                    if not inside(*goal):
                        violations.append([tail, time, row[3], *goal])
            elif tasks.get(tail) and orders.get(tail):
                total += 1
                if not inside(row[3], row[4]):
                    outside += 1
                    if first is None:
                        first = [tail, time, row[3], row[4]]
    report = dict(run=path.name, cap_samples=total, outside=outside, first_exit=first)
    if vectors:
        report.update(vectors=issued, intercept_routes=routes, outside_goals=len(violations),
                      first_outside_goal=next(iter(violations), None))
    print(json.dumps(report))
    return total > 0 and outside == 0 and not violations


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs', nargs='+', type=Path)
    parser.add_argument('--vectors', action='store_true', help='Also check controller orders and intercept route endpoints')
    args = parser.parse_args()
    country = Path(__file__).resolve().parents[2] / 'data/maps/pannonia.json'
    test = boundary(json.loads(country.read_text(encoding='utf-8'))['outline']['points'])
    results = [audit(path, test, args.vectors) for path in args.logs]
    raise SystemExit(0 if all(results) else 1)
