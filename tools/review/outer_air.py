"""Audit the two seed-six national campaign recordings without loading them into RAM."""
import gzip
import json
import math
import sys
from collections import Counter
from pathlib import Path


def audit(path):
    counts = Counter()
    gates = set()
    fields, radars, batteries, departures, recovered = {}, set(), set(), {}, set()
    seen, fixes, dashes, plots = {}, {}, set(), set()
    types = {}
    side = None
    end = None
    with (gzip.open(path, 'rb') if path.suffix == '.gz' else path.open('rb')) as stream:
        for line in stream:
            if line.startswith(b'["k"'):
                if b'_watch_' in line:
                    row = json.loads(line)
                    if row[8] in radars and row[10] == 'Detected':
                        counts['EWR returns'] += 1
                elif b'"own"' in line and b'"Radar plot"' in line and b'"raid/' in line:
                    row = json.loads(line)
                    if row[2] == 'own' and row[11] is not None and row[12] is not None:
                        if row[11] < -180000 or row[12] > 140000 or row[11] > 150000 or row[12] < -180000:
                            plots.add(row[4])
                continue
            if line.startswith(b'["a"'):
                if b'/member/' not in line and b'"tail/' not in line:
                    continue
                row = json.loads(line)
                key = row[2]
                if key in fixes:
                    prev = fixes[key]
                    dt = row[1] - prev[1]
                    if 0 < dt <= 10000:
                        mps = 1000 * math.dist(prev[3:6], row[3:6]) / dt
                        assert math.isfinite(mps), key
                        if mps < .1 and row[5] > 100:
                            counts['stationary aloft ms'] += dt
                        if abs(row[5] - prev[5]) > 5:
                            counts['altitude changes'] += 1
                fixes[key] = row
                continue
            if line.startswith(b'["j"'):
                if b'"Dash ' in line:
                    dashes.add(json.loads(line)[2])
                continue
            if not line.startswith((b'["n",', b'["s",', b'["e",', b'["end"')):
                continue
            row = json.loads(line)
            if row[0] == 'n':
                key = row[1]
                if row[3] != 'enemy':
                    continue
                if '_station_' in key:
                    side = key.split('_station_')[0]
                    fields[key] = None
                elif '_watch_' in key:
                    radars.add(key)
                elif '_battery_' in key:
                    batteries.add(key)
                elif row[2] == 'air' and '/member/' not in key:
                    types[key] = row[5]
            elif row[0] == 's':
                if row[2] in fields:
                    fields[row[2]] = row[3:6]
                if row[2] in departures and row[2] not in seen:
                    when, field = departures[row[2]]
                    assert when == row[1] and fields[field] == row[3:6], row
                    seen[row[2]] = field
            elif row[0] == 'e':
                _, when, category, key, label, detail, peer = row[:7]
                if label == 'Departure':
                    assert key in fields and peer not in departures, row
                    departures[peer] = (when, key)
                elif label == 'Recovery' and key in fields:
                    assert peer in departures and departures[peer][1] == key and departures[peer][0] < when, row
                    recovered.add(peer)
                elif label in ('Field scramble', 'Alert launch'):
                    counts[label] += 1
                elif category == 'missiles' and key in batteries and label == '1 SAM round':
                    counts['exterior rounds'] += 1
                elif category == 'plans' and key.startswith('raid/'):
                    for item in detail.splitlines():
                        if item.startswith('Priority '):
                            counts[item.split(' · ')[1]] += 1
                        if '|' in item and item[0] in 'NW':
                            gates.add(item.split('|')[0])
                        if item.startswith('Zone '):
                            counts['zone assessments'] += 1
            elif row[0] == 'end':
                end = row[1]
    assert end == 86400000, end
    assert (len(fields), len(radars), len(batteries)) == (4, 3, 3)
    assert all(k.startswith(side + '_') for k in radars | batteries)
    assert seen and len(seen) == len(departures) and recovered
    assert counts['EWR returns'] and plots and counts['altitude changes']
    print(path.name, dict(counts))
    print('Exterior SAM rounds', counts['exterior rounds'])
    print('Verified departure points', len(seen), 'by station', dict(Counter(seen.values())))
    print('Recoveries', len(recovered), 'dashing aircraft', len(dashes), 'off-grid radar subjects', len(plots))
    print('Flight roles', dict(Counter(types.get(k) for k in departures)), 'planned approaches', sorted(gates))


if __name__ == '__main__':
    for arg in sys.argv[1:]:
        audit(Path(arg))
