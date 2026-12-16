"""Build an offline visual study from engine captures and independent native samples."""
import argparse
import csv
import json
import math
from pathlib import Path
import re
from statistics import median

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'out'
BUILD = ROOT / 'build/sky'
MODES = {'storm': 'thunderstorm', 'fair': 'fair_cumulus', 'lean': 'thunderstorm'}
MINUTES = [351, 385, 570, 840, 921, 960, 1002, 1023, 1050, 1101]
FIELDS = ('temperature_c', 'dewpoint_c', 'humidity_pct', 'visibility_km',
          'cloud_pct', 'rain_mmh', 'road_pct', 'soil_pct', 'road_pace', 'track_pace', 'walk_pace', 'sun_deg')


def sample_day():
    rows = {}
    with (BUILD/'day.csv').open(encoding='utf8') as stream:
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


def capture(tag, mode, day):
    path = BUILD / tag / (mode+'.log')
    log = path.read_text(encoding='utf8', errors='replace')
    assert '0 stale placements' in log and 'Map shots: done' in log
    assert not re.search('failed to compile material|ensure condition failed|fatal error:|virtual shadow map.*overflow', log, re.I)
    layouts = re.findall(r'Sky layout scale ([.0-9]+), cloud bias ([-.0-9]+)', log)
    assert len(layouts) >= len(MINUTES) and len({bias for _, bias in layouts}) > 1, mode
    assert all(float(scale) == (48. if mode == 'fair' else 128.) for scale, _ in layouts), mode
    observations = {}
    for line in log.splitlines():
        if 'Weather ' + MODES[mode] + ' hour=' not in line:
            continue
        values = {k:float(v) for k,v in re.findall(r'([a-z]+)=([-0-9.]+)',line)}
        minute = round(values['hour']*60)
        if minute not in MINUTES:
            continue
        assert values['volume'] == (mode != 'lean')
        for label, key, factor in [('air','temperature_c',1), ('dewpoint','dewpoint_c',1),
                                    ('rh','humidity_pct',1), ('vis','visibility_km',1),
                                    ('rain','rain_mmh',1), ('cloud','cloud_pct',100),
                                    ('road','road_pct',100), ('soil','soil_pct',100)]:
            assert abs(values[label]*factor-day[minute][key]) < .075, (mode,minute,label,values[label],day[minute][key])
        observations[minute] = values
    assert set(observations) == set(MINUTES), (mode, observations.keys())
    records = []
    for t in MINUTES:
        for view in ['road','valley']:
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
                                **day[t], **{k:v for k,v in cost.items() if k!='view'}))
    print(mode, len(records), 'frames', *(f"{key} {median(row[key] for row in records):.2f}" for key in ['gpu_ms','game_ms','render_ms']))
    return records


def build(tag):
    assert re.fullmatch(r'[A-Za-z0-9_-]+',tag)
    day = sample_day()
    records = [row for mode, preset in MODES.items() for row in capture(tag, mode, day[preset])]
    with (OUT/'Pannonia-Weather.csv').open('w', newline='', encoding='utf8') as stream:
        writer = csv.DictWriter(stream, fieldnames=records[0].keys())
        writer.writeheader()
        writer.writerows(records)
    # Five-minute chart samples, plus all camera instants. Keep full native output nearby.
    curves = {key: [dict(minute=t, **rows[t]) for t in sorted(set(range(0,1440,5)) | set(MINUTES))]
              for key, rows in day.items() if key in MODES.values()}
    doc = Path(__file__).with_name('review.html').read_text(encoding='utf8')
    payload = dict(records=records, curves=curves, profiles=MODES, minutes=MINUTES)
    (OUT/'Pannonia-Weather.html').write_text(doc.replace('__STUDY__',json.dumps(payload, separators=(',',':'))), encoding='utf8')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tag',default='weather')
    build(parser.parse_args().tag)
