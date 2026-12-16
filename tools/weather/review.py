"""Build an offline visual study from engine captures and independent native samples."""
import argparse
import csv
import json
import math
import io
import subprocess
import wave
from functools import lru_cache
from pathlib import Path
import re
from statistics import median

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'out'
BUILD = ROOT / 'build/sky'
MODES = {'storm': 'thunderstorm', 'fair': 'fair_cumulus', 'lean': 'thunderstorm'}
MINUTES = [351, 385, 570, 840, 921, 942, 961, 988, 1003, 1023, 1050, 1101]
FIELDS = ('temperature_c', 'dewpoint_c', 'humidity_pct', 'visibility_km',
          'cloud_pct', 'rain_mmh', 'road_pct', 'soil_pct', 'road_pace', 'track_pace', 'walk_pace', 'sun_deg')


@lru_cache(maxsize=8)
def sample_day(coords):
    rows = {}
    cmd = [str(BUILD/'day.exe'), *coords]
    with io.StringIO(subprocess.check_output(cmd, text=True, cwd=ROOT)) as stream:
        for rec in csv.DictReader(stream):
            t = int(rec['minute'])
            day = rows.setdefault(rec['preset'], [])
            assert len(day) == t
            values = {field: float(rec[field]) for field in FIELDS}
            assert all(math.isfinite(x) for x in values.values())
            assert values['dewpoint_c'] <= values['temperature_c'] and 0 < values['humidity_pct'] <= 100
            day.append(values)
    assert set(MODES.values()) <= rows.keys() and all(len(v) == 1440 for v in rows.values())
    return rows


def capture(tag, mode, curves):
    path = BUILD / tag / (mode+'.log')
    log = path.read_text(encoding='utf8', errors='replace')
    assert '0 stale placements' in log and 'Map shots: done' in log
    assert not re.search('failed to compile material|ensure condition failed|fatal error:|virtual shadow map.*overflow', log, re.I)
    layouts = re.findall(r'Sky layout scale ([.0-9]+), cloud bias ([-.0-9]+)', log)
    assert len(layouts) >= len(MINUTES) and len({bias for _, bias in layouts}) > 1, mode
    assert all(float(scale) == (48. if mode == 'fair' else 128.) for scale, _ in layouts), mode
    if mode != 'fair':
        assert 'Storm precipitation sheltered=0 quads=' in log and 'Storm event slot=' in log
    observations = {}
    grid = None
    site = None
    values = None
    for line in log.splitlines():
        if 'Rain grid time=' in line:
            grid = {k:float(v) for k,v in re.findall(r'([a-z]+)=([-0-9.]+)',line)}
        if 'Storm site ' in line:
            site = tuple(line.split('Storm site ')[1].split())
        if 'Weather ' + MODES[mode] + ' hour=' in line and site:
            values = {k:float(v) for k,v in re.findall(r'([a-z]+)=([-0-9.]+)',line)}
        shot = re.search(r'Map shots: .*/(road|valley|hollow)_(\d\d)(\d\d)\.png', line.replace(chr(92),'/'))
        if not shot:
            continue
        view = shot[1]
        minute = 60 * int(shot[2]) + int(shot[3])
        assert round(values['hour']*60) == minute and minute in MINUTES
        assert values['volume'] == (mode != 'lean')
        if view != 'hollow':
            assert abs(float(site[0]) - (9336.77 if view == 'road' else 5000.)) < 2., site
        key = MODES[mode] + view
        day = sample_day(site)[MODES[mode]]
        curves[key] = [dict(minute=t, **day[t]) for t in sorted(set(range(0,1440,5)) | set(MINUTES))]
        for label, field, factor in [('air','temperature_c',1), ('dewpoint','dewpoint_c',1),
                                     ('rh','humidity_pct',1), ('vis','visibility_km',1),
                                     ('rain','rain_mmh',1), ('cloud','cloud_pct',100),
                                     ('road','road_pct',100), ('soil','soil_pct',100)]:
            assert abs(values[label]*factor-day[minute][field]) < .075, (mode,minute,label,values[label],day[minute][field])
        assert grid and grid['time'] == minute*60 and grid['bindings'] >= 2, (mode, view, minute, grid)
        assert grid['side'] == (21 if mode == 'lean' else 41)
        assert mode == 'storm' or grid['curtains'] == 0
        assert 0 <= grid['soil'] <= 1 and 0 <= grid['road'] <= 1
        observations[minute,view] = dict(
            day[minute], grid_side=int(grid['side']),
            grid_road_pct=round(100*grid['road'],1), grid_soil_pct=round(100*grid['soil'],1),
            grid_rain_mmh=grid['rain'], curtain_columns=int(grid['curtains']),
            grid_worker_ms=grid['worker'], grid_publish_ms=grid['publish'])
        grid = None
    assert len(observations) == 2 * len(MINUTES) + 2, (mode, observations.keys())
    records = []
    for t in MINUTES:
        for view in ['road','valley','hollow']:
            if view == 'hollow' and t not in (385,570):
                continue
            stem = f'{view}_{t//60:02d}{t%60:02d}'
            folder = OUT / tag / mode
            filename = folder/(stem+'.png')
            assert filename.exists() and (mode+'/'+filename.name) in log.replace(chr(92),'/')
            with filename.open('rb') as stream:
                header = stream.read(24)
                assert header.startswith(b'\x89PNG') and int.from_bytes(header[16:20],'big') == 1280 and int.from_bytes(header[20:24],'big') == 720
            cost = json.loads((folder/(stem+'.cost.json')).read_text(encoding='utf8'))
            assert cost['view'] == stem and cost['samples'] > 0 and cost['gpu_ms'] > 0
            records.append(dict(mode=mode, view=view, minute=t, src=filename.relative_to(OUT).as_posix(),
                                **observations[t, view], **{k:v for k,v in cost.items() if k!='view'}))
    wet = sum(row['curtain_columns'] > 0 for row in records)
    assert (wet > 0) == (mode == 'storm')
    print(mode, wet, 'curtain views', *(f"{k} {median(r[k] for r in records):.3f}" for k in ['grid_worker_ms','grid_publish_ms']))
    print(mode, len(records), 'frames', *(f"{key} {median(row[key] for row in records):.2f}" for key in ['gpu_ms','game_ms','render_ms']))
    return records


