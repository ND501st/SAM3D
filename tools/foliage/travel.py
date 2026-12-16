"""Read Unreal's buffered -SimFoliageTravel output for the field study."""
import csv
import math
import statistics
from html import escape
from pathlib import Path


def read(path):
    with path.open(encoding='utf8') as stream:
        rows = [{k:float(v) for k,v in row.items()} for row in csv.DictReader(stream)]
    assert len(rows)>1 and rows[0]['elapsed_s']<1. and rows[-1]['elapsed_s']>=10., path
    assert all(r['wall_ms']>0 and r['gpu_ms']>0 and all(map(math.isfinite,r.values())) for r in rows), path
    assert all(a['elapsed_s'] < b['elapsed_s'] and a['upload'] <= b['upload'] for a,b in zip(rows,rows[1:])), path
    return rows


def summarize(rows):
    wall=sorted(r['wall_ms'] for r in rows)
    # The first visible upload may predate the measurement interval.
    swaps=[b for a,b in zip(rows,rows[1:]) if a['upload']!=b['upload']]
    median=statistics.median
    return dict(frames=len(rows), median_ms=median(wall), p95_ms=wall[math.ceil(.95*len(wall))-1],
                p99_ms=wall[math.ceil(.99*len(wall))-1], worst_ms=max(wall),
                over_30hz=sum(t>1000./30. for t in wall),
                gpu_ms=median(r['gpu_ms'] for r in rows), uploads=len(swaps),
                swap_ms=median(r['swap_ms'] for r in swaps) if swaps else None,
                scatter_ms=median(r['scatter_ms'] for r in swaps) if swaps else None)


def trace(rows,limit,color):
    line=' '.join('%.1f,%.1f'%(min(10,r['elapsed_s'])*60,98.-93*r['wall_ms']/limit) for r in rows)
    tick=98.-93*(1000/60)/limit
    marks=''.join(f'<path d="M{b["elapsed_s"]*60:.1f} 92v7" stroke="#aa7523" stroke-width="2"/>'
                  for a,b in zip(rows,rows[1:]) if a['upload']!=b['upload'])
    return (f'<svg viewBox="0 0 600 100" role="img" aria-label="Frame times over ten seconds">'
            f'<path d="M0 {tick:.1f}h600" stroke="#918978" stroke-dasharray="5 4"/>'
            f'<polyline fill="none" stroke="{color}" stroke-width="1.4" points="{line}"/>{marks}</svg>')


def report(out,folders,names,name,busy_baseline):
    dirs=[out/'grove'/f for f in folders]
    note=('CPU tests overlapped the original capture, so the difference between runs includes background activity. '
          if busy_baseline else '')
    shots=sorted(dirs[0].glob('*.csv'))
    assert len(dirs) in (2,3) and shots
    for directory in dirs[1:]:
        assert {p.name for p in shots}=={p.name for p in directory.glob('*.csv')}, directory
    if len(dirs)==3:
        note+='The last two runs use the same build. The repeat records movement alone. '
    details=[]
    summary=[]
    for file in shots:
        title=escape(names[file.stem.removesuffix('_eye')])
        runs=[read(d/file.name) for d in dirs]
        limit=math.ceil(max(33.34,max(r['wall_ms'] for rows in runs for r in rows))/10)*10
        cards=[]
        for index,(folder,rows) in enumerate(zip(dirs,runs)):
            stats=summarize(rows)
            assert stats['uploads']>0, file
            summary.append(dict(route=file.stem,run=folder.name,**stats))
            label=['Original','Revised','Repeat'][index]
            src=escape((folder/file.name).relative_to(out).as_posix())
            chart=trace(rows,limit,['#956433','#265b47','#28537a'][index])
            cards.append(f"""<article><strong>{label}</strong> · {stats['frames']:,} frames
                {chart}<p>Median {stats['median_ms']:.2f} ms · 95th {stats['p95_ms']:.2f} ms ·
                99th {stats['p99_ms']:.2f} ms · peak {stats['worst_ms']:.2f} ms</p>
                <p>GPU {stats['gpu_ms']:.2f} ms · swap {stats['swap_ms']:.2f} ms ·
                {stats['over_30hz']} frames over 33.3 ms</p>
                <p>{stats['uploads']} uploads · median scatter {stats['scatter_ms']:.1f} ms</p>
                <a href="{src}" download>Download frame data</a></article>""")
        distance='240 m across the hillside, descending 37 m' if file.stem.startswith('p25_') else '120 m at eye level'
        details.append(f'<h3>{title}</h3><small>{distance} · scale 0–{limit} ms</small><div>{"".join(cards)}</div>')
    csv_name=name+'-travel.csv'
    with (out/csv_name).open('w',encoding='utf8',newline='') as stream:
        writer=csv.DictWriter(stream,fieldnames=list(summary[0]))
        writer.writeheader()
        writer.writerows(summary)
    return (f'<section id="motion" class="june"><small class="caption">Moving camera · 10 seconds per route</small>'
            '<p>The dashed line marks 16.7 ms per frame. Gold ticks mark the first frame after a plant upload. '
            f'The figures for GPU and swap time are medians. {note}'
            f'<a href="{escape(csv_name)}" download>Download route summary</a></p>{"".join(details)}</section>')
