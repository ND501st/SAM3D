"""Check live weather on the moving-camera run, including thunder timing."""
import argparse
import csv
import math
from datetime import datetime
from pathlib import Path
import re
from statistics import median

ROOT = Path(__file__).resolve().parents[2]


def read_frames(tag):
    assert re.fullmatch(r'[A-Za-z0-9_-]+', tag)
    files = list((ROOT/'out'/tag/'drive').glob('*.csv'))
    assert len(files) == 1
    with files[0].open(encoding='utf-8-sig') as stream:
        return [{key: float(value) for key, value in rec.items()} for rec in csv.DictReader(stream)]


def compare(rows, baseline):
    old = max(read_frames(baseline), key=lambda r:r['wall_ms'])
    def close(r):
        return math.hypot(r['east_m']-old['east_m'], r['north_m']-old['north_m']) <= 20.
    window = [r for r in rows if close(r)]
    assert window, 'Route missed previous peak'
    print(f"Within 20 m of {baseline} peak ({old['east_m']:.0f}, {old['north_m']:.0f})",
          f"previous {old['wall_ms']:.2f} ms, now {max(r['wall_ms'] for r in window):.2f} ms")


def check(tag, baseline=None):
    assert re.fullmatch(r'[A-Za-z0-9_-]+', tag)
    log = (ROOT/'build/sky'/tag/'drive.log').read_text(encoding='utf8', errors='replace')
    assert 'Foliage travel complete (1 routes)' in log
    assert '0 stale placements' in log and 'Weather thunderstorm' in log
    assert not re.search('fatal error:|ensure condition failed|failed to compile material', log, re.I)
    incremental = bool(re.search(r'-ExecCmds="?gc\.AllowIncrementalReachability', log))
    if incremental:
        for name, expected in [('AllowIncrementalReachability', '1'), ('AllowIncrementalGather', '1'),
                               ('IncrementalReachabilityTimeLimit', '0.002')]:
            assert f'gc.{name} = "{expected}"' in log, f'Unconfirmed incremental GC setting {name}'
        print('Confirmed incremental collection settings')
    if '-EnableSound' in log:
        assert 'Weather audio enabled=1' in log, 'Weather audio disabled'
        if 'recordings=' in log and '-SimSyntheticWeather' not in log:
            assert 'Weather audio enabled=1 recordings=7/7' in log, 'Incomplete field recording library'
            takes = re.findall(r'Weather thunder source=(\S+) frames=(\d+)', log)
            assert takes and all(name.endswith('.wav') and int(size) > 5 * 24000
                                 for name, size in takes), ('Expected recorded thunder', takes)
            print('Recorded thunder scheduled', takes)
        mix = [tuple(map(float, item)) for item in re.findall(
            r'Weather mix t=([.0-9]+) voices=([0-9]+) blocks=([0-9]+).*?cpu=([.0-9]+)ms', log)]
        assert len(mix) >= 12 and max(v[1] for v in mix) >= 3
        assert mix[-1][2] > 100 and mix[-1][2] > mix[-3][2], 'Mixer is not consuming weather'
        print('Live audio', int(mix[-1][2]), 'callbacks, peak voices', int(max(v[1] for v in mix)),
              'sampled control median ms', round(median(v[3] for v in mix[1:]), 3))
        assert 'Storm missed late echo' not in log
        drains = list(map(int, re.findall(r'Weather thunder drain remaining=(-?\d+)', log)))
        assert drains and all(v == 0 for v in drains), ('Thunder buffers', drains)
        print('Fully drained thunder buffers', len(drains))
        spray = list(map(float, re.findall(r'spray=([0-9.]+)', log)))
        assert spray and max(spray) > 0., 'No wet road spray'
        print('Peak wet spray gain', max(spray))
    drawn = [int(v) for v in re.findall(r'Storm precipitation sheltered=0 .*?drawn=(\d+)', log)]
    if drawn:
        assert max(drawn) <= 1152 and max(drawn) > 0
        print('Rain quads min / median / max', min(drawn), median(drawn), max(drawn))
    rates = re.findall(r'Storm precipitation sheltered=0 quads=1152 rate=([.0-9]+)', log)
    assert any(float(rate) > 0.08 for rate in rates), 'No live rain'
    print('Outdoor rain min / max (mm/h)', min(map(float, rates)), max(map(float, rates)))
    events = re.findall(r'Storm event slot=(\d+) range=(\d+)m delay=([.0-9]+)s flash=(\d)', log)
    echoes = re.findall(r'Storm thunder at ([.0-9]+) s, range (\d+) m, due ([.0-9]+)', log)
    assert events and echoes, 'No live thunder'
    for _, distance, delay, _ in events:
        assert abs(math.hypot(int(distance), 300.) / 343. - float(delay)) < .007
    late = [float(actual) - float(due) for actual, _, due in echoes]
    assert min(late) >= -.001 and max(late) < .5
    print(f'{len(events)} strikes, {len(echoes)} thunder starts, max lateness {max(late)*1000:.0f} ms')
    rows = read_frames(tag)
    duration = re.search(r'-SimDriveSeconds=(\d+)', log)
    assert len(rows) > 100 and rows[-1]['elapsed_s'] >= (int(duration[1]) if duration else 75) - .01
    uploads = [b for a,b in zip(rows,rows[1:]) if a['upload'] != b['upload']]
    if uploads:
        print(len(uploads), 'vegetation swaps, median / max ms',
              round(median(r['swap_ms'] for r in uploads),3), max(r['swap_ms'] for r in uploads))
    distance = sum(math.hypot(b['east_m']-a['east_m'], b['north_m']-a['north_m']) for a,b in zip(rows,rows[1:]))
    print(f'{len(rows)} frames, {distance:.0f} m, {len(rows)/rows[-1]["elapsed_s"]:.1f} fps')
    for field in ['wall_ms', 'gpu_ms', 'game_ms', 'render_ms']:
        data = sorted(r[field] for r in rows)
        print(field, 'median / p95 / p99 / max', *(round(v, 2) for v in (
            median(data), data[int(.95*len(data))], data[int(.99*len(data))], data[-1])))
    print('Frames over 33.33 ms', sum(r['wall_ms'] > 1000./30. for r in rows))
    print('Frames over 50 ms', sum(r['wall_ms'] > 50. for r in rows))

    if baseline:
        compare(rows, baseline)
    # Anchor to the recorded completion frame. The log write follows CSV
    # output, so event offsets near a stutter are approximate.
    times = [(datetime.strptime(line[1:24], '%Y.%m.%d-%H.%M.%S:%f'), line)
             for line in log.splitlines() if line.startswith('[20') and
             any(k in line for k in ['Foliage travel recorded ', 'LogGarbage', 'Rain grid time=', 'Storm thunder at ',
                 'Waiting for static meshes', 'Audio Buffer Underrun'])]
    end = next(dt for dt,line in times if 'Foliage travel recorded ' in line)
    live = [(rows[-1]['elapsed_s'] + (dt-end).total_seconds(),line) for dt,line in times]
    during = [(sec,line) for sec,line in live if 0. <= sec <= rows[-1]['elapsed_s']]
    updates = [line for sec,line in during if 'Rain grid time=' in line]
    peak_start = max(r['wall_ms'] for r in rows if r['elapsed_s'] <= 2.)
    stalls = [(round(sec,3),line.split('(')[-1].split(')')[0]) for sec,line in during
              if 'Waiting for static meshes' in line]
    print('First two seconds max ms', peak_start, 'mesh waits on route', stalls)
    print('Mixer underruns on route', sum('Audio Buffer Underrun' in line for _,line in during),
          'cache space warnings in run', log.count('Insufficient Storage (507)'))
    if 'Rain grid time=' in log:
        assert len(updates) >= 7, 'Grid stopped refreshing'
        for name in ('worker', 'publish'):
            costs = [float(re.search(name+r'=([.0-9]+)ms', line)[1]) for line in updates]
            print(f'{len(costs)} field updates, {name} median / max {median(costs):.3f} / {max(costs):.3f} ms')
    worst = max(rows, key=lambda r:r['wall_ms'])
    print(f"Longest frame at {worst['elapsed_s']:.3f} s, game {worst['game_ms']:.2f} ms, GPU {worst['gpu_ms']:.2f} ms")
    if incremental:
        assert any(0. <= sec <= rows[-1]['elapsed_s'] and 'ms for Incremental GC' in line
                   for sec,line in live), 'No completed incremental collection during drive'
    for sec,line in during:
        gc = re.search(r'LogGarbage: ([0-9.]+) ms for (?:Incremental )?GC ', line)
        if gc and 0. <= sec <= rows[-1]['elapsed_s']:
            nearby = max(r['wall_ms'] for r in rows if abs(r['elapsed_s']-sec) < .25)
            print(f'At ~{sec:.3f} s GC took {gc[1]} ms, peak frame within 250 ms was {nearby:.2f} ms')
    for key, label in [('LogGarbage:', 'GC'), ('Rain grid time=', 'grid publication'),
                       ('Storm thunder at ', 'thunder cue')]:
        event = min(((abs(sec-worst['elapsed_s']),sec) for sec,line in live
                     if key in line and 0. <= sec <= rows[-1]['elapsed_s']), default=None)
        if event:
            print(f"Closest {label} at ~{event[1]:.3f} s (about {event[0]*1000:.0f} ms from peak)")


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tag', default='front')
    parser.add_argument('--compare', help='Check the same 40 m segment as the worst frame on an earlier drive')
    args = parser.parse_args()
    check(args.tag, args.compare)
