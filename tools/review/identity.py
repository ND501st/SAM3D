"""Audit live pilot labels at launch. Counts describe this seed, not doctrine."""
import json
import math
import sys
from collections import Counter
from pathlib import Path


def audit(path):
    latest = {}
    labels, basis, ranges = Counter(), Counter(), Counter()
    friendly_shots = []
    lethal = set()
    mistakes = []
    for line in path.open('rb'):
        if not line.startswith(b'["e",') or not any(x in line for x in
                (b'"Air identity"', b'"AAM"', b'"gun"', b'"Friendly fire"', b'"Friendly loss"')):
            continue
        e = json.loads(line)
        ms, source, title, detail, target = e[1], e[3], e[4], e[5], e[6]
        if title == 'Air identity':
            subject, label, reason, *rest = detail.split(' · ')
            latest[source, subject] = ms, label, reason
            labels[label] += 1
            if (label == 'Hostile') != (rest[-1] == 'Cleared'):
                raise ValueError(e)
        if title in ('Friendly fire', 'Friendly loss'):
            mistakes.append((ms, source, title, detail))
        if e[10] not in ('AAM', 'gun') or not detail.startswith('Fired by '):
            continue
        if title.endswith(' · lethal') and source.startswith('tail/') == target.startswith('tail/'):
            lethal.add((ms, source, target))
        if not title.endswith(' · fired'):
            continue
        stamp, label, reason = latest[source, target]
        if label != 'Hostile' or not 0 <= ms - stamp <= 18000:
            raise ValueError((ms, source, target, stamp, label))
        basis[reason] += 1
        if e[10] == 'AAM':
            r = e[12]
            distance = math.dist(r[1:4], r[4:7]) / 1000
            ranges[r[7]] += 1
            if distance > 10:
                ranges[r[7] + ' beyond 10 km'] += 1
        else:
            ranges['gun'] += 1
        if source.startswith('tail/') == target.startswith('tail/'):
            friendly_shots.append((ms, source, target))
            if not any(m[:3] == (ms, source, 'Friendly fire') and m[3].startswith(target + ' ')
                       for m in mistakes):
                raise ValueError(('Unmarked friendly shot', e))
    if not labels:
        raise ValueError('Recording has no pilot assessments')
    recorded = {(ms, source, detail.split(' · ')[0]) for ms, source, title, detail in mistakes
                if title == 'Friendly loss'}
    if recorded != lethal:
        raise ValueError(('Mismatched friendly losses', recorded, lethal))
    print(path.name, labels, basis, ranges, 'friendly shots', friendly_shots, 'incidents', mistakes)


if __name__ == '__main__':
    for arg in sys.argv[1:]:
        audit(Path(arg))
