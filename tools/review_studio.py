"""Build an offline contact sheet. Keep local photo paths out of portable copies."""
from pathlib import Path
import argparse,hashlib,re,json
from PIL import Image,ImageStat
root=Path(__file__).resolve().parents[1]
out=root/'out/Fleet/Studio'
cli=argparse.ArgumentParser()
cli.add_argument('--photos',type=Path)
cli.add_argument('--folder',default='Review')
cli.add_argument('--log',default='review-ue.log')
args=cli.parse_args()
log=(out/args.log).read_text(encoding='utf8',errors='replace')
assert 'Mission from the menu: pu12m_battery_march' in log
assert 'rig=1 wheels=8 mast=1' in log and 'Studio completed mission clock' in log
assert 'Ensure condition failed' not in log and 'Fatal error' not in log
shots=[]
for row in re.findall(r'Studio shot (\d+) time ([\d.]+) model=(\d+) lift=([\d.]+) links=(\d+) props=(\d+) hidden=(\d+) pulse=(\d+)',log):
    i,t,model,lift,links,props,hidden,pulse=map(float,row)
    assert i==len(shots) and (not shots or t>shots[-1]['time'])
    path=out/args.folder/('live-%02d.png'%i)
    with Image.open(path) as im:
        assert im.size==(1280,720)
        stats=ImageStat.Stat(im.convert('RGB'))
        assert min(stats.stddev)>4
        stamp=hashlib.sha256(im.tobytes()).hexdigest()
    shots.append(dict(file=path.relative_to(out).as_posix(),time=t,model=int(model),lift=lift,links=int(links),
                      props=int(props),hidden=int(hidden),pulse=bool(pulse),sha256=stamp))
assert len(shots)==18 and len({q['sha256'] for q in shots})>=16
assert [q['lift'] for q in shots[1:6]]==[0,.5,1,.5,0]
assert [q['hidden'] for q in shots[6:13]]==[0,1,2,3,2,1,0]
assert [i for i,q in enumerate(shots) if q['pulse']]==[7,14]
assert all(q['links']>0 for q in shots[6:16])
if 'FleetStage' in log:assert not re.search(r'FleetStage .*errors=[1-9]',log)
(out/'mission.json').write_text(json.dumps(shots,indent=1))
markup=(root/'tools/fleet_studio.html').read_text(encoding='utf8').replace('__LIVE__',json.dumps(shots))
portable=markup.replace('__LOCAL_PHOTOS__','null').replace("$('photo').src=photo(5);","$('photo').hidden=true;$('opacity').value=100;").replace("$('museum').innerHTML=grid","if(ref)$('museum').innerHTML=grid")
portable=portable.replace('The angled photos below show related museum vehicles in different configurations.',
    'The local photographs are omitted from this archive. The trace remains available on both side views.')
portable=portable.replace('<label for="opacity">Photo</label>', '').replace('<label for="opacity">Model</label>', '').replace('id="opacity" type=', 'id="opacity" hidden type=')
(out/'portable.html').write_text(portable,encoding='utf8')
if args.photos:
    assert all((args.photos/f'large-{i}.jpg').is_file() for i in (1,5,13))
    markup=markup.replace('__LOCAL_PHOTOS__',json.dumps(args.photos.resolve().as_uri()+'/'))
else:markup=portable
(out/'index.html').write_text(markup,encoding='utf8')
print(len(shots),'captures from',shots[0]['time'],'to',shots[-1]['time'])
