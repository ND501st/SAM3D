"""Diagnostics for objective recordings. Each episode groups one observer and
one subject over successive assessment notices no more than 26 seconds apart.
An episode can include a brief loss and reacquisition. It is not proof of pursuit.
Investigations use pilot decisions and end at first clearance or task change.
"""
import collections
import json
import math
import sys
from pathlib import Path


def episodes(path):
    history = collections.defaultdict(list)
    counts = collections.Counter()
    fixes = collections.defaultdict(dict)
    for line in path.open('rb'):
        if line.startswith(b'["a",'):
            row = json.loads(line)
            fixes[row[2]][row[1]] = row[3:6]
        if not line.startswith(b'["e",'):
            continue
        row = json.loads(line)
        stamp, pilot, title, detail = row[1], row[3], row[4], row[5]
        if title in ('GCI · ID check', 'AWACS · ID check'):
            counts['match' if detail.startswith('Independent') else 'no match'] += 1
        if title != 'Air identity':
            continue
        subject, label, reason, *_ = detail.split(' · ')
        if pilot.startswith('tail/') == subject.startswith('tail/'):
            continue
        history[pilot, subject].append((stamp, label, reason))
    spans = []
    for (pilot, subject), rows in history.items():
        last = None
        for stamp, label, reason in sorted(rows):
            if last is None or stamp-last > 26000:
                spans.append(dict(pilot=pilot, subject=subject, start=stamp, end=stamp,
                                  decision=None, reason='', closest=None))
            current = spans[-1]
            current['end'] = stamp
            if label == 'Hostile' and current['decision'] is None:
                current.update(decision=stamp, reason=reason)
                counts[reason] += 1
            if stamp in fixes[pilot] and stamp in fixes[subject]:
                distance = math.dist(fixes[pilot][stamp], fixes[subject][stamp])
                if current['closest'] is None or distance < current['closest']:
                    current['closest'] = round(distance)
            last = stamp
    return spans, counts


def pursuits(path):
    """Intervals spent actively investigating before the first hostile assessment."""
    latest = {}
    active = {}
    result = []
    end = 0
    for line in path.open('rb'):
        if not line.startswith(b'["e",'):
            continue
        row = json.loads(line)
        stamp, pilot, title, detail = row[1], row[3], row[4], row[5]
        end = max(end, stamp)
        if title == 'Air identity':
            contact, label, reason, *_ = detail.split(' · ')
            latest[pilot, contact] = stamp, label
            if label == 'Hostile' and pilot in active and active[pilot]['target'] == contact:
                active[pilot].update(stop=stamp, outcome=reason)
                del active[pilot]
            continue
        if title != 'Pilot state' and row[2] != 'kills':
            continue
        fields = detail.splitlines()[0].split(' · ') if detail else []
        target = fields[2] if title == 'Pilot state' and len(fields)>2 and fields[1]=='Investigate' else ''
        if pilot in active:
            if active[pilot]['target'] == target:
                continue
            active[pilot].update(stop=stamp, outcome='Ended or switched')
            del active[pilot]
        if not target or target.startswith('tail/') == pilot.startswith('tail/'):
            continue
        seen, label = latest.get((pilot, target), (-99999, ''))
        if stamp-seen <= 18000 and label == 'Hostile':
            continue
        result.append(dict(pilot=pilot, target=target, start=stamp))
        active[pilot] = result[-1]
    for item in active.values():
        item.update(stop=end, outcome='Recording ended')
    return result


def audit(path):
    runs = pursuits(path)
    durations = [r['stop']-r['start'] for r in runs]
    print(path.name, 'active investigations', len(runs), '>=60s', sum(t>=60000 for t in durations),
          'longest (s)', max(durations, default=0)//1000)
    spans, counts = episodes(path)
    long = [s for s in spans if s['end']-s['start'] >= 30000]
    open_cases = [s for s in long if s['decision'] is None]
    print(path.name, 'pairs/episodes', len(spans), '30s+', len(long), 'never hostile', len(open_cases), dict(counts))
    for s in sorted(open_cases, key=lambda x: x['start']-x['end'])[:4]:
        print('  ', s['pilot'], s['subject'], s['start']//1000,
              (s['end']-s['start'])//1000, 's, nearest sampled m', s['closest'])


if __name__ == '__main__':
    for argument in sys.argv[1:]:
        audit(Path(argument))
