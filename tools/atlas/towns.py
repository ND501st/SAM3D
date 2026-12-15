"""Offline town atlas from the same live layout and generated plan used in game."""
import json
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'out'
WORK = OUT / 'urban'


def read(path):
    return json.loads(path.read_text(encoding='utf8'))


def lots(plan):
    for host in plan['hosts']:
        x, y = host['xy']
        yield [round(x, 1), round(y, 1), *host['size'][:2], round(host['yaw_deg'], 1),
               host['slot'], host['asset']]
    for item in plan.get('instances', []):
        if item['role'] not in ('dock','infill') or not item['asset'].startswith('B'):
            continue
        model = plan['assets'][item['asset']]
        use = model['slot']
        if item.get('zone')=='farm':
            use = 'farm_home' if use=='farm_home' else 'barn'
        elif item.get('zone')=='industrial':
            use = 'hall'
        elif use in ('transport','education','health','culture'):
            use = 'civic'
        yield [*item['xy'], *model['size'][:2], item['yaw_deg'], use, item['asset']]


def courts(plan):
    for p in plan.get('squares', []):
        yield [*p['xy'], p['width'], p['depth'], math.degrees(p['angle']), 'market', None]
    for p in plan.get('quays', []):
        x,y = p['xy']
        a = p['angle']
        for length, depth, dy in [(112,43,16.5),(10,46,61)]:
            yield [x-dy*math.sin(a), y+dy*math.cos(a), length, depth, math.degrees(a), 'quay', None]
    for p in plan.get('instances', []):
        if p['role']=='port_drive':
            yield [*p['xy'], *p['span_m'], p['yaw_deg'], 'quay', None]


def simplify(points):
    # Drop the strip's vertical tessellation in plan view. Preserve bends.
    out = []
    for x, y in points:
        if len(out) >= 2:
            a, b = out[-2]
            u, v = out[-1]
            if abs((x-a)*(v-b)-(y-b)*(u-a)) < .03 * math.hypot(x-a,y-b):
                out.pop()
        out.append((x,y))
    return [[round(x,1),round(y,1)] for x,y in out]


def plate(towns):
    """Render the same plan extents side by side for a quick review."""
    from PIL import Image, ImageDraw, ImageFont
    def font(size,face="segoeui"):
        try:
            return ImageFont.truetype(face+".ttf",size)
        except OSError:
            return ImageFont.truetype("DejaVuSans.ttf",size)
    slots = [('capital', 'The capital', 'River city'), ('kesmark', 'Kesmark', 'Market town'),
             ('vrbice', 'Vrbice', 'Street village')]
    ink, paper = '#133537','#f6f2e5'
    W,H=1840,1555
    canvas=Image.new('RGB',(W,H),ink)
    pen=ImageDraw.Draw(canvas)
    pen.text((58,35),'PANNONIA     /     BUILT LANDSCAPE                                       OCTOBER  1985',font=font(22,'segoeuib'),fill='#edbe86')
    pen.text((54,76),'From settlement centres to streets',font=font(61,'georgia'),fill=paper)
    palette={'flats':'#15535a','retail':'#c64b25','civic':'#9b2850','house':'#695244'}
    for i,(title,tint) in enumerate(zip(['Houses','Apartments','Shops','Civic buildings','Other sites'],['#bda89d','#63b7b8','#fc8357','#ec82a9','#ad9ec4'])):
        x=70+i*340
        pen.rectangle((x,1496,x+17,1513),fill=tint)
        pen.text((x+32,1490),title,font=font(22),fill=paper)
    for i,(key,name,kind) in enumerate(slots):
        town=next(t for t in towns if t['id']==key)
        x=58+580*i
        pen.text((x,180),name,font=font(37,'georgia'),fill=paper)
        pen.text((x,230),kind.upper(),font=font(18,'segoeuib'),fill='#9ec0b7')
        for j,version in enumerate(['old','now']):
            dim=1116
            im=Image.new('RGB',(dim,dim),paper)
            a=ImageDraw.Draw(im)
            z=dim/(2.08*town['r'])
            def screen(e,n):
                return (dim/2+z*(e-town['e']),dim/2-z*(n-town['n']))
            for k in (3,1,0,2):
                if not j and k==1:
                    continue
                for role,width,points in town['roads']:
                    if role!=k:
                        continue
                    a.line([screen(*pt) for pt in points],fill=['#c69862','#d0c4ab','#918b7e','#78acbf'][k],
                           width=max(2,round(z*width)),joint='curve')
            for e,n,l,w,angle,role,asset in (town['surfaces'] if j else []) + town[version]:
                cs,sn=math.cos(math.radians(angle)),math.sin(math.radians(angle))
                a.polygon([screen(e+u*l*cs-v*w*sn,n+u*l*sn+v*w*cs)
                           for u,v in [(-.5,-.5),(.5,-.5),(.5,.5),(-.5,.5)]],fill={'market':'#edbb79','quay':'#bcb9a6'}.get(role,palette.get(role,'#796d88')))
            a.rectangle((0,0,223,68),fill=ink)
            a.text((15,9),'REVISED' if j else 'EARLIER',fill='#f9e1b7',font=font(32,'segoeuib'))
            length=1000 if i==0 else (500 if i==1 else 100)
            a.rectangle((dim-50-z*length,dim-46,dim-50,dim-39),fill=ink)
            a.text((dim-50,dim-63),str(length)+' m',anchor='rs',fill=ink,font=font(30,'segoeuib'))
            canvas.paste(im.resize((558,558), Image.Resampling.LANCZOS),(x,280+j*581))
    canvas.save(OUT/'Pannonia-Towns.png')
    canvas.resize((920,778),Image.Resampling.LANCZOS).save(OUT/'urban/plates.png')


