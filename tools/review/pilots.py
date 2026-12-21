"""Compare pilot decisions and routine route interruptions in recorded campaigns."""
import argparse
from collections import Counter, defaultdict
import itertools
import json
import math
import re
from pathlib import Path


def verify_shadow(reference, shadow):
    # Adding proposals must leave every pre-existing record byte-identical.
    with reference.open('rb') as base, shadow.open('rb') as trial:
        actual = (row for row in trial if not (row.startswith(b'["e",') and b',"Pilot proposal",' in row))
        for n, (a, b) in enumerate(itertools.zip_longest(base, actual), 1):
            if a != b:
                raise ValueError(f'First difference at baseline row {n}: {str(a)[:120]} vs {str(b)[:120]}')


def audit_radio(path):
    """Check launch attribution and controller holds from the recorded messages."""
    busy = {}
    statuses = Counter()
    shots, calls, copied = set(), set(), set()
    vectors = []
    with path.open('rb') as stream:
        for line in stream:
            if not line.startswith(b'["e",') or not any(token in line for token in
                    (b'"radio"', b'"AAM"', b'Pilot ', b'"Projected intercept"', b'"Last reported area"')):
                continue
            row = json.loads(line)
            _, ms, layer, sender, title, detail, receiver = row[:7]
            if title == 'Pilot state' and ' warning · ' in detail and ' via ' in detail:
                statuses['decisions_with_relay'] += 1
            if row[10] == 'AAM' and row[12][0] == 'launch':
                shots.add((ms, sender, row[12][7], row[12][9].split('/')[-1]))
            if layer not in ('radio', 'sorties'):
                continue
            if title in ('Projected intercept', 'Last reported area') and busy.get(sender, -1) > ms:
                vectors.append((sender, ms, 'waypoint'))
            if title in ('Voice · vector', 'Command link · vector') and busy.get(receiver, -1) > ms:
                vectors.append((receiver, ms))
            if title in ('Pilot · Committed', 'Pilot · Judy', 'Pilot · Status', 'Pilot · Contact lost', 'Pilot · Reacquired'):
                busy[sender] = ms + 90000
                statuses['held' if title != 'Pilot · Status' else 'renewed'] += 1
                if title in ('Pilot · Contact lost', 'Pilot · Reacquired'):
                    statuses[title] += 1
            if title == 'Pilot · Disengaged':
                busy.pop(sender, None)
                statuses['released'] += 1
            if title.startswith('No copy · Pilot · '):
                statuses['missed_receivers'] += 1
            if title.startswith('Pilot · ') and receiver.startswith(('sector', 'post/')) and 'grid ' in detail:
                statuses['reports_to_control'] += 1
            if ' · round ' in detail and 'Pilot · ' in title:
                match = re.match(r'([\w-]+) · round (\d+)', detail)
                if not match:
                    raise ValueError(detail)
                key = (ms, sender, *match.groups())
                calls.add(key)
                if layer == 'radio' and not title.startswith('No copy'):
                    copied.add(key)
    if statuses and (shots != calls or vectors):
        raise ValueError(dict(missing=sorted(shots-calls)[:5], extra=sorted(calls-shots)[:5], vectors=vectors[:5]))
    return dict(statuses, launches=len(shots), calls=len(calls), copied=len(copied), vectors_during_hold=len(vectors))



def audit_plumes(path):
    launches, sightings, heard, breaks = set(), set(), set(), set()
    remaining, drops = {}, set()
    counts = Counter()
    with path.open('rb') as stream:
        for line in stream:
            if not line.startswith(b'["e",') or not any(t in line for t in
                    (b'"AAM"', b'"SAM"', b'plume', b'Smoke', b'jettisoned', b' remaining"')):
                continue
            e = json.loads(line)
            _, ms, layer, sender, title, detail, receiver = e[:7]
            if e[10] in ('SAM', 'AAM') and e[12][0] == 'launch':
                launches.add((ms, e[10]))
            if title == 'Launch plume spotted':
                kind = 'SAM' if 'ground launch' in detail else 'AAM'
                if (ms, kind) not in launches:
                    raise ValueError(f'No launch for {detail} at {ms}')
                sightings.add((ms, sender))
                counts[kind + '_sightings'] += 1
            if layer == 'radio' and title == 'Pilot · Smoke in the air':
                if (ms, sender) not in sightings:
                    raise ValueError(f'Unobserved launch call from {sender} at {ms}')
                heard.add((ms, receiver))
            if title == 'Defensive break' and detail.startswith('Smoke'):
                copied = detail.startswith('Smoke warning copied')
                if (ms, sender) not in (heard if copied else sightings):
                    raise ValueError(f'No evidence for break from {sender} at {ms}')
                breaks.add((ms, sender))
                counts['copied_breaks' if copied else 'visual_breaks'] += 1
            if title in ('Tanks jettisoned', 'Payload jettisoned'):
                if '/member/' in sender and (sender, title) in drops:
                    raise ValueError(f'Repeated drop by {sender}')
                drops.add((sender, title))
                counts[title] += 1
            if layer == 'countermeasures' and '/member/' in sender:
                match = re.search(r'(\d+) used · (\d+) remaining$', detail)
                if match:
                    used, left = map(int, match.groups())
                    key = (sender, title)
                    if used <= 0 or remaining.get(key, left + used) != left + used:
                        raise ValueError(f'Inconsistent stores for {key} at {ms}')
                    remaining[key] = left
                    counts[title + '_bursts'] += 1
    counts['aircraft_breaks'] = len(breaks)
    return counts

