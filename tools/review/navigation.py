"""Validate filed orders, dated revisions and per-member waypoint continuity."""
import collections
import json
import math
from pathlib import Path
import sys


def check(path):
    orders = collections.defaultdict(list)
    motion = collections.defaultdict(dict)
    fixes = []
    changes = collections.Counter()
    with path.open(encoding='utf8') as stream:
        for line in stream:
            if not line.startswith(('["j",', '["a",', '["s",', '["e",')):
                continue
            r = json.loads(line)
            t, key = r[1:3]
            if r[0] == 'e':
                if r[4] in ('Pass cancelled', 'Succession', 'Reserve'):
                    changes[r[4]] += 1
                continue
            if r[0] == 'j':
                if not all(len(p) == 3 and all(map(math.isfinite, p)) for p in r[5]):
                    raise ValueError(f'{key} invalid waypoint at {t}')
                orders[key].append((t, r[3], r[4]))
                continue
            if not (key.startswith('tail/') or '/member/' in key):
                continue
            if r[0] == 'a':
                motion[key][t] = r[3:6]
            elif '/member/' in key and r[6] in ('Airborne', 'Exited') and r[3] is not None:
                fixes.append((key, t, r[3:6]))
    for key, points in motion.items():
        if not orders[key] or orders[key][0][1] != 'Filed' or orders[key][0][0] > min(points):
            raise ValueError(f'{key} no filed order before motion')
        prev = None
        for t, pos in sorted(points.items()):
            if prev and '/member/' in key:
                elapsed = (t-prev[0])/1000
                if abs(pos[2]-prev[1][2]) > 25*elapsed+.01:
                    raise ValueError(f'{key} altitude discontinuity at {t}')
            prev = t, pos
    checked = 0
    for key, t, pos in fixes:
        samples = motion.get(key, {})
        tick = t - t % 2000
        if tick not in samples or tick == min(samples):
            continue
        if math.dist(samples[tick], pos) > 1.:
            raise ValueError(f'{key} inconsistent waypoint at {t}')
        checked += 1
    print(path.name, 'moving aircraft IDs', len(motion), 'checked fixes', checked,
          'filed', sum(reason == 'Filed' for rows in orders.values() for _, reason, _ in rows),
          'revisions', sum(len(rows) for rows in orders.values()), dict(changes))


if __name__ == '__main__':
    for arg in sys.argv[1:]:
        check(Path(arg))