def main():
    country = read(ROOT / 'data/maps/pannonia.json')
    data = read(ROOT / 'build/placement/kesmark_range/plan.json')
    current = list(lots(data))
    surfaces = list(courts(data))
    previous = WORK/'before.json'
    old = list(lots(read(previous))) if previous.exists() else []
    roads = []
    for r in data['roads']:
        roads.append([int(r['source'].startswith(('street_', 'yard_'))), r['width_m'],
                      simplify((x,y) for x,y,*_ in r['samples'])])
    for kind, key in [(2,'railways'), (3,'rivers')]:
        for r in country[key]:
            roads.append([kind,r.get('width_m', 6 if kind==2 else 45),
                          [[x*1000,y*1000] for x,y in r['points']]])
    towns = []
    for t in country['settlements']:
        x,y,r = [t[fld+'_km']*1000 for fld in ('east','north','radius')]
        town = dict(name=t['name'], kind=t['kind'], id=t['id'], e=x,n=y,r=r)
        def within(a):
            return abs(a[0]-x)<r*1.48 and abs(a[1]-y)<r*1.48
        town['surfaces'] = [p for p in surfaces if within(p)]
        town['now'] = [h for h in current if within(h)]
        town['old'] = [h for h in old if within(h)]
        town['roads'] = []
        for kind, w, path in roads:
            if not path:
                continue
            if kind<2 and not within(path[0]) and not within(path[-1]) and len(path)<3:
                if min(abs(path[0][0]-x),abs(path[-1][0]-x))>1.5*r and (path[0][0]-x)*(path[-1][0]-x)>0:
                    continue
            piece=[]
            for a,b in zip(path,path[1:]):
                if (max(a[0],b[0])>=x-1.6*r and min(a[0],b[0])<=x+1.6*r and
                    max(a[1],b[1])>=y-1.6*r and min(a[1],b[1])<=y+1.6*r):
                    if not piece:
                        piece.append(a)
                    piece.append(b)
                elif piece:
                    town['roads'].append([kind,w,piece])
                    piece=[]
            if piece:
                town['roads'].append([kind,w,piece])
        assert town['now'],t['id']
        towns.append(town)
    template=Path(__file__).with_name('towns.html').read_text(encoding='utf8')
    html=template.replace('__TOWNS__', json.dumps(towns, separators=(',',':')).replace('<',r'\u003c'))
    (OUT/'Pannonia-Towns.html').write_text(html,encoding='utf8')
    (OUT/'Pannonia-Streets.html').write_bytes(Path(__file__).with_name('streets.html').read_bytes())
    if old:
        plate(towns)
    print(len(towns),'town plans',len(current),'footprints',len(old),'earlier footprints')


if __name__ == '__main__':
    main()
