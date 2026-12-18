"""Add two listening posts to a disposable copy of the B13 example, from the project root."""
import json
from pathlib import Path

Path('build').mkdir(exist_ok=True)
scenario = json.loads(Path('data/scenarios/air_battle_shots.json').read_text(encoding='utf-8'))
scenario['air_radio'] = dict(faction='nato', library='em/air_radios_1985.json',
                             radio='nato_air_uhf_am', ground_radio='air_ground_uhf_am',
                             our_radio='pact_air_r832m', freq_mhz=300, language='en',
                             source='sam3d', confidence='estimate', notes='Fictional review fixture',
                             discipline=0.15, secure_voice_share=0, have_quick_share=0,
                             posts=[dict(id=ident, kind=kind, east_m=x, north_m=y, mast_m=30,
                                         esm='air_intercept_vhf_uhf')
                                    for ident, kind, x, y in [('intercept_post_1', 'intercept', -20000, 3000),
                                                              ('listener_2', 'enemy_intercept', 14000, 20000)]])
Path('build/air-radio-demo.json').write_text(json.dumps(scenario), encoding='utf-8')
