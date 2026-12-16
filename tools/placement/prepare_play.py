"""Stage the Pannonia player data and generated scenery into a new overlay directory.

Use a play-build checkout for --source and a matching generated map checkout for
--assets. Nothing is written to either source. Run the district checks first.
"""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import shutil
import wave

if __package__:
    from .fleet import fleet_files
else:
    from fleet import fleet_files

LEVEL = '/Game/Maps/KesmarkRange'
BASE = 'maps/kesmark_range.json'
COUNTRY = 'maps/pannonia.json'
DISTRICTS = ('kesmark_range', 'kesmark_dombas', 'kesmark_south', 'kesmark_rava_dam')
CONTENT = Path('unreal/SAM3D/Content')
POST_RIG = Path('art/pu12m/pu12m_rig.json')


def require(condition, message):
    if not condition:
        raise ValueError(message)


def read(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))


def write(path, value):
    path.write_text(json.dumps(value, ensure_ascii=False, indent=2) + '\n', encoding='utf8')


def check_data(data):
    for district in DISTRICTS:
        doc = read(data/'maps'/(district + '.json'))
        require(doc['map_id'] == district, district)
        if district == 'kesmark_range':
            require(doc['far_ground'] == COUNTRY, 'Missing regional map')
        else:
            require(doc['extends'] == BASE, district + ' does not extend Kesmark')
    country = read(data/COUNTRY)
    capital = next(town for town in country['settlements'] if town['id'] == 'capital')
    detail = next(town for town in read(data/BASE)['detail_settlements'] if town['id'] == 'capital')
    require(all(capital[k] == detail[k] for k in ('east_km', 'north_km')), 'Capital centre mismatch')
    campaigns = read(data/'campaign/campaigns.json')
    theatre = data/campaigns['theatre']
    used = set()
    for theatre_entry in campaigns['adversaries']:
        maps = {read(data/theatre_entry[key])['terrain'].get('map') for key in ('mission', 'osa_mission')}
        require(len(maps) == 1, 'Campaign pair uses different maps')
        used.update(maps)
    require(used == {'maps/'+key+'.json' for key in DISTRICTS}, 'Missing campaign district')
    require(read(theatre)['place_map'] == COUNTRY, 'Campaign country mismatch')
    for take in ['crack', 'snap', 'peal', 'roll', 'rumble', 'rain', 'canopy']:
        with wave.open(str(data/'weather/recordings'/(take+'.wav'))) as wav:
            require(wav.getparams()[:3] == (1, 2, 24000), take + ' audio format')
    for lesson in (data/'tutorials').glob('*.json'):
        require(read(data/read(lesson)['scenario'])['terrain'].get('map') == BASE, lesson.name)


def menu(data):
    # Only in the disposable player copy. The developer fixtures stay flat.
    path = data/'scenarios/missions.json'
    catalog = read(path)
    counts, converted = Counter(), []
    mapped = set()
    origin = read(data/BASE)['origin']
    for group in catalog['groups']:
        for entry in group['missions']:
            doc = read(data/entry['file'])
            files = [doc['osa'], doc['post']] if 'link_id' in doc else [entry['file']]
            route = set()
            for name in files:
                scene = read(data/name)
                t = scene['terrain']
                same_origin = all(scene['origin'][k] == origin[k] for k in ('lat_deg', 'lon_deg'))
                local = group['id'] in ('missions', 'drills') and same_origin
                # The standalone Pannonia theatre examples have their own origins.
                local |= group['id'] == 'air_war' and Path(name).stem.startswith('air_war_')
                if local and t['type'] == 'flat':
                    scene['terrain'] = {'type': 'map', 'map': BASE}
                    converted.append(name)
                if scene['terrain'].get('map') in {'maps/'+key+'.json' for key in DISTRICTS}:
                    route.add(LEVEL)
                    mapped.add(name)
                    if not scene.get('weather'):
                        scene['weather'] = 'fair_cumulus'
                    write(data/name, scene)
                else:
                    route.add('')
            require(len(route) == 1, 'Mixed map and flat environments in '+entry['file'])
            if LEVEL in route:
                entry['level'] = LEVEL
                counts[group['id']] += 1
    require('scenarios/dynamic_campaign_test.json' in mapped, 'Capital test missing')
    require(counts['drills'] and counts['tutorial'], 'Missing training maps')
    write(path, catalog)
    return dict(counts), converted


def copy_asset(src, dst, kind):
    with src.open('rb') as f:
        head = f.read(48)
    require(len(head) == 48 and not head.startswith(b'version https://git-lfs'), str(src))
    if kind == 'package':
        require(head[:4] == bytes.fromhex('c1832a9e'), 'Invalid Unreal package '+str(src))
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(src, dst)


def stage_fleet(source, assets, output):
    # A static clip can be just its 16-byte header. Check format and CRCs in fleet_files.
    paths = fleet_files(source, assets)
    for path in paths:
        target = output/path
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(assets/path, target)
    # The player's moving mast uses a separate, versioned mesh rig.
    copy_asset(source/POST_RIG, output/POST_RIG, 'rig')
    return paths + [POST_RIG]


