"""Make a portable, offline viewer. Optionally bundle one or more recordings."""
import argparse
import base64
import gzip
import json
import os
import re
import shutil
import subprocess
import tempfile
import webbrowser
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


def range_catalog():
    """Map references for v1 files made before the recorder carried unit ranges."""
    def data(name):
        return json.loads((ROOT / 'data' / name).read_text(encoding='utf-8-sig'))

    osa = data('gameplay/osa_ak.json')
    radars = {r['id']: r['max_range_m']['value'] for r in data('command/regiment_radars.json')['radars']}
    sites, systems = {}, {}
    for file in ['theatre_pannonia', 'theatre_pannonia_nation', 'theatre_pannonia_supply']:
        for o in data('air_war/' + file + '.json')['objects']:
            if o.get('decoy'):
                continue
            defence = o.get('defence', {})
            system = defence.get('system') or o.get('regiment_radar')
            if not system:
                continue
            radius = round(defence.get('radius_km', 0) * 1000)
            sites[o['id']] = [o['name'], o['kind'], system, radius]
            systems.setdefault(system, set()).add(radius)
    # An assessed contact may use its reported type but never the actual object's radius.
    nominal = {k: next(iter(values)) for k, values in systems.items() if len(values) == 1}
    scenarios = {}
    for path in sorted((ROOT / 'data/scenarios').glob('*.json')):
        scene = data(path.relative_to(ROOT / 'data'))
        if 'scenario_id' not in scene:
            continue
        battery = scene.get('battery', {})
        own = scene.get('own_unit', {}).get('tuning') == 'gameplay/osa_ak.json'
        ids = []
        if own and 'own' in battery:
            ids.append(battery['own']['id'])
        if own or battery.get('launchers', {}).get('tuning') == 'gameplay/osa_ak.json':
            ids.extend(v['id'] for v in battery.get('vehicles', []) if v.get('kind') == 'launcher')
        guns = {n['id']: [n['system'], round(n['radius_km'] * 1000)]
                for n in scene.get('neighbours', []) if n.get('radius_km') and n.get('system')}
        speakers = {f"{v['flight']} {v['slot']}": v['id'] for v in scene.get('targets', [])
                    if v.get('flight') and v.get('slot')}
        if own or ids or guns or speakers:
            scenarios[scene['scenario_id']] = dict(own=own, launchers=ids, guns=guns, speakers=speakers)
    roster = {}
    for unit in data('command/oob_pannonia.json')['units']:
        for site in unit.get('objects', []):
            if site in sites and unit.get('equipment'):
                roster[site] = unit['equipment']
    guided = [w['id'] for w in data('air_war/weapons.json')['weapons'] if w['kind'] in ('missile', 'atgm')]
    receiver_names = {'pact_spo10_class_rwr': 'SPO-10', 'pact_spo15l_class_rwr': 'SPO-15L',
                      'nato_alr46_class_rwr': 'ALR-46/69 class'}
    warning_arcs = {receiver_names.get(item['em_esm'], item['name']):
                    45 if item['bearing'] == 'quadrant' else item.get('bearing_sigma_deg', 10)
                    for item in data('air_war/sensors.json')['rwr_sets']}
    # Legacy recordings only. New motion rows include the simulated tank size.
    tanks = {a['id']: 1000 if a.get('helicopter') else 8500 if a.get('radius_km', 0) > 1000 else 3500
             for side in ('nato', 'warsaw_pact', 'neutral', 'rebels')
             for a in data('air_war/faction_' + side + '.json')['aircraft']
             if not a.get('missile') and not a.get('drone')}
    # UI labels describe the simulated coverage only. A partial band never
    # grants coverage of the rest of it. Exact gates stay in the simulator.
    band_edges = [('VHF', .03, .3), ('UHF', .3, 1), ('L', 1, 2), ('S', 2, 4),
                  ('C', 4, 8), ('X', 8, 12), ('Ku', 12, 18), ('K', 18, 27)]
    arm_bands = {}
    for group in data('em/nato_1985.json')['arms']:
        for item in [group, *group.get('seeker_variants', [])]:
            low = item['freq_min_hz']['value'] / 1e9
            high = item['freq_max_hz']['value'] / 1e9
            arm_bands[item['id']] = [name + ('*' if low > a or high < b else '')
                                     for name, a, b in band_edges if low < b and high > a]
    return dict(armBands=arm_bands, tanks=tanks, warningArcs=warning_arcs, sites=sites, scenarios=scenarios, nominal=nominal, radars=radars, roster=roster, guided=guided,
                osa=[osa['system_id'], osa['zone']['max_range_m'], osa['search']['detection_m']])


