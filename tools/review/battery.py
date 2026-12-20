"""Check the child assets, positions and links in tactical campaign recordings."""
import json
import math
import sys
from collections import Counter, defaultdict
from pathlib import Path


def check(path):
    states = defaultdict(list)
    names = {}
    shots = []
    counts = Counter()
    for raw in path.open('rb'):
        if raw.startswith(b'["n",'):
            row = json.loads(raw)
            if row[2] == 'equipment':
                names[row[1]] = row[5]
        elif raw.startswith(b'["s",'):
            row = json.loads(raw)
            if row[2] in names:
                states[row[2]].append(row)
        elif raw.startswith(b'["k",') and any(t in raw for t in (b'Local sweep', b'Cued track', b'Local track')):
            row = json.loads(raw)
            assert row[8] == row[18] and row[8] in names
            assert row[19] == ('search' if row[10] == 'Local sweep' else 'track')
            counts[row[10]] += 1
        elif raw.startswith(b'["e",') and any(t in raw for t in (b'SAM round', b'anti-radar missiles', b'Gun burst')):
            shots.append(json.loads(raw))
        elif raw.startswith(b'["end",'):
            counts['closed'] += 1
    assert counts['closed'] == 1
    for event in shots:
        family = event[10]
        asset = event[6] if family == 'ARM' else event[3]
        assert asset in names, event
        if family == 'ARM':
            assert names[asset] in ('osa_9a33','zsu_23_4','kub_radar','p18','p15','s75_radar','s125_radar','son9_radar','son30_radar')
            point = event[12][4:7]
        elif family == 'SAM':
            point = event[12][1:4]
        else:
            assert family == 'AAA'
            point = event[7:10]
        assert math.dist(point, event[7:10]) < .01
        assert any(math.dist(point, s[3:6]) < .1 for s in states[asset] if s[3] is not None), event
        counts[family] += 1
    print(path.name, dict(counts))


if __name__ == '__main__':
    for arg in sys.argv[1:]:
        check(Path(arg))
