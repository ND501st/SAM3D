"""Compare actual UE plot captures, with the original PNGs and frame timings intact."""
import argparse
import csv
from html import escape
import json
import statistics
from pathlib import Path

root = Path(__file__).resolve().parents[2]
out = root/'out'
folder = out/'foliage'
plots = json.loads((root/'data/scenery/plots.json').read_text(encoding='utf8'))['plots']
names = {x['id']:x['name'] for x in plots}
groups = {
    'Hills and meadow': ['p24','p25','p06','p18','p19','p23'],
    'Woodland': ['p08','p21','p11','p09'],
    'Wet margins': ['p20','p22'],
    'Fields and lanes': ['p05','p03','p04','p13','p15'],
}
cameras = ['eye','low','high']
units = ['gpu_ms','game_ms','render_ms']


def load(pass_id, view):
    stem = folder/pass_id/view
    path = stem.with_suffix('.png')
    timing = stem.with_suffix('.cost.json')
    record = json.loads(timing.read_text())
    assert record['view']==view and record['samples']>0 and all(record[k]>0 for k in units)
    with path.open('rb') as handle:
        header=handle.read(24)
        assert header[:8]==b'\x89PNG\r\n\x1a\n'
        assert tuple(int.from_bytes(header[i:i+4],'big') for i in (16,20))==(1280,720)
    record['src']=path.relative_to(out).as_posix()
    return record


def bank_strip(run):
    # The historic p14 cameras targeted the bed of the river. Changing
    # the anchor invalidates all three before/after timing comparisons.
    frames = [escape(load(run, 'p14_river_bank_' + c)['src']) for c in cameras]
    links = ''.join(f'<article><a href="{src}" target="_blank"><img src="{src}" alt="Rava bank, {label}" '
                    f'loading="lazy">{label}</a></article>' for src,label in zip(frames, ('Eye level', 'Low aerial', 'High aerial')))
    return ('<section class="june" id="bank"><small class="caption">Rava riverbank · p14</small>'
            '<p>The original eye camera was underwater. These three views follow the bank and are '
            'excluded from the matched timings.</p><div>' + links + '</div></section>')


def summer_strip(run):
    if not run:
        return ''
    defs = json.loads((root/'data/scenery/plots_summer.json').read_text(encoding='utf8'))['plots']
    cards = []
    for plot in defs:
        name = escape(plot['name'])
        frames = [escape(load(run, plot['id'] + '_' + camera)['src']) for camera in cameras]
        links = ' · '.join(f'<a href="{src}" target="_blank">{angle}</a>'
                           for angle, src in zip(('Eye level', 'Low', 'High'), frames))
        cards.append(f'<article><a href="{frames[0]}" target="_blank"><img src="{frames[0]}" '
                     f'alt="{name}" loading="lazy"></a><h3>{name}</h3>{links}</article>')
    return ('<section class="june" id="summer"><small class="caption">June crop study · 3 sites</small>'
            '<p>New views of the fields before harvest. Only the vegetation calendar shifts '
            'to day 171. Lighting uses the same scenario as the October study.</p><div>' +
            ''.join(cards) + '</div></section>')


def build(original,current,summer=None,previous=None):
    rows=[]
    for group,ids in groups.items():
        for key in ids:
            pid,= [k for k in names if k.startswith(key+'_')]
            shots={}
            for cam in cameras:
                view=pid+'_'+cam
                shots[cam]=[load(p,view) for p in (original,current)]
            rows.append(dict(id=key,title=names[pid],group=group,shots=shots))
    assert len(rows)==17 and len(set(r['id'] for r in rows))==17
    for cam in [*cameras,'all']:
        for k in units:
            pairs=[[s[k] for s in pair] for r in rows for angle,pair in r['shots'].items() if cam in (angle,'all')]
            before,after = zip(*pairs)
            fmt=lambda x: round(statistics.median(x),2)
            print(cam,k,fmt(before),'to',fmt(after),'max',round(max(after),2),
                  'improved',sum(a<b for b,a in pairs),'of',len(pairs))
    for row in rows:
        old,new=row['shots']['eye']
        print(row['id'],old['gpu_ms'],new['gpu_ms'],new['render_ms'])
    with (out/'Pannonia-Foliage.csv').open('w', encoding='utf8', newline='') as stream:
        writer = csv.writer(stream)
        writer.writerow(['site', 'title', 'angle', 'samples_before', 'samples_after',
                         *[prefix + key for key in units for prefix in ('before_', 'after_', 'delta_')],
                         *(['prior_samples', *['prior_' + key for key in units]] if previous else [])])
        for row in rows:
            for cam, (old, new) in row['shots'].items():
                earlier = load(previous, old['view']) if previous else None
                writer.writerow([row['id'], row['title'], cam, old['samples'], new['samples'],
                                 *[value for key in units for value in
                                   (old[key], new[key], round(new[key] - old[key], 3))],
                                 *([earlier['samples'], *[earlier[key] for key in units]] if earlier else [])])
    doc=Path(__file__).with_name('review.html').read_text(encoding='utf8')
    data=json.dumps(rows,ensure_ascii=False,separators=(',',':')).replace('<','\\u003c')
    doc = doc.replace('__JUNE_LINK__', '<a href="#summer">June crops</a>' if summer else '')
    doc = doc.replace('__EVIDENCE__', data).replace('__SUMMER__', summer_strip(summer)).replace('__BANK__', bank_strip(current))
    note = ' The CSV also retains the previous revised run under the prior columns.' if previous else ''
    (out/'Pannonia-Foliage.html').write_text(doc.replace('__PRIOR__', note), encoding='utf8')


if __name__=='__main__':
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('current')
    cli.add_argument('--original',default='base')
    cli.add_argument('--summer',help='Optional June plot run under out/foliage')
    cli.add_argument('--previous',help='Keep timings from an earlier revised run in the CSV')
    opts=cli.parse_args()
    build(opts.original,opts.current,opts.summer,opts.previous)