def audit(path):
    orders = defaultdict(list)
    traces = {}
    counts = Counter()
    members = set()
    prior_state = {}
    rapid_returns = Counter()
    return_tasks = Counter()
    orders_under_pilot_control = 0
    with path.open('rb') as stream:
        for line in stream:
            if line.startswith(b'["e",') and any(token in line for token in
                    (b',"Pilot ', b'"Projected intercept"', b'"Last reported area"')):
                e = json.loads(line)
                if e[4] in ('Projected intercept', 'Last reported area'):
                    previous = prior_state.get(e[3])
                    if previous and previous[0] in ('Committed', 'Close fight', 'Evasive', 'Reacquiring'):
                        orders_under_pilot_control += 1
                if e[4] in ('Pilot state', 'Pilot proposal'):
                    headline = e[5].splitlines()[0].split(' · ')
                    state = headline[0]
                    counts[state] += 1
                    members.add(e[3])
                    if e[4] == 'Pilot state':
                        # Both home tails and visiting members. This includes
                        # valid returns after defensive breaks and new contacts.
                        previous = prior_state.get(e[3])
                        if (state in ('Committed', 'Close fight') and previous
                                and previous[0] == 'Rejoining' and 0 <= e[1] - previous[1] <= 10000):
                            rapid_returns[previous[2]] += 1
                            return_tasks[headline[1] if len(headline) > 1 else "unknown"] += 1
                        lines = e[5].splitlines()
                        prior_state[e[3]] = (state, e[1], lines[1] if len(lines) > 1 else 'unknown')
                continue
            if not line.startswith((b'["j",', b'["a",')) or b'/member/' not in line[:65]:
                continue
            e = json.loads(line)
            _, t, key = e[:3]
            if e[0] == 'a':
                traces[key, t] = e[6]
                continue
            action = e[3].split(' · ')[0]
            if action == 'Filed':
                continue
            if action in ('Investigate', 'Reacquire', 'Screen', 'Cover wingman', 'Offset', 'Stand off', 'Support shot'):
                action = 'response'
            elif action in ('Rejoin', 'Proceed', 'Regroup'):
                action = 'route'
            if not orders[key] or orders[key][-1][0] != action:
                orders[key].append((action, t, e[3]))

    cases = []
    reversals = []
    for key, rows in orders.items():
        def turn(start, stop):
            a, b = traces.get((key, start)), traces.get((key, stop))
            if a is None or b is None:
                return 0.
            return math.degrees(math.remainder(b - a, math.tau))

        for i in range(1, len(rows) - 1):
            before, middle, after = rows[i-1:i+2]
            if (before[0], middle[0], after[0]) != ('response', 'route', 'response'):
                continue
            start, stop = middle[1], after[1]
            if stop - start > 30000:
                continue
            cases.append((key, start, stop - start, middle[2]))
            x = turn(max(start - 10000, before[1]), start)
            y = turn(start, stop)
            z = turn(stop, min(stop + 10000, rows[i+2][1]) if i+2 < len(rows) else stop + 10000)
            if x*y < 0 and y*z < 0 and min(abs(x), abs(y), abs(z)) >= 10:
                reversals.append((key, start))
    return dict(run=path.name, radio=audit_radio(path), smoke=audit_plumes(path), states=counts, pilots=len(members), interruptions=len(cases),
                recommit_within_10s=sum(rapid_returns.values()), rejoin_reasons=rapid_returns,
                recommit_tasks=return_tasks, orders_under_pilot_control=orders_under_pilot_control,
                under_10s=sum(row[2] <= 10000 for row in cases),
                reasons=Counter(row[3] for row in cases), double_turns=reversals)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs', nargs='+', type=Path)
    parser.add_argument('--baseline', type=Path, help='Compare a single shadow recording with its original')
    args = parser.parse_args()
    if args.baseline:
        if len(args.logs) != 1:
            parser.error('Supply one shadow recording per baseline.')
        verify_shadow(args.baseline, args.logs[0])
    for recording in args.logs:
        print(json.dumps(audit(recording)))
