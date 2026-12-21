"""Check member-level stores and ARM ownership in completed campaign recordings."""
from collections import Counter, defaultdict
import gzip
import json
from pathlib import Path
import sys


def audit(path):
    manifests = defaultdict(list)
    actions = Counter()
    air = defaultdict(list)
    aam = Counter()
    fired = Counter()
    reasons = Counter()
    departures = {}
    ended = False
    with (gzip.open(path, 'rb') if path.suffix == '.gz' else path.open('rb')) as stream:
        for line in stream:
            if line.startswith(b'["end"'):
                ended = True
            if not line.startswith(b'["e",'):
                continue
            row = json.loads(line)
            _, when, category, key, title, detail = row[:6]
            if title == 'Air weapons remaining':
                parts = (item.rsplit(' × ', 1) for item in detail.split(' · ') if ' × ' in item)
                air[key].append((when, {weapon: int(count) for weapon, count in parts}))
            if category == 'missiles' and row[10] == 'AAM' and row[12][0] == 'launch':
                aam[key, when, row[12][7]] += 1
            if title == 'Ground weapons remaining':
                items = dict(part.rsplit(' × ', 1) for part in detail.split(' · '))
                assert '/member/' in key or key.startswith('tail/'), row
                manifests[key].append((when, {k: int(n) for k, n in items.items()}))
            if title == 'Emitter selected':
                reasons[detail.split(' · ')[-1]] += 1
            if title in ('Reassess', 'Return to base', 'Payload jettisoned'):
                actions[title] += 1
            if category == 'sorties' and 'Anti-radar missiles ' in detail and ' × ' in title:
                departures[key] = int(detail.split('Anti-radar missiles ')[1].splitlines()[0])
            if category == 'missiles' and row[10] == 'ARM' and row[12][0] == 'launch':
                fired[key, when, detail.split(' · ')[0]] += 1
    assert ended and manifests, path
    spent = Counter()
    initial = Counter()
    for key, rows in manifests.items():
        previous = None
        for when, stores in sorted(rows, key=lambda r: r[0]):
            for weapon, count in stores.items():
                assert count >= 0, (key, stores)
                if previous is None and '_class' in weapon:
                    initial[key.split('/member/')[0]] += count
                if previous is not None and not key.startswith('tail/'):
                    assert count <= previous[weapon], (key, previous, stores)
                    if '_class' in weapon and count < previous[weapon]:
                        spent[key, when, weapon] += previous[weapon] - count
            previous = stores
    for (key, when, weapon), amount in aam.items():
        history = sorted(air[key], key=lambda r: r[0])
        changes = [(before.get(weapon, 0) - after.get(weapon, 0))
                   for (_, before), (time, after) in zip(history, history[1:]) if time == when]
        assert sum(n for n in changes if n > 0) == amount, (key, when, weapon, changes, amount)
    print('Checked', sum(aam.values()), 'air-to-air launches')
    assert fired == spent, (fired - spent, spent - fired)
    assert all(initial[key] == amount for key, amount in departures.items()), (initial, departures)
    print(path.name, len(manifests), 'aircraft with ground stores,', sum(fired.values()), 'ARM launches',
          dict(actions), dict(reasons))


if __name__ == '__main__':
    for filename in sys.argv[1:]:
        audit(Path(filename))
