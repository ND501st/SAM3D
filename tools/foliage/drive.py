"""Audit long road captures and show the scatter, upload and frame costs together."""
import csv
from datetime import datetime
from html import escape
import math
import re
from statistics import median

from travel import read, summarize


def p95(values):
    values = sorted(values)
    return values[math.ceil(.95 * len(values)) - 1]


def analyse(rows, cached):
    stats = summarize(rows)
    updates = [b for a, b in zip(rows, rows[1:]) if b['upload'] > a['upload']]
    assert updates, 'No completed plant uploads'
    hits = sum(r['hits'] for r in updates)
    misses = sum(r['misses'] for r in updates)
    assert bool(hits) == cached and bool(misses) == cached, 'Wrong scatter mode'
    assert all(0 <= r['cache_bytes'] <= 16 * 1024**2 and r['scatter_ms'] >= r['recipe_ms'] >= 0 for r in rows)
    wall = [r['wall_ms'] for r in rows]
    on_swap = [r['wall_ms'] for r in updates]
    distance = sum(math.hypot(b['east_m'] - a['east_m'], b['north_m'] - a['north_m']) for a, b in zip(rows, rows[1:]))
    # A complete drive has a warm start and reaches the end of the declared strip.
    assert abs(distance - 16 * rows[-1]['elapsed_s']) < 6 + max(wall) * .032, distance
    stats.update(seconds=rows[-1]['elapsed_s'], metres=round(distance, 1),
                 reused_percent=round(100 * hits / max(hits + misses, 1), 1),
                 peak_cache_mib=round(max(r['cache_bytes'] for r in rows) / 1024**2, 2),
                 queue_p95_ms=p95(r['queue_ms'] for r in updates),
                 recipes_ms=median(r['recipe_ms'] for r in updates),
                 prepare_ms=median(r['scatter_ms'] - r['recipe_ms'] for r in updates),
                 worker_p95_ms=p95(r['scatter_ms'] for r in updates),
                 swap_p95_ms=p95(r['swap_ms'] for r in updates),
                 upload_frame_p95_ms=p95(on_swap),
                 lag_p95_m=p95(r['lag_m'] for r in rows), max_lag_m=max(r['lag_m'] for r in rows),
                 first_quarter_ms=median(wall[:len(wall)//4]), last_quarter_ms=median(wall[-len(wall)//4:]),
                 game_p95_ms=p95(r['game_ms'] for r in rows),
                 render_p95_ms=p95(r['render_ms'] for r in rows),
                 gpu_p95_ms=p95(r['gpu_ms'] for r in rows),
                 game_over_30hz=sum(r['game_ms'] > 1000/30 for r in rows),
                 stalls_on_upload=sum(t > 1000/30 for t in on_swap))
    return stats


def collection_frames(log, plot, rows):
    # Unreal's three-digit frame number wraps every 1000 frames. Match it
    # to the CSV's final tick, using UTC only to disambiguate those wraps.
    stamp = r'^\[([\d.\-:]+)\]\[ *(\d+)\]'
    def utc(text):
        return datetime.strptime(text, '%Y.%m.%d-%H.%M.%S:%f')
    end, frame = re.findall(stamp + r'LogSAM3D: Foliage travel recorded ' + re.escape(plot), log, re.M)[0]
    events = []
    for date, sequence in re.findall(stamp + r'LogGarbage: (?:Incrementally )?Collecting garbage', log, re.M):
        elapsed = rows[-1]['elapsed_s'] - (utc(end) - utc(date)).total_seconds()
        if not 0 <= elapsed <= rows[-1]['elapsed_s']:
            continue
        latest = len(rows) - 1 - (int(frame) - int(sequence)) % 1000
        candidates = range(latest, -1, -1000)
        index = min(candidates, key=lambda i: abs(rows[i]['elapsed_s'] - elapsed))
        assert abs(rows[index]['elapsed_s'] - elapsed) < .5, 'Collector and frame clocks disagree'
        events.append(index)
    assert events, 'No collector starts during measurement'
    return events


def envelope(rows, ceiling, colour, events):
    # Keep every hitch, even when many frames fall into a single horizontal pixel.
    bins = [[] for _ in range(480)]
    for r in rows:
        bins[min(479, int(480*r['elapsed_s']/rows[-1]['elapsed_s']))].append(r['wall_ms'])
    def points(fn):
        return ' '.join(f'{i},{96-92*fn(bucket)/ceiling:.2f}' for i,bucket in enumerate(bins) if bucket)
    y = 96-92*(1000/60)/ceiling
    ticks = ''.join(f'<path d="M{480*rows[i]["elapsed_s"]/rows[-1]["elapsed_s"]:.2f} 2v96" '
                    f'stroke="#735b94" opacity=".7"/>' for i in events)
    return (f'<svg viewBox="0 0 480 100" role="img" aria-label="Frame times, peak and median">'
            f'{ticks}<path d="M0 {y}H480" stroke="#918978" stroke-dasharray="4 3"/>'
            f'<polyline points="{points(max)}" fill="none" stroke="{colour}" opacity=".4"/>'
            f'<polyline points="{points(median)}" fill="none" stroke="{colour}" stroke-width="1.4"/></svg>')


def game_log(out, folder):
    assert re.fullmatch(r'[A-Za-z0-9_-]+', folder)
    log = (out.parent/'build/grove'/(folder+'-game.log')).read_text(encoding='utf8',errors='replace')
    assert 'Foliage travel complete' in log and '0 stale placements' in log
    assert 'failed to compile material' not in log.lower() and 'ensure condition failed' not in log.lower()
    return log


def routes(out, folder):
    log = game_log(out, folder)
    paths = {plot:(road,float(start),float(length)) for plot,road,start,length in
             re.findall(r'Foliage road (\w+) on (\S+) from ([.\d]+) m for ([.\d]+) m', log)}
    assert paths and set(paths) == {p.stem for p in (out/'foliage'/folder).glob('*.csv')}
    return paths


def compare(out, folders, names, body, records, collection=False):
    first, second = (routes(out, folder) for folder in folders)
    assert first == second, 'Route, station or length changed'
    for plot, (road, start, length) in first.items():
        paths = [out/'foliage'/folder/(plot+'.csv') for folder in folders]
        runs = [read(p) for p in paths]
        assert all(length <= 16*rows[-1]['elapsed_s'] <= length+16 for rows in runs)
        assert math.dist(*[(r[0]['east_m'],r[0]['north_m']) for r in runs]) < 5
        scale = 10 * math.ceil(max(34, max(r['wall_ms'] for rows in runs for r in rows))/10)
        title = escape(names[plot.removesuffix('_eye')])
        body.append(f'<h3>{title}</h3><small>Road {escape(road)} · from {start/1000:.2f} km for {length/1000:.2f} km · scale 0–{scale} ms</small><div>')
        for i, (path, rows) in enumerate(zip(paths, runs)):
            stats = analyse(rows, collection or bool(i))
            label = ('Rebuild every cell', 'Reuse nearby cells')[i]
            events = []
            note = ''
            high = []
            if collection:
                label = ('Project defaults', 'Incremental collection trial')[i]
                log = game_log(out, folders[i])
                # Check the actual engine replies, independent of the startup arguments.
                for switch in ('gc.AllowIncrementalReachability', 'gc.AllowIncrementalGather'):
                    assert (f'{switch} = "1"' in log) == bool(i), switch
                if i:
                    assert 'gc.IncrementalReachabilityTimeLimit = "0.002"' in log
                events = collection_frames(log, plot, rows)
                # The travel tick sees the elapsed cost after the engine phase.
                high = [max(row['wall_ms'] for row in rows[j:j+3]) for j in events]
                peaks = ' · '.join(f'{x:.1f}' for x in high)
                note = f'<p>At collection starts &nbsp; {peaks} ms</p>'
            records.append(dict(plot=plot, road=road, start_m=start, run=folders[i],
                                collection_starts_s=' '.join(f"{rows[j]['elapsed_s']:.2f}" for j in events),
                                collection_peak_ms=' '.join(f"{x:.3f}" for x in high), **stats))
            src = escape(path.relative_to(out).as_posix())
            body.append(f"""<article><strong>{label}</strong>
                {envelope(rows, scale, ('#945723','#265b47')[i], events)}{note}
                <p>{stats['frames']:,} frames · median {stats['median_ms']:.2f} ms · 95th {stats['p95_ms']:.2f} ms · peak {stats['worst_ms']:.2f} ms</p>
                <p>{stats['over_30hz']} frames above 33.3 ms · {stats['stalls_on_upload']} on upload frames</p>
                <p>Median for the first and last quarters &nbsp; {stats['first_quarter_ms']:.2f} → {stats['last_quarter_ms']:.2f} ms</p>
                <p>{stats['uploads']} uploads · median worker {stats['scatter_ms']:.1f} ms · swap {stats['swap_ms']:.2f} ms</p>
                <p>Cells reused {stats['reused_percent']:.1f}% · furthest from ring centre {stats['max_lag_m']:.1f} m</p>
                <a download href="{src}">Download frame data</a></article>""")
        body.append('</div>')


def drive_report(out, folders, names, name, collection=None):
    records = []
    filename = name+'-drives.csv'
    body = ['<section id="drives" class="june"><small class="caption">Long drives · 57.6 km/h</small>',
            '<p>A camera follows the road at driver height. Vehicle physics are excluded. The two sections '
            'were run with cell reuse disabled and enabled. Each graph shows median and peak '
            'frame times over the drive. The dashed line marks 16.7 ms. Each completed plant upload counts once. '
            f'<a download href="{escape(filename)}">Download the drive summary</a></p>']
    compare(out, folders, names, body, records)
    if collection:
        body.append('<h3>Periodic pauses</h3><p>Both passes below reuse plants. The second enables incremental '
                    'garbage collection for this process only. Both log collection events. These longer runs '
                    'show the same road section. Purple lines mark the start of each collection. '
                    'The numbers below each plot show the peak across the start frame and the next two frames.</p>')
        compare(out, collection, names, body, records, True)
    with (out/filename).open('w', encoding='utf8', newline='') as stream:
        writer = csv.DictWriter(stream, fieldnames=list(records[0]))
        writer.writeheader()
        writer.writerows(records)
    return ''.join(body)+'</section>'