def build(tag):
    assert re.fullmatch(r'[A-Za-z0-9_-]+',tag)
    curves = {}
    records = [row for mode in MODES for row in capture(tag, mode, curves)]
    with (OUT/'Pannonia-Weather.csv').open('w', newline='', encoding='utf8') as stream:
        writer = csv.DictWriter(stream, fieldnames=records[0].keys())
        writer.writeheader()
        writer.writerows(records)
    with (BUILD/'field.csv').open() as source:
        grid = [list(map(int, row)) for row in csv.reader(source)]
    with (BUILD/'storage.csv').open() as source:
        storage = [list(map(int, row)) for row in csv.reader(source)]
    assert len(storage) == len(grid)
    for wet, rain in zip(storage, grid):
        assert len(wet) == 3363 and wet[0] == rain[0]
        assert min(wet[1:]) >= 0 and max(wet[1:]) <= 100
    assert any(max(row[1::2]) - min(row[1::2]) > 50 for row in storage)
    with (BUILD/'strikes.csv').open() as source:
        strikes = [list(map(float, row)) for row in csv.reader(source)]
    assert len(grid) == 73 and all(len(row) == 1682 for row in grid)
    with wave.open(str(OUT/'Pannonia-Thunder.wav'), 'wb') as audio:
        audio.setparams((1, 2, 24000, 0, 'NONE', ''))
        audio.writeframes((BUILD/'thunder.pcm').read_bytes())
    doc = Path(__file__).with_name('review.html').read_text(encoding='utf8')
    payload = dict(records=records, curves=curves, grid=grid, storage=storage, strikes=strikes, profiles=MODES, minutes=MINUTES)
    (OUT/'Pannonia-Weather.html').write_text(doc.replace('__STUDY__',json.dumps(payload, separators=(',',':'))), encoding='utf8')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tag',default='weather')
    build(parser.parse_args().tag)