def geography():
    country = json.loads((ROOT / 'data/maps/pannonia.json').read_text(encoding='utf-8'))

    def points(shape):
        return [round(coord * 1000) for p in shape['points'] for coord in p]

    # Map symbols describe the deck geometry only. Traffic and damage
    # come from observed states. Match the road graph's shared bridge radius.
    import math
    decks = []
    rivers = [pair for river in country['rivers'] for pair in zip(river['points'], river['points'][1:])]
    for road in country['roads']:
        for (x, y), (x1, y1) in zip(road['points'], road['points'][1:]):
            dx, dy = x1 - x, y1 - y
            left, right = sorted((x, x1))
            bottom, top = sorted((y, y1))
            for (a, b), (a1, b1) in rivers:
                if (a < left and a1 < left or a > right and a1 > right or
                        b < bottom and b1 < bottom or b > top and b1 > top):
                    continue
                rx, ry = a1 - a, b1 - b
                det = dx * ry - dy * rx
                if abs(det) < 1e-12:
                    continue
                t = ((a-x)*ry - (b-y)*rx) / det
                u = ((a-x)*dy - (b-y)*dx) / det
                if 0 <= t <= 1 and 0 <= u <= 1:
                    e, n = round((x + t*dx)*1000), round((y + t*dy)*1000)
                    if all(math.hypot(e-i, n-j) > 30 for i, j, _ in decks):
                        decks.append((e, n, math.atan2(dy, dx)))

    # A troops site and its regiment represent the same body on the ground.
    # Older chapters start the former at its scenario anchor until the first tick.
    order = json.loads((ROOT / 'data/command/oob_pannonia.json').read_text(encoding='utf-8-sig'))
    tracks = {site: f"reg/{unit['parent']}/{unit['id']}" for unit in order['units']
              if unit['service'] == 'ground_forces' and unit['kind'] == 'regiment' and unit.get('parent')
              for site in unit.get('objects', [])}
    return dict(ranges=range_catalog(), troopTracks=tracks, land=points(country['outline']), decks=decks,
                riverWidths=[r['width_m'] for r in country['rivers']],
                borders={s['neighbour']: points(s) for s in country['borders']},
                ridges=[[points(s), s['half_width_km'] * 1000] for s in country['terrain']['ridges']],
                towns=[[s['east_km'] * 1000, s['north_km'] * 1000, s['name'], s.get('population', 0), s['radius_km'] * 1000]
                       for s in country['settlements']],
                **{key: [points(s) for s in country[key]]
                   for key in ['regions', 'rivers', 'railways', 'pipelines', 'roads', 'forests', 'lakes']})


def embed(data):
    return json.dumps(data, separators=(',', ':')).replace('<', r'\u003c')


def compressed(path, exporter):
    if path.suffix.lower() == '.json':
        # The local CLI replays the save with its recorded rules. Keep the user's save untouched.
        name = 'review_export.exe' if os.name == 'nt' else 'review_export'
        local = ROOT / 'build/core' / name
        exe = exporter or (local if local.is_file() else shutil.which(name))
        if not exe:
            raise SystemExit('Build review_export or specify its path with --exporter to open campaign saves.')
        with tempfile.TemporaryDirectory() as folder:
            trace = Path(folder) / 'save.samlog'
            subprocess.run([exe, ROOT / 'data', 'save', path, trace], check=True)
            return compressed(trace, None)
    raw = path.read_bytes()
    if path.suffix.lower() == '.gz':
        return raw
    if not raw.startswith(b'["m",1,'):
        raise SystemExit(f'{path} is not a v1 recording')
    return gzip.compress(raw, compresslevel=6, mtime=0)


