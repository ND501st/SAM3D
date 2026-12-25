"""Audit objective air-association recordings against the campaign map."""
import collections
import json
import math
import sys
from pathlib import Path

MAP = Path(__file__).resolve().parents[2] / 'data/maps/pannonia.json'


def zone(point, country):
    x, y = point[0] / 1000, point[1] / 1000
    polygon = country['outline']['points']
    inside = False
    for (a, b), (c, d) in zip(polygon, polygon[1:] + polygon[:1]):
        if (b > y) != (d > y) and a + (c-a)*(y-b)/(d-b) > x:
            inside = not inside
    if inside:
        return 'pannonia'
    distances = {}
    for border in country['borders']:
        line = border['points']
        for (a, b), (c, d) in zip(line, line[1:]):
            dx, dy = c-a, d-b
            t = ((x-a)*dx+(y-b)*dy) / max(1e-12, dx*dx+dy*dy)
            t = max(0, min(1, t))
            dist = math.hypot(x-a-t*dx, y-b-t*dy)
            side = border['neighbour']
            distances[side] = min(dist, distances.get(side, math.inf))
    order = sorted(distances, key=distances.get)
    if len(order) > 1 and distances[order[1]] - distances[order[0]] < 1e-8:
        return 'uncertain'
    return order[0]


def check(path, faction):
    counts = collections.Counter()
    history, positions, recognised = {}, {}, {}
    presumption = []
    country = json.loads(MAP.read_text(encoding='utf8'))
    for line in path.open('rb'):
        if line.startswith(b'["a",'):
            row = json.loads(line)
            positions[row[1], row[2]] = row[3:5]
            continue
        if not line.startswith(b'["e",'):
            continue
        e = json.loads(line)
        stamp, pilot, title, detail, victim = e[1], e[3], e[4], e[5], e[6]
        if title == 'Air identity':
            subject, label, why, *rest = detail.split(' · ')
            key = pilot, subject
            history[key] = stamp, label, why
            if why == 'Friendly recognition':
                recognised[key] = stamp
            if why == 'Checking prior friendly':
                counts['friendly holds'] += 1
            if why == 'Unidentified in opposing airspace' and stamp-recognised.get(key, -999999) < 180000:
                raise ValueError(('Prior friendly cleared by geography', e))
            if 'Observed hostile airspace crossing' in detail:
                raise ValueError(('Wrong policy', e))
            if ' / group ' in detail or why in ('Competing associations', 'Separating returns', 'Track reassigned'):
                if label == 'Hostile' or rest[-1] != 'Hold':
                    raise ValueError(('Unresolved clearance', e))
                counts['group' if ' / group ' in detail else why] += 1
            if 'reacquired' in detail:
                counts['reacquired'] += 1
            if why == 'Unidentified in opposing airspace':
                if label != 'Hostile' or rest[-1] != 'Cleared':
                    raise ValueError(('Territorial assessment', e))
                plot = next((part for part in rest if part.startswith('Plot ')), None)
                if plot:
                    _, east, _, north, _ = plot.split()
                    expected = faction if pilot.startswith('tail/') else 'pannonia'
                    if zone((float(east), float(north)), country) != expected:
                        raise ValueError(('Wrong reported airspace', e))
                    counts['verified measured plots'] += 1
                presumption.append((stamp, pilot, subject))
                counts['presumptions'] += 1
                if pilot.startswith('tail/') == subject.startswith('tail/'):
                    counts['same-side presumptions'] += 1
        if e[10] in ('AAM', 'gun') and title.endswith(' · fired') and detail.startswith('Fired by '):
            when, label, why = history[pilot, victim]
            if label != 'Hostile' or not 0 <= stamp-when <= 18000:
                raise ValueError(('Release without a recorded hostile', e))
            counts['shots'] += 1
            if why == 'Unidentified in opposing airspace':
                counts['territorial shots'] += 1
            if pilot.startswith('tail/') == victim.startswith('tail/'):
                counts['friendly shots'] += 1
    for stamp, pilot, target in presumption:
        point = positions.get((stamp, target))
        if point is None:
            counts['no exact sample'] += 1
            continue
        expected = faction if pilot.startswith('tail/') else 'pannonia'
        if zone(point, country) != expected:
            raise ValueError(('Check border measurement', stamp, pilot, target, point))
        counts['verified positions'] += 1
    if not history:
        raise ValueError('Recording has no pilot assessments')
    print(path.name, dict(counts))


if __name__ == '__main__':
    for name in sys.argv[1:]:
        file = Path(name)
        faction = next((name for name in ('warsaw_pact', 'nato', 'neutral', 'rebels') if name in file.stem), None)
        if not faction:
            raise ValueError('Include faction in the recording filename')
        check(file, faction)
