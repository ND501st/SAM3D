"""Compare fighter instructions and radio traffic. Pass --check for new runs."""
import argparse
from collections import Counter
import json
from pathlib import Path


def audit(path, check):
    counts = Counter()
    courses = Counter()
    previous = {}
    violations = []
    with path.open('rb') as stream:
        for line in stream:
            if line.startswith(b'["k",') and b'heading ' in line.lower():
                report = json.loads(line)
                key = report[10] if report[10] in ('Radar plot', 'Local sweep', 'Local track', 'Cued track') else report[16].split(' · ')[0].split('\n')[0]
                if report[10] == 'Warning report':
                    key = 'HQ'
                elif report[10] == 'Board update':
                    key = 'Sector'
                elif report[10] == 'Warning received':
                    key = 'Radio'
                elif report[10] == 'Sighting':
                    key = 'Ground'
                if report[11] is None or report[12] is None:
                    violations.append((report[1], report[8], 'no position'))
                courses[key, 'unknown' if 'heading unknown' in report[16].lower() else 'course'] += 1
            if not line.startswith(b'["e",'):
                continue
            _, ms, layer, sender, title, detail, recipient = json.loads(line)[:7]
            if layer == 'sorties':
                if title in ('Last reported area', 'Projected intercept'):
                    if title == 'Projected intercept':
                        counts['projections'] += 1
                        previous[sender] = ms
                        if ' · lead 0 m' in detail:
                            violations.append((ms, sender, detail))
                    else:
                        counts['area_orders'] += 1
                        if sender in previous and 0 <= ms - previous[sender] <= 120000:
                            counts['area_after_projection_120s'] += 1
                if 'Search reported area · unconfirmed' in detail:
                    counts['unconfirmed_turns'] += 1
                if title == 'Monitor' and ('maintain assigned course' in detail or 'retain assignment' in detail):
                    counts['maintained'] += 1
            elif layer == 'radio' and title in ('Ground control warning', 'AWACS warning'):
                if not recipient.startswith(('tail/', 'raid/')):
                    continue
                counts['home_calls' if recipient.startswith('tail/') else 'visiting_calls'] += 1
                if 'advisory only' in detail:
                    counts['advisories'] += 1
                elif 'controller track' in detail:
                    counts['tracks'] += 1
                elif check:
                    violations.append((ms, sender, detail))
    print(path.name, dict(counts))
    if courses:
        print('With course / total', {key: (courses[key, 'course'], courses[key, 'course'] + courses[key, 'unknown'])
                                       for key in sorted(set(k for k, _ in courses))})
    if check and any(not courses[key, 'course'] for key in ['Ground', 'Radar plot', 'HQ', 'Sector', 'Onboard radar', 'Visual']):
        raise ValueError('Missing observation course evidence')
    if check and (not counts['projections'] or counts['area_orders'] or counts['unconfirmed_turns'] or violations):
        raise ValueError((path.name, violations[:5]))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs', nargs='+', type=Path)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    for log in args.logs:
        audit(log, args.check)
