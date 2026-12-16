"""Check live weather on the moving-camera run, including thunder timing."""
import argparse
import csv
import math
from pathlib import Path
import re
from statistics import median

ROOT = Path(__file__).resolve().parents[2]


def check(tag):
    assert re.fullmatch(r'[A-Za-z0-9_-]+', tag)
    log = (ROOT/'build/sky'/tag/'drive.log').read_text(encoding='utf8', errors='replace')
    assert 'Foliage travel complete (1 routes)' in log
    assert '0 stale placements' in log and 'Weather thunderstorm' in log
    assert not re.search('fatal error:|ensure condition failed|failed to compile material', log, re.I)
    rates = re.findall(r'Storm precipitation sheltered=0 quads=1152 rate=([.0-9]+)', log)
    assert any(float(rate) > 0.08 for rate in rates), 'No live rain'
    events = re.findall(r'Storm event slot=(\d+) range=(\d+)m delay=([.0-9]+)s flash=(\d)', log)
    echoes = re.findall(r'Storm thunder at ([.0-9]+) s, range (\d+) m, due ([.0-9]+)', log)
    assert events and echoes, 'No live thunder'
    for _, distance, delay, _ in events:
        assert abs(math.hypot(int(distance), 300.) / 343. - float(delay)) < .007
    late = [float(actual) - float(due) for actual, _, due in echoes]
    assert min(late) >= -.001 and max(late) < .5
    print(f'{len(events)} strikes, {len(echoes)} thunder starts, max lateness {max(late)*1000:.0f} ms')
    files = list((ROOT/'out'/tag/'drive').glob('*.csv'))
    assert len(files) == 1
    with files[0].open(encoding='utf-8-sig') as stream:
        rows = [{key: float(value) for key, value in rec.items()} for rec in csv.DictReader(stream)]
    assert len(rows) > 100 and rows[-1]['elapsed_s'] >= 74.99
    distance = sum(math.hypot(b['east_m']-a['east_m'], b['north_m']-a['north_m']) for a,b in zip(rows,rows[1:]))
    print(f'{len(rows)} frames, {distance:.0f} m, {len(rows)/rows[-1]["elapsed_s"]:.1f} fps')
    for field in ['wall_ms', 'gpu_ms', 'game_ms', 'render_ms']:
        data = sorted(r[field] for r in rows)
        print(field, 'median / p95 / p99 / max', *(round(v, 2) for v in (
            median(data), data[int(.95*len(data))], data[int(.99*len(data))], data[-1])))
    print('Frames over 50 ms', sum(r['wall_ms'] > 50. for r in rows))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tag', default='front')
    check(parser.parse_args().tag)
