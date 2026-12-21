"""Audit station sorties and per-member planned deliveries in short campaign recordings."""
from collections import Counter
import gzip
import json
from pathlib import Path
import sys


def audit(path):
    names, pending, cover = {}, {}, {}
    flights, outcomes, actions = Counter(), Counter(), Counter()
    with (gzip.open if path.suffix == '.gz' else open)(path, 'rt', encoding='utf8') as rows:
        for line in rows:
            if not line.startswith(('["n"', '["e"')):
                continue
            r = json.loads(line)
            if r[0] == 'n':
                names[r[1]] = r[5]
                continue
            _, when, category, key, title, detail, target = r[:7]
            action = title.split(' · ')[0]
            if category == 'sorties' and title == 'Departure':
                flights[names.get(target, '?')] += 1
            if title in ('RWR correlation', 'Split and withdraw', 'Break off', 'Hold short', 'Cover wingman', 'Pass cancelled'):
                actions[title] += 1
            if title == 'Cover wingman' and key.startswith('tail/'):
                assert when - cover.get(key, -36000) >= 35000, (when, key, 'cover cooldown')
                cover[key] = when
            if category != 'weapons' or '/member/' not in key:
                continue
            if action == 'Release':
                assert key not in pending, (key, 'duplicate release')
                pending[key] = when, title.split(' · ')[-1]
            elif action in ('Hit', 'Miss', 'No effect'):
                released, weapon = pending.pop(key)
                assert title.endswith(' · ' + weapon) and when >= released, (key, title, released, when)
                outcomes[action] += 1
    print(path.name, dict(flights), dict(outcomes), dict(actions), 'still in flight', pending)
    assert flights['cap'] and flights['elint'] and not pending


if __name__ == '__main__':
    for arg in sys.argv[1:]:
        audit(Path(arg))
