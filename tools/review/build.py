"""Make a portable, offline viewer. Optionally bundle one or more recordings."""
import argparse
import base64
import gzip
import json
import os
import shutil
import subprocess
import tempfile
import webbrowser
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


def geography():
    country = json.loads((ROOT / 'data/maps/pannonia.json').read_text(encoding='utf-8'))

    def points(shape):
        return [round(coord * 1000) for p in shape['points'] for coord in p]

    return dict(land=points(country['outline']),
                ridges=[[points(s), s['half_width_km'] * 1000] for s in country['terrain']['ridges']],
                towns=[[s['east_km'] * 1000, s['north_km'] * 1000, s['name'], s.get('population', 0)]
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('logs', nargs='*', type=Path)
    parser.add_argument('-o', '--output', default=ROOT / 'build/review/Pannonia Review.html', type=Path)
    parser.add_argument('--exporter', type=Path, help='Path to review_export for campaign saves')
    parser.add_argument('--open', action='store_true', help='Open a separate viewer in the default browser')
    args = parser.parse_args()
    if args.open:
        if not args.logs and args.output.is_file():
            webbrowser.open(args.output.resolve().as_uri())
            return
        args.output = args.output.with_name('Opened review.html')
    if args.output.suffix.lower() != '.html' or args.output.resolve() in [p.resolve() for p in args.logs]:
        parser.error('Choose a separate .html output')
    bundle = []
    for path in args.logs:
        data = compressed(path, args.exporter)
        label = path.stem.replace('_', ' ')
        bundle.append([label, base64.b64encode(data).decode('ascii')])
    page = (HERE / 'index.html').read_text(encoding='utf-8')
    page = page.replace('/*STYLE*/', (HERE / 'review.css').read_text(encoding='utf-8'))
    app = (HERE / 'review.js').read_text(encoding='utf-8')
    for component in ('awareness', 'sensors'):
        app = app.replace(f'/*{component.upper()}*/', (HERE / f'{component}.js').read_text(encoding='utf-8'))
    page = page.replace('/*APP*/', app)
    page = page.replace('/*MAP*/null', embed(geography())).replace('/*LOGS*/[]', embed(bundle))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(page, encoding='utf-8')
    print(args.output)
    if args.open:
        webbrowser.open(args.output.resolve().as_uri())


if __name__ == '__main__':
    main()
