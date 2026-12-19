"""Check and enumerate the generated files required by the Pannonia player."""
import argparse
import json
from pathlib import Path
import re
import struct
import zlib

CONTENT = Path('unreal/SAM3D/Content/Fleet')
RUNTIME = Path('build/placement/runtime')
KINDS = {'tracked', 'truck', 'wheeled', 'radar', 'launcher', 'gun', 'motorcycle', 'mast'}
FINISH = ('M_FieldFinish', 'T_FleetCoat', 'T_FleetGrain', 'T_FleetMasks')


def header(path, magic, length):
    with path.open('rb') as f:
        data = f.read(length)
    if len(data) != length or not data.startswith(magic):
        raise ValueError(f'Invalid or incomplete fleet file {path}')
    return data


def fleet_files(source, assets):
    """Use the player catalogue, never a wildcard that could pick up old exports."""
    catalog = json.loads((source/'data/scenery/basic_models.json').read_text(encoding='utf-8-sig'))
    models = [m for m in catalog['models']
              if (m['archetype'] in KINDS or m['id'] == 'cp_tent')
              and m['id'] not in ('locomotive', 'rail_wagon', 'air_paving', 'air_flight_load', 'air_workshop')]
    if len(models) != 70 or len({m['id'] for m in models}) != len(models):
        raise ValueError('Expected the 70 distinct ground models in basic_models.json')
    paths = []
    for name in FINISH:
        package = CONTENT/(name+'.uasset')
        header(assets/package, bytes.fromhex('c1832a9e'), 48)
        paths.append(package)
    for m in models:
        key = m['id']
        if not re.fullmatch('[a-z0-9_]+', key):
            raise ValueError(f'Invalid fleet ID {key}')
        base = RUNTIME/('fleet_'+key)
        mesh, motion, stage = [base.with_suffix(ext) for ext in ('.mesh', '.motion', '.stage')]
        header(assets/mesh, b'PNM2', 20)
        rig = header(assets/motion, b'RIG1', 16)
        clip = header(assets/stage, b'STG1', 16)
        if (zlib.crc32((assets/mesh).read_bytes()) != struct.unpack_from('<I', rig, 4)[0]
                or zlib.crc32((assets/motion).read_bytes()) != struct.unpack_from('<I', clip, 4)[0]
                or zlib.crc32((assets/stage).read_bytes()[16:]) != struct.unpack_from('<I', clip, 12)[0]):
            raise ValueError(f'Mismatched fleet export for {key}. Rebuild all three files together.')
        paths.extend([mesh, motion, stage])
        if m.get('antenna_rpm', 0) > 0:
            turn = RUNTIME/(base.name+'_turn.mesh')
            header(assets/turn, b'PNM2', 20)
            if zlib.crc32((assets/turn).read_bytes()) != struct.unpack_from('<I', rig, 8)[0]:
                raise ValueError(f'Mismatched turning mesh for {key}')
            paths.append(turn)
    return paths


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root', type=Path, nargs='?', default=Path(__file__).resolve().parents[2])
    root = parser.parse_args().root
    print('Validated', len(fleet_files(root, root)), 'fleet files')
