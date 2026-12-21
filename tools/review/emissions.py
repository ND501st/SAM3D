"""Check pilot-controlled radar standby against the independent recording streams."""
from collections import Counter, defaultdict
import json
from pathlib import Path
import sys


def audit(path):
    windows = defaultdict(list)
    signals = defaultdict(list)
    starts, ends = Counter(), Counter()
    with path.open('rb') as log:
        for line in log:
            if line.startswith(b'["e",') and any(k in line for k in
                    (b'Silent intercept', b'Resume radar search', b'"radio"')):
                _, ms, layer, pilot, action, detail = json.loads(line)[:6]
                if layer == 'radio':
                    signals[pilot].append((ms, action))
                elif action == 'Silent intercept':
                    quiet = 'routine radio silent' in detail or 'receive only' in detail
                    windows[pilot].append([ms, None, quiet])
                    starts[('home' if pilot.startswith('tail/') else 'visiting',
                            detail.split(' · ')[0], quiet)] += 1
                elif action == 'Resume radar search':
                    interval = windows[pilot][-1]
                    assert interval[1] is None and interval[0] < ms, (pilot, interval, ms)
                    interval[1] = ms
                    ends[detail] += 1
            elif line.startswith(b'["k",') and (b'Onboard radar' in line or b'"rwr"' in line):
                row = json.loads(line)
                if row[7] == 'RWR':
                    signals[row[4]].append((row[1], 'RWR'))
                elif row[16].startswith('Onboard radar'):
                    signals[row[18]].append((row[1], 'Radar'))
    assert windows, 'No recorded controlled approaches'
    conflicts = []
    for pilot, periods in windows.items():
        for begin, end, quiet in periods:
            if end is None:
                continue  # aircraft lost, sortie ended or recording cut short
            for ms, signal in signals[pilot]:
                if not begin <= ms < end:
                    continue
                if signal in ('Radar', 'RWR') or (quiet and 'Contact update' in signal):
                    conflicts.append((pilot, begin, end, ms, signal))
    print(path.name, sum(starts.values()), 'starts', dict(starts), 'ends', dict(ends))
    assert not conflicts, conflicts[:10]


if __name__ == '__main__':
    for arg in sys.argv[1:]:
        audit(Path(arg))
