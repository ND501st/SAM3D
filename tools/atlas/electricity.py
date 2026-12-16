"""Present the actual simcore audit and paired Unreal night captures, offline."""
import json
from pathlib import Path

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'out'
GRID=OUT/'grid'


def report():
    country=json.loads((ROOT/'data/maps/pannonia.json').read_text(encoding='utf8'))
    towns={t['id']:[t['name'],t['east_km'],t['north_km']] for t in country['settlements']}
    runs={}
    for line in (GRID/'audit.txt').read_text(encoding='utf8').splitlines():
        words=line.split()
        if not words:
            continue
        if words[0]=='branch':
            _,district,town,houses,lamps,load=words
            assert town in towns and town not in runs[district]['tested']
            runs[district]['tested'][town]=[int(houses),int(lamps),round(float(load),1)]
        elif 'towns' in words:
            runs[words[0]]={k:int(words[words.index(k)+1]) for k in ('sources','stations','transformers','buildings','lamps')}
            runs[words[0]]['tested']={}
    assert len(runs)==5
    for r in runs.values():
        assert r['tested'].keys()==towns.keys() and all(t[0]>0 for t in r['tested'].values())
    shots=[['Capital estate','evening','outage','restored'],['Kesmark streets','street_lit','street_off','street_back']]
    for row in shots:
        for key in row[1:]:
            assert (GRID/'shots'/(key+'.png')).is_file()
    for key in ('towers','brick','kiosk','village'):
        assert (GRID/'shots'/(key+'.png')).is_file()
    data=dict(towns=towns,runs=runs,shots=shots,outline=country['outline']['points'],
              rivers=[r['points'] for r in country['rivers']])
    html=Path(__file__).with_suffix('.html').read_text(encoding='utf8')
    if not (OUT/'Pannonia-Reaches.html').is_file():
        html=html.replace('<a href="Pannonia-Reaches.html">River and street review ↗</a>','')
    (OUT/'Pannonia-Electricity.html').write_text(html.replace('__DATA__',json.dumps(data).replace('<','\\u003c')),encoding='utf8')
    print(len(runs),'layouts',len(towns),'settlements',len(shots),'triptychs')


if __name__=='__main__':
    report()
