"""Prepare isolated scenery review inputs and audit their UE capture logs."""
import argparse
from html import escape
import json
import math
from pathlib import Path
import re
import statistics

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT/'build/understory'
SITES = ['p03_standing_maize', 'p11_forest_edge', 'p21_wood_inside', 'p24_tall_grass',
         'p06_pasture_bushes', 'p25_scrubby_hillside']
DISTRICTS = [('dombas', 'Dombas', 'clear'), ('south', 'Lenta valley', 'low_stratus'),
             ('rava_dam', 'Rava gorge', 'poor')]


def read(path):
    return json.loads(path.read_text(encoding='utf8'))


def prepare():
    BUILD.mkdir(parents=True,exist_ok=True)
    requests=[]
    for key,_,weather in DISTRICTS:
        scenario=read(ROOT/'data/scenarios/kesmark_range_test.json')
        area='maps/kesmark_'+key+'.json'
        detail=read(ROOT/'data'/area)['terrain']['detail'][0]
        scenario['terrain']['map']=area
        scenario['weather']=weather
        (BUILD/(key+'.json')).write_text(json.dumps(scenario,ensure_ascii=False),encoding='utf8')
        requests.append(dict(key=key, args=[
            '-SimScenario=../build/understory/'+key+'.json', '-SimShotSet=plots',
            '-SimPlots='+','.join(SITES), '-SimBreezePair',
            f"-SimPlotEastKm={detail['east_km']}",f"-SimPlotNorthKm={detail['north_km']}"]))
    (BUILD/'runs.json').write_text(json.dumps(requests,indent=2),encoding='utf8')


def audit(key,weather,out,prefix='wood'):
    assert re.fullmatch(r'[A-Za-z0-9_-]+',prefix)
    folder=prefix+'-'+key
    log=(ROOT/'build/grove'/(folder+'-game.log')).read_text(encoding='utf8',errors='replace')
    district='kesmark_'+key
    detail=read(ROOT/'data/maps'/(district+'.json'))['terrain']['detail'][0]
    assert 'Map maps/'+district+'.json: dressing' in log and 'Map shots: done' in log
    assert re.search(r'Pannonia: '+district+r' plan .*?, 0 stale placements',log), district
    assert 'failed to compile material' not in log.lower() and 'ensure condition failed' not in log.lower()
    velocity=re.search(r'Foliage weather (\S+): crown EN ([-.\d]+) ([-.\d]+), grass EN ([-.\d]+) ([-.\d]+)',log)
    assert velocity and velocity[1]==weather, district
    east,north,ge,gn=map(float,velocity.groups()[1:])
    wind=next(p for p in read(ROOT/'data/weather/presets.json')['presets'] if p['id']==weather)['surface']['wind_10m']
    angle=math.radians(wind['from_deg']+180.)
    speed=wind['speed_mps']
    assert math.hypot(east-speed*math.sin(angle), north-speed*math.cos(angle))<.02
    assert 0 < math.hypot(ge,gn)<speed and east*ge+north*gn>0
    locations={plot:(float(x)/1000,float(y)/1000) for plot,x,y in
               re.findall(r'District plot (\w+)_eye target ([-.\d]+) ([-.\d]+) m',log)}
    valid={}
    missing=[]
    for plot in SITES:
        if plot not in locations:
            assert f'{plot}_eye is missing' in log, (district,plot)
            missing.append(plot)
            continue
        x,y=locations[plot]
        if max(abs(x-detail['east_km']),abs(y-detail['north_km']))>detail['half_km']:
            missing.append(plot)
            continue
        valid[plot]=[x,y]
    assert {'p11_forest_edge','p21_wood_inside'} <= valid.keys(), (district,missing)
    # Never accept leftover images from a previous invocation in this folder.
    for plot in valid:
        cameras=['eye','low','high']
        if plot.startswith(('p11_', 'p24_')):
            cameras.append('eye_later')
        for camera in cameras:
            filename=f'{plot}_{camera}.png'
            assert f'/{folder}/{filename}' in log.replace(chr(92),'/'), (district,filename)
            assert (out/folder/filename).is_file(), filename
    summary=dict(district=district,weather=weather,wind=wind,understory=round(math.hypot(ge,gn),2),
                 locations_km=valid,unavailable=missing)
    (out/folder/'review.json').write_text(json.dumps(summary,indent=2),encoding='utf8')
    print(district,len(valid),'local plots, other queries',missing,'wind',speed,summary['understory'])
    return summary


def gallery(names,load,out,prefix='wood'):
    sections=['<section class="june" id="districts"><small class="caption">Across Pannonia</small>'
              '<p>Live terrain searches for six habitats near each district centre. '
              'Only targets inside the detail area appear. Wind and cloud cover follow each scenario. All runs use the same time setting.</p>']
    for key,title,weather in DISTRICTS:
        folder=prefix+'-'+key
        s=audit(key,weather,out,prefix)
        w=s['wind']
        cards=[]
        costs=[]
        baseline=folder+'-open' if prefix=='wood' else 'wood-'+key
        before=out/baseline/'review.json'
        prior=read(before) if before.is_file() else None
        for plot,xy in s['locations_km'].items():
            views=[load(folder,plot+'_'+cam) for cam in ('eye','low','high')]
            costs.extend(v['gpu_ms'] for v in views)
            frames=[escape(v['src']) for v in views]
            links=' · '.join(f'<a href="{url}" target="_blank">{label}</a>' for label,url in zip(['Eye','Low','High'],frames))
            if plot.startswith(('p11_', 'p24_')):
                repeat=escape(load(folder,plot+'_eye_later')['src'])
                links+=f' · <a href="{repeat}" target="_blank">Later</a>'
            compare=''
            if prior and prior['district']==s['district'] and prior['weather']==s['weather'] and prior['locations_km'].get(plot)==xy:
                near,above=(escape(load(baseline,plot+'_'+cam)['src']) for cam in ['eye','low'])
                compare=(f'<details><summary>Earlier view</summary><a href="{near}" target="_blank">'
                         f'<img loading="lazy" src="{near}" alt="Earlier view of the same location"></a>'
                         f'<a href="{above}" target="_blank">Earlier low view</a></details>')
            cards.append(f'<article><a href="{frames[0]}" target="_blank"><img loading="lazy" '
                         f'src="{frames[0]}" alt="{escape(names[plot])}"></a><h3>{escape(names[plot])}</h3>'
                         f'{links}<p>Map km &nbsp; E {xy[0]:.2f} &nbsp; N {xy[1]:.2f}</p>{compare}</article>')
        unavailable=', '.join(escape(names[p]) for p in s['unavailable'])
        note=f'<p>Outside the detail area or unresolved &nbsp; {unavailable}</p>' if unavailable else ''
        sections.append(f'<h2>{title}</h2><p>{escape(weather.replace("_"," "))} · wind from {w["from_deg"]}° · '
                        f'{w["speed_mps"]} m/s at 10 m · {s["understory"]:.2f} m/s at 1.5 m</p>'
                        f'<p>{len(costs)} local views · median GPU {statistics.median(costs):.2f} ms</p>'
                        f'<div>{"".join(cards)}</div>{note}')
    return ''.join(sections)+'</section>'


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--audit',action='store_true')
    parser.add_argument('--prefix',default='wood')
    args=parser.parse_args()
    if args.audit:
        for key,_,weather in DISTRICTS:
            audit(key,weather,ROOT/'out/foliage',args.prefix)
    else:
        prepare()