def verify(output, installed):
    manifest = read(output/'pannonia-stage.json')
    check_data(output/'data')
    require(read(output/POST_RIG).get('mast'), 'Missing post mast data')
    for path in fleet_files(output, output) + [POST_RIG]:
        require(path.as_posix() in manifest['sha256'], 'Untracked fleet asset '+str(path))
    for name, digest in manifest['sha256'].items():
        file = (output/name).resolve()
        require(file.is_relative_to(output), 'Invalid manifest path')
        require(hashlib.sha256(file.read_bytes()).hexdigest() == digest, 'Changed '+name)
    if installed:
        # Third-party ground arrays stay in the local installation. Do not redistribute them.
        for name in ('TA_GroundNormal', 'TA_GroundAlbedo', 'TA_GroundOrm'):
            asset = installed/CONTENT/'ThirdParty/Ground'/(name+'.uasset')
            with asset.open('rb') as f:
                require(f.read(4) == bytes.fromhex('c1832a9e'), 'Ground array missing '+name)
        with (installed/CONTENT/'Maps/KesmarkRange.umap').open('rb') as f:
            require(f.read(4) == bytes.fromhex('c1832a9e'), 'Missing map level')
    current = read(output/'data/scenarios/missions.json')
    counts = Counter()
    for group in current['groups']:
        for entry in group['missions']:
            if entry.get('level') != LEVEL:
                continue
            counts[group['id']] += 1
            doc = read(output/'data'/entry['file'])
            scenes = [read(output/'data'/doc[key]) for key in ('osa', 'post')] if 'link_id' in doc else [doc]
            for scene in scenes:
                require(scene['terrain'].get('map') in {'maps/'+key+'.json' for key in DISTRICTS},
                        'No map for '+entry['file'])
    require(counts == manifest['menu'], 'Menu changed')
    print('Verified', len(manifest['sha256']), 'files,', sum(counts.values()), 'mapped menu entries')


def stage(source, assets, output):
    require(not output.exists(), 'Choose a new output directory')
    for folder in (source/'data', assets/CONTENT, assets/'build/placement'):
        require(not output.is_relative_to(folder), 'Output overlaps input')
    check_data(source/'data')
    inputs = ['maps/pannonia.json', 'scenery/recipes/pannonia/assets.csv',
              'scenery/recipes/pannonia/profiles.json'] + ['maps/'+d+'.json' for d in DISTRICTS]
    for key in inputs:
        require((assets/'data'/key).read_text(encoding='utf8') ==
                (source/'data'/key).read_text(encoding='utf8'), 'Mismatched input '+key)
    output.mkdir(parents=True)
    shutil.copytree(source/'data', output/'data')
    shutil.copyfile(source/'tools/placement/launch_player.py', output/'launch_player.py')
    counts, converted = menu(output/'data')
    check_data(output/'data')
    for family in ['PannoniaGround', 'PannoniaScenery', 'SAM3D/Map']:
        packages = list((assets/CONTENT/family).rglob('*.uasset'))
        require(packages, 'Missing '+family)
        for src in packages:
            copy_asset(src, output/src.relative_to(assets), 'package')
    for name in ('PannoniaGround/MI_SimGround', 'PannoniaGround/M_SimStorm',
                 'PannoniaScenery/M_PannoniaG', 'PannoniaScenery/M_PannoniaR',
                 'PannoniaScenery/M_PannoniaPowered'):
        require((output/CONTENT/(name+'.uasset')).is_file(), 'Missing '+name)
    stage_fleet(source, assets, output)
    cache = Path('build/placement')
    for family, count in [('B', 100), ('P', 200)]:
        for i in range(1, count+1):
            path = cache/'runtime'/f'{family}{i:03}.mesh'
            copy_asset(assets/path, output/path, 'mesh')
    for district in (*DISTRICTS, 'kesmark_range-wet'):
        path = cache/district/'assignments.txt'
        with (assets/path).open(encoding='utf8') as plan:
            require(plan.readline().split()[:2] == ['PANNONIA4', district.removesuffix('-wet')],
                    'Wrong plan '+district)
        # Match the runtime freshness check and put the caches down last.
        for key in inputs:
            if key.startswith('maps/kesmark_') and key not in (BASE, 'maps/'+district+'.json'):
                continue
            require((assets/path).stat().st_mtime_ns >= (assets/'data'/key).stat().st_mtime_ns,
                    'Regenerate stale plan '+district)
        copy_asset(assets/path, output/path, 'plan')
    hashes = {f.relative_to(output).as_posix(): hashlib.sha256(f.read_bytes()).hexdigest()
              for f in sorted(output.rglob('*')) if f.is_file()}
    write(output/'pannonia-stage.json', dict(menu=counts, converted=converted, sha256=hashes))
    print(counts, len(converted), 'mapped fixtures,', len(hashes), 'files')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument('--assets', type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument('--output', required=True, type=Path)
    parser.add_argument('--verify', action='store_true', help='Check an existing overlay without copying')
    parser.add_argument('--installed', type=Path, help='Verify locally installed map and ground arrays')
    args = parser.parse_args()
    if not args.verify:
        stage(args.source.resolve(), args.assets.resolve(), args.output.resolve())
    verify(args.output.resolve(), args.installed)
