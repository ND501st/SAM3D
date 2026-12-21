"""Check pilot-controlled radar standby against the independent recording streams."""
from collections import Counter, defaultdict
import json
from pathlib import Path
import sys


def audit(path):
    windows = defaultdict(list)
    signals = defaultdict(list)
    starts, ends = Counter(), Counter()
    fleet, modes, handoffs = {}, defaultdict(list), []
    links, holdings = Counter(), Counter()
    with path.open('rb') as log:
        for line in log:
            if line.startswith(b'["e",') and any(k in line for k in
                    (b'Silent intercept', b'Resume radar search', b'"radio"', b'Radar status', b'Controller handoff')):
                _, ms, layer, pilot, action, detail, peer = json.loads(line)[:7]
                if action == 'Radar status':
                    modes[pilot].append((ms, detail))
                elif action == 'Controller handoff':
                    handoffs.append((ms, pilot))
                elif action == 'Command link · vector':
                    links[peer] += 1
                elif action == 'Silent intercept' and detail.startswith('Command link'):
                    holdings[pilot] += 1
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
            elif line.startswith(b'["n","tail/'):
                row = json.loads(line)
                fleet[row[1]] = row[5]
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
    if modes:
        from bisect import bisect_right

        def transmitter(pilot, ms):
            series = modes[pilot]
            i = bisect_right(series, (ms, chr(0x10ffff))) - 1
            assert i >= 0, (pilot, ms, 'missing radar status')
            return series[i][1]

        for ms, pilot in handoffs:
            assert transmitter(pilot, ms).startswith('Standby'), (pilot, ms)
        checked = 0
        for pilot, reports in signals.items():
            if pilot not in modes:
                continue
            for ms, signal in reports:
                if signal == 'RWR':
                    assert not transmitter(pilot, ms).startswith('Standby'), (pilot, ms)
                    checked += 1
        for pilot, kind in fleet.items():
            if kind == 'mig21mf':
                assert not links[pilot] and not holdings[pilot], pilot
                assert all('Lazur' not in row[1] for row in modes.get(pilot, ())), pilot
        print(path.name, 'handoffs', len(handoffs), 'RWR checks', checked, 'bis-L vectors',
              sum(n for key, n in links.items() if fleet.get(key) == 'mig21bis'))
    print(path.name, sum(starts.values()), 'starts', dict(starts), 'ends', dict(ends))
    assert not conflicts, conflicts[:10]


if __name__ == '__main__':
    for arg in sys.argv[1:]:
        audit(Path(arg))
