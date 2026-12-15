"""Write a compact, validated district cache from the live placement pass.

The cache is derived data. It is regenerated with the review plan and is
never a hand-maintained list of map positions.
"""
import json
import math
from pathlib import Path


def export(plan, target):
    assets = plan['assets']
    target.mkdir(exist_ok=True, parents=True)
    hosts = {h['key']:h for h in plan['hosts'] if h['asset']}
    def road(key):
        assert key.startswith('R')
        return int(key[1:])-1
    file = target/'assignments.txt'
    temp = file.with_suffix('.tmp')
    with temp.open('w', encoding='utf8',newline='\n') as stream:
        def emit(*fields):
            print(*fields,file=stream)
        emit('PANNONIA4',plan['map'],plan['seed'],plan['date'])
        for a in plan['roads']:
            x,y=a['samples'][0][:2]
            emit('L',a['source'],x,y,*a['samples'][-1][:2],road(a['asset']),road(a['detail']),len(a['edges']))
            for band in a['edges']:
                emit(band['start_m'],band['end_m'],road(band['asset']),assets[band['asset']]['size'][1])
        for q in plan.get("quays",[]):
            emit("Q",*q["xy"],q["angle"],q["stage"],q["deck"],q["mode"])
        for item in plan['instances']:
            key,role=item['asset'],item['role']
            a=assets[key]
            x,y=item['xy']
            theta = math.radians(item['yaw_deg'])
            z=item['height_m']
            if key.startswith('R'):
                dx,dy=item.get('span_m',a['size'])
                emit('D',road(key),x,y,z,theta,dx,dy,item.get('u_repeat',1),role)
                continue
            sx,sy,sz=item.get('scale',[1,1,1])
            host=hosts.get(item['key'].split('/skin/')[0]) if role=='skin' else None
            assert (role!='skin' or (host and host['asset']==key))
            part,hx,hy=(host['key'].split('/')[0],*host['xy']) if host else ('-',0,0)
            emit('M',key,role,x,y,z,theta,sx,sy,sz,*a['centre_xy'],part,hx,hy)
        for n in plan['nodes']:
            if n['asset']:
                emit('D',road(n['asset']),*n['xy'],0,math.radians(n['yaw_deg']),*assets[n['asset']]['size'],1,'stamp')
        emit('END')
    temp.replace(file)


if __name__ == '__main__':
    for f in Path('build/placement').glob('kesmark*/plan.json'):
        export(json.loads(f.read_text(encoding='utf8')),f.parent)
