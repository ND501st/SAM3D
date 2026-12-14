"""Check locally imported flight art with UnrealEditor-Cmd <project> -run=pythonscript
-script=<absolute path to this file> -unattended -nullrhi. This check does not save assets.
"""
import json
import pathlib
import re

import unreal


def check():
    manifest = pathlib.Path(__file__).parent / 'sketchfab' / 'models.json'
    models = json.loads(manifest.read_text(encoding='utf-8'))['models']
    failures = []
    for spec in models:
        if not spec.get('models'):
            continue
        name = spec['mesh_name']
        mesh = unreal.EditorAssetLibrary.load_asset('/Game/ThirdParty/Sketchfab/' + spec['id'] + '/' + name)
        if not mesh or mesh.get_num_lods() != 4 or not mesh.get_editor_property('allow_cpu_access'):
            failures.append(name + ' needs an import with four LODs and CPU access')
            continue
        result = unreal.SimEditorScripting.check_flight_art(mesh)
        unreal.log('Flight mesh ' + name + ' ' + result)
        match = re.fullmatch(r'controls=([0-9,]+) spin=([0-9,]*) faces=(\d+)/(\d+)', result)
        if not match or match[3] != match[4] or int(match[3]) == 0:
            failures.append(name + ' triangle mismatch or missing data')
            continue
        controls = [int(n) for n in match[1].split(',')]
        spinning = [int(n) for n in match[2].split(',') if n]
        expected = {'SM_SF_An2': 1, 'SM_SF_An24': 2, 'SM_SF_Il18': 4,
                    'SM_SF_Mi24': 3, 'SM_SF_AH1': 3}.get(name, 2 if spec.get('main_rotor') else 0)
        if len(spinning) != expected or not all(spinning):
            failures.append(name + ' missing spinning geometry')
        if not spec.get('main_rotor') and not all(controls[:3]):
            failures.append(name + ' missing flap or aileron motion')
    if failures:
        raise RuntimeError('\n'.join(failures))


check()
