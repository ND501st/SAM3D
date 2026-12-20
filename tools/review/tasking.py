"""Compare recorded campaign pacing. Count each package by its first actual flight."""
import argparse
from collections import Counter
import json
from pathlib import Path


def measure(path):
    plans, starts, roles, shapes = {}, {}, {}, {}
    cap, flights, orders = Counter(), Counter(), Counter()
    photos, losses, end = [], Counter(), None
    activity = {}
    with path.open(encoding="utf-8") as rows:
        for row in rows:
            if row.startswith('["s",') and '"raid/' in row:
                v = json.loads(row)
                if v[2].startswith('raid/') and v[2].count('/') == 2 and roles.get(v[2]) != 'missile' and v[6] in ('Airborne', 'Aborted', 'Exited', 'Lost'):
                    pair = activity.setdefault(v[2], [v[1], v[1]])
                    pair[0] = min(pair[0], v[1])
                    pair[1] = max(pair[1], v[1])
                continue
            if not row.startswith(('["e",', '["n",', '["end",')):
                continue
            v = json.loads(row)
            if v[0] == 'end':
                end = v[1]
            elif v[0] == 'n':
                roles[v[1]] = v[5]
            elif v[2] == 'plans':
                plans[v[3]] = v[5]
            elif v[2] == 'kills' and v[4].startswith('Aircraft lost'):
                losses[v[4].split(' · ')[-1]] += 1
            elif v[2] == 'sorties':
                if v[4].startswith('CAP · Takeoff'):
                    cap[next((k for k in ('Reported activity', 'Coverage gap', 'Alert pair') if k in v[5]), 'Routine')] += 1
                if v[6].startswith('raid/') and v[6].count('/') == 1 and ' × ' in v[4]:
                    group = v[6]
                    starts[group] = min(starts.get(group, v[1]), v[1])
                    role = roles.get(v[3], '?')
                    flights[role] += 1
                    shapes.setdefault(group, []).append((role, v[4].split(' · ')[-1]))
                    if role == 'recce':
                        photos.append(v[1])
    if end is None:
        raise ValueError('Recording is incomplete')
    for group in starts:
        note = plans.get(group, '')
        orders[next((s for s in ('Independent task', 'Diversion', 'Collection window', 'Small detachment',
                                 'Coordinated wave') if s in note), 'Other')] += 1
    times = sorted(starts.values())
    photos.sort()
    bins = Counter(t // 1800000 for t in times)
    peak = max((sum(t <= other < t + 1800000 for other in times) for t in times), default=0)
    gaps = [b - a for a, b in zip([0] + times, times + [end])]
    covered = last = quiet = 0
    for first, stop in sorted(activity.values()):
        quiet = max(quiet, first - last)
        covered += max(0, stop - max(last, first))
        last = max(last, stop)
    quiet = max(quiet, end - last)
    return dict(air_activity_minutes=round(covered/60000), longest_quiet_minutes=round(quiet/60000), recording=path.name, started=len(times), active_half_hours=len(bins),
                max_starts_30min=peak, longest_gap_minutes=round(max(gaps)/60000, 1),
                distinct_compositions=len({tuple(sorted(shape)) for shape in shapes.values()}),
                starts_minutes=[round(t/60000) for t in times], recce_minutes=[round(t/60000) for t in photos],
                tasks=orders, flights=flights, cap_aircraft=cap, aircraft_losses=losses)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('recordings', type=Path, nargs='+')
    for recording in parser.parse_args().recordings:
        print(json.dumps(measure(recording)))