def week_chapters(folder):
    """Read only the expected local day files. Each carries one gzip stream."""
    chapters = []
    for side in ('nato', 'warsaw_pact'):
        index = folder / 'days' / (side + '.json')
        if not index.is_file():
            continue
        entries = json.loads(index.read_text(encoding='utf8'))
        if len(entries) != 7:
            raise ValueError(f'Expected seven chapters in {index}')
        for day, (label, item) in enumerate(entries, 1):
            path = f'days/{side}-{day}.js'
            if item['file'] != path or not re.fullmatch('[0-9a-f]{8}', item['crc']):
                raise ValueError(f'Invalid day {day} in {index}')
            if not (folder / path).is_file():
                raise FileNotFoundError(folder / path)
            chapters.append([label, dict(file=path, crc=item['crc'])])
    if not chapters:
        raise ValueError('Missing chapter manifests in the days folder beside the output')
    return chapters


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs', nargs='*', type=Path)
    parser.add_argument('-o', '--output', default=ROOT / 'build/review/Pannonia Review.html', type=Path)
    parser.add_argument('--exporter', type=Path, help='Path to review_export for campaign saves')
    parser.add_argument('--open', action='store_true', help='Open a separate viewer in the default browser')
    parser.add_argument('--week', action='store_true', help='Use the local days folder beside the output')
    parser.add_argument('--week-folder', help='Named subfolder for a new recording beside an archived week')
    args = parser.parse_args()
    if args.week and (args.logs or args.open):
        parser.error('Use --week with -o only')
    if args.open:
        if not args.logs and args.output.is_file():
            webbrowser.open(args.output.resolve().as_uri())
            return
        args.output = args.output.with_name('Opened review.html')
    if args.output.suffix.lower() != '.html' or args.output.resolve() in [p.resolve() for p in args.logs]:
        parser.error('Choose a separate .html output')
    if args.week_folder and (not args.week or not re.fullmatch(r'[a-zA-Z0-9_-]+', args.week_folder)):
        parser.error('Use --week-folder with --week and a single folder name')
    bundle = week_chapters(args.output.parent / (args.week_folder or '')) if args.week else []
    if args.week_folder:
        for _, item in bundle:
            item['file'] = args.week_folder + '/' + item['file']
    for path in args.logs:
        data = compressed(path, args.exporter)
        label = path.stem.replace('_', ' ')
        bundle.append([label, base64.b64encode(data).decode('ascii')])
    page = (HERE / 'index.html').read_text(encoding='utf-8')
    page = page.replace('/*STYLE*/', (HERE / 'review.css').read_text(encoding='utf-8'))
    app = (HERE / 'review.js').read_text(encoding='utf-8')
    for component in ('awareness', 'sensors', 'aircraft', 'missiles', 'viewcode'):
        app = app.replace(f'/*{component.upper()}*/', (HERE / f'{component}.js').read_text(encoding='utf-8'))
    page = page.replace('/*APP*/', app)
    # A published week may include a checked, offline release index. Do
    # not advertise a file in standalone viewers or unindexed bundles.
    if args.week and (args.output.parent / (args.week_folder or '') / 'ARM releases.html').is_file():
        prefix = args.week_folder + '/' if args.week_folder else ''
        index = (f'<p><a class="armIndex" id="armIndex" href="{prefix}ARM%20releases.html" '
                 'target="_blank" rel="noopener">Browse ARM releases ↗</a> '
                 'Select a launch time to inspect the aircraft and its pinned emitter.</p>')
        page = page.replace('<h2>Reading a replay</h2>', '<h2>Reading a replay</h2>' + index)
    page = page.replace('/*MAP*/null', embed(geography())).replace('/*LOGS*/[]', embed(bundle))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(page, encoding='utf-8')
    print(args.output)
    if args.open:
        webbrowser.open(args.output.resolve().as_uri())


if __name__ == '__main__':
    main()
