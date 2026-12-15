"""Generate the metre-space kit. Run with Python, NumPy and Pillow from any directory."""
import argparse
import json

import details
import farm
import houses
import mesh
import surfaces
import urban
import works
from expansion import Study, additions
import village
import town
import city
import agriculture
import industry

# Place ids give the art direction. The map alone decides where buildings stand.
KIT = [
    (houses.longhouse, 'Porch longhouse', 'vrbice', 'village', 'house', 49, 17),
    (houses.kocka, 'Kádár cube', 'lazne', 'village', 'house', 31, 21),
    (houses.church, 'Parish church', 'polany', 'village', None, 56, 14),
    (urban.market, 'Market street shop', 'kesmark', 'town', None, 31, 18),
    (urban.flats, 'Five-storey flats', 'novo_varosd', 'city', 'flats', 35, 16),
    (farm.barn, 'Livestock shed', None, 'farm', 'barn', 46, 17),
    (farm.silos, 'Grain elevator', None, 'farm', None, 26, 17),
    (works.works, 'Engineering hall', 'csepely_works', 'industrial', 'industrial', 38, 22),
    (works.boiler, 'Sugar works boiler house', 'kesmark_sugar', 'industrial', None, 27, 17),
]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--textures', action='store_true', help='regenerate the shared surface maps')
    args = parser.parse_args()
    folder = mesh.ART / 'textures'
    if args.textures or any(not (folder / (n+'_'+kind+'.png')).exists() for n in surfaces.SURFACES for kind in ('Color','MR','Normal')):
        surfaces.build(folder)
    map_path = mesh.ROOT / 'data/maps/pannonia.json'
    if map_path.is_file():
        source = json.loads(map_path.read_text(encoding='utf-8'))
        names = {s['id']: s['name'] for key in ('settlements', 'landmarks', 'sites') for s in source[key]}
    else:
        # The standalone distribution includes the resolved names but no game data.
        previous = json.loads((mesh.ART / 'catalogue.json').read_text(encoding='utf-8'))
        names = {m['reference_id']: m['place'] for m in previous['models'] if m['reference_id']}
    manifest = {'licence': 'Own', 'author': 'SAM3D', 'source': 'Original project geometry and generated maps',
                'confidence': 'estimate', 'units': 'm', 'size_axes': ['length', 'width', 'height'],
                'map': 'data/maps/pannonia.json', 'models': []}
    studies = [Study(*row) for row in KIT] + additions
    from collections import Counter
    categories = ('village', 'town', 'city', 'farm', 'industrial')
    assert Counter(s.category for s in studies) == {c:20 for c in categories}
    assert len({s.draw.__name__ for s in studies}) == len({s.title for s in studies}) == 100
    for number, study in enumerate(studies, 1):
        fn, title, place, kind, part = study.draw, study.title, study.place, study.category, study.part
        key = fn.__name__
        mesh.start()
        details.rng.seed(1985 if number<=9 else 1985+number)
        fn()
        stats = mesh.save(key)
        manifest['models'].append(dict(id=key, number=number, title=title, reference_id=place,
                                       view=[study.angle,study.elevation],
                                       place=names[place] if place else 'Collective farm',
                                       category=kind, candidate_part=part, **stats))
    (mesh.ART / 'catalogue.json').write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
